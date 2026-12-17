#include "game.h"
#include "level.h"
#include "sim.h"
#include "solver.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

int g_fail = 0;

std::string temp_test_path(const char* tag) {
    auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::string filename =
        std::string("pushbox_") + tag + "_" + std::to_string(stamp) + ".txt";
    std::filesystem::path primary = std::filesystem::temp_directory_path() / filename;
    {
        std::ofstream probe(primary);
        if (probe.good()) {
            probe.close();
            std::filesystem::remove(primary);
            return primary.u8string();
        }
    }
    // 某些受限环境会拒绝系统临时目录；退回构建目录，仍然不污染项目根目录。
    std::filesystem::path fallback = std::filesystem::current_path() / "build" / filename;
    std::error_code ec;
    std::filesystem::create_directories(fallback.parent_path(), ec);
    return fallback.u8string();
}

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);   \
            ++g_fail;                                                     \
        }                                                                 \
    } while (0)

game::Level flat(int w, int h) {
    game::Level lv;
    lv.w = w;
    lv.h = h;
    lv.cells.assign(size_t(w) * size_t(h), game::Cell::Stone);
    lv.has_start = true;
    lv.start = {1, 1, 1, 1, 2};
    lv.name = "synthetic";
    return lv;
}

int add_bridge(game::Level& lv, std::vector<core::Vec2i> cells, bool active = false,
               game::BridgeLock lock = game::BridgeLock::None,
               const std::string& name = "B") {
    game::BridgeDef b;
    b.name = name;
    b.cells = std::move(cells);
    b.initially_active = active;
    b.lock = lock;
    lv.bridges.push_back(std::move(b));
    if (lv.bridge_at.empty()) lv.bridge_at.assign(size_t(lv.w) * size_t(lv.h), -1);
    for (auto c : lv.bridges.back().cells)
        lv.bridge_at[size_t(c.y) * size_t(lv.w) + size_t(c.x)] = int(lv.bridges.size()) - 1;
    return int(lv.bridges.size()) - 1;
}

game::ButtonLink L(int bridge, game::ButtonLink::Action action = game::ButtonLink::Toggle) {
    game::ButtonLink l;
    l.bridge = bridge;
    l.action = action;
    return l;
}

void test_geometry() {
    game::Block b{1, 1, 1, 1, 2};
    game::Block r = game::rolled_block(b, game::Dir::PlusX);
    CHECK(r.x == 2 && r.y == 1 && r.dx == 2 && r.dy == 1 && r.dz == 1);

    r = game::rolled_block(b, game::Dir::MinusX);
    CHECK(r.x == -1 && r.dx == 2 && r.dy == 1 && r.dz == 1);

    r = game::rolled_block(b, game::Dir::PlusY);
    CHECK(r.y == 2 && r.dx == 1 && r.dy == 2 && r.dz == 1);

    game::Block lying{2, 1, 2, 1, 1};
    r = game::rolled_block(lying, game::Dir::PlusX);
    CHECK(r.x == 4 && r.dx == 1 && r.dy == 1 && r.dz == 2);

    // 躺着沿短轴滚：保持 2x1x1，只平移一格
    r = game::rolled_block(lying, game::Dir::PlusY);
    CHECK(r.x == 2 && r.y == 2 && r.dx == 2 && r.dy == 1 && r.dz == 1);
}

void test_fall_and_wood() {
    game::Level lv = flat(7, 5);
    lv.cells[size_t(1) * 7 + 4] = game::Cell::Wood;  // (4,1)
    game::SimState st = game::initial_state(lv);
    st.block = {1, 1, 1, 1, 2};

    game::StepResult r = game::step(lv, st, game::Dir::PlusX);
    CHECK(r.kind == game::StepKind::Ok);
    r = game::step(lv, st, game::Dir::PlusX);
    CHECK(r.kind == game::StepKind::Fall);
    CHECK(r.broke_wood);
    CHECK(!st.alive);

    // 掉出平台
    game::Level small = flat(5, 5);
    game::SimState s2 = game::initial_state(small);
    s2.block = {1, 1, 1, 1, 2};
    game::StepResult f = game::step(small, s2, game::Dir::MinusX);
    CHECK(f.kind == game::StepKind::Fall);
    CHECK(!s2.alive);
}

void test_buttons() {
    // 圆形按钮：躺着压过去也能触发
    game::Level lv = flat(7, 3);
    int b0 = add_bridge(lv, {{5, 1}});
    lv.buttons.push_back({2, 1, false, {L(b0)}});
    game::SimState st = game::initial_state(lv);
    st.block = {1, 1, 1, 1, 2};
    game::StepResult r = game::step(lv, st, game::Dir::PlusX);
    CHECK(r.kind == game::StepKind::Ok);
    CHECK(st.bridge_active[0] == 1);

    // X 按钮：躺着压过去不触发，立在上面才触发
    game::Level lx = flat(7, 3);
    int bx = add_bridge(lx, {{5, 1}});
    lx.buttons.push_back({2, 1, true, {L(bx)}});
    game::SimState sx = game::initial_state(lx);
    sx.block = {1, 1, 1, 1, 2};
    game::step(lx, sx, game::Dir::PlusX);  // 躺在 (2,1),(3,1)
    CHECK(sx.bridge_active[0] == 0);

    sx.block = {0, 1, 2, 1, 1};  // 躺在 (0,1),(1,1)
    game::step(lx, sx, game::Dir::PlusX);  // 立到 (2,1)
    CHECK(sx.bridge_active[0] == 1);

    // 锁死展开：触发后永久保持，再踩也不会收回去
    game::Level ls = flat(9, 3);
    int bs = add_bridge(ls, {{6, 1}}, false, game::BridgeLock::Open);
    ls.buttons.push_back({2, 1, true, {L(bs, game::ButtonLink::LockOpen)}});
    game::SimState ss = game::initial_state(ls);
    ss.block = {0, 1, 2, 1, 1};
    game::step(ls, ss, game::Dir::PlusX);
    CHECK(ss.bridge_active[0] == 1);
    CHECK(ss.bridge_locked[0] == 1);
    ss.block = {0, 1, 2, 1, 1};
    game::step(ls, ss, game::Dir::PlusX);
    CHECK(ss.bridge_active[0] == 1);

    // 一个按钮控制多座桥，每座桥的锁定方式可以不同：
    // A：默认收起，锁死展开；B：默认展开，锁死收回。
    game::Level lm = flat(11, 3);
    int ba = add_bridge(lm, {{8, 1}}, false, game::BridgeLock::Open, "A");
    int bb = add_bridge(lm, {{9, 1}}, true, game::BridgeLock::Closed, "B");
    lm.buttons.push_back({2, 1, false, {L(ba, game::ButtonLink::LockOpen), L(bb, game::ButtonLink::LockClosed)}});
    game::SimState sm = game::initial_state(lm);
    CHECK(sm.bridge_active[ba] == 0);
    CHECK(sm.bridge_active[bb] == 1);
    sm.block = {0, 1, 2, 1, 1};
    game::step(lm, sm, game::Dir::PlusX);  // 立到 (2,1) 按钮
    CHECK(sm.bridge_active[ba] == 1);
    CHECK(sm.bridge_active[bb] == 0);
    CHECK(sm.bridge_locked[ba] == 1);
    CHECK(sm.bridge_locked[bb] == 1);

    // 原版开关的 open/close 是“设为展开/收回”，不锁定；可以再次触发或由别的按钮反向设置。
    game::Level lc = flat(9, 3);
    int bc = add_bridge(lc, {{6, 1}}, true);
    lc.buttons.push_back({2, 1, false, {L(bc, game::ButtonLink::Close)}});
    game::SimState sc = game::initial_state(lc);
    sc.block = {0, 1, 2, 1, 1};
    game::step(lc, sc, game::Dir::PlusX);
    CHECK(sc.bridge_active[bc] == 0);
    CHECK(sc.bridge_locked[bc] == 0);
    sc.block = {0, 1, 2, 1, 1};
    game::step(lc, sc, game::Dir::PlusX);
    CHECK(sc.bridge_active[bc] == 0);
    CHECK(sc.bridge_locked[bc] == 0);

    game::Level lo = flat(9, 3);
    int bo = add_bridge(lo, {{6, 1}}, false);
    lo.buttons.push_back({2, 1, false, {L(bo, game::ButtonLink::Open)}});
    game::SimState so = game::initial_state(lo);
    so.block = {0, 1, 2, 1, 1};
    game::step(lo, so, game::Dir::PlusX);
    CHECK(so.bridge_active[bo] == 1);
    CHECK(so.bridge_locked[bo] == 0);
    so.block = {0, 1, 2, 1, 1};
    game::step(lo, so, game::Dir::PlusX);
    CHECK(so.bridge_active[bo] == 1);
    CHECK(so.bridge_locked[bo] == 0);
}

void test_goal() {
    game::Level lv = flat(7, 3);
    lv.cells[size_t(1) * 7 + 4] = game::Cell::Goal;
    game::SimState st = game::initial_state(lv);
    st.block = {2, 1, 2, 1, 1};  // 躺在 (2,1),(3,1)
    game::StepResult r = game::step(lv, st, game::Dir::PlusX);
    CHECK(r.kind == game::StepKind::Win);
    CHECK(st.won);

    // 躺着跨过洞不算赢，也不掉
    lv.cells[size_t(1) * 7 + 4] = game::Cell::Stone;
    lv.cells[size_t(1) * 7 + 3] = game::Cell::Goal;
    game::SimState s2 = game::initial_state(lv);
    s2.block = {1, 1, 1, 1, 2};
    game::StepResult r2 = game::step(lv, s2, game::Dir::PlusX);  // 躺在 (2,1),(3,1)
    CHECK(r2.kind == game::StepKind::Ok);
    CHECK(!s2.won);
}

void test_bridge_support() {
    game::Level lv = flat(7, 3);
    lv.cells[size_t(1) * 7 + 4] = game::Cell::Void;
    add_bridge(lv, {{4, 1}});
    game::SimState st = game::initial_state(lv);
    st.block = {2, 1, 2, 1, 1};
    game::StepResult r = game::step(lv, st, game::Dir::PlusX);
    CHECK(r.kind == game::StepKind::Fall);  // 桥没展开

    game::SimState s2 = game::initial_state(lv);
    s2.bridge_active[0] = 1;
    s2.block = {2, 1, 2, 1, 1};
    game::StepResult r2 = game::step(lv, s2, game::Dir::PlusX);
    CHECK(r2.kind == game::StepKind::Ok);
}

void test_split() {
    // 大方块竖着站上 split 开关 -> 两个小方块分别传送到 A / B
    game::Level lv = flat(9, 5);
    lv.splits.push_back({4, 2, 1, 1, 8, 4});
    game::SimState st = game::initial_state(lv);
    st.block = {2, 2, 2, 1, 1};
    game::StepResult r = game::step(lv, st, game::Dir::PlusX);
    CHECK(r.split);
    CHECK(st.form == game::Form::Split);
    CHECK((st.small[0] == game::Small{1, 1}));
    CHECK((st.small[1] == game::Small{8, 4}));
    CHECK(st.active == 0);

    // 小方块可以踩圆形按钮
    game::Level lb = flat(9, 5);
    int b0 = add_bridge(lb, {{8, 2}});
    lb.buttons.push_back({5, 2, false, {L(b0)}});
    game::SimState sb = game::initial_state(lb);
    sb.form = game::Form::Split;
    sb.small[0] = {4, 2};
    sb.small[1] = {1, 1};
    game::step(lb, sb, game::Dir::PlusX);
    CHECK(sb.bridge_active[0] == 1);

    // 小方块不够重，踩不动 X 按钮
    game::Level lx = flat(9, 5);
    int b1 = add_bridge(lx, {{8, 2}});
    lx.buttons.push_back({5, 2, true, {L(b1)}});
    game::SimState sx = game::initial_state(lx);
    sx.form = game::Form::Split;
    sx.small[0] = {4, 2};
    sx.small[1] = {1, 1};
    game::step(lx, sx, game::Dir::PlusX);
    CHECK(sx.bridge_active[0] == 0);

    // 小方块掉进虚空
    game::Level lf = flat(9, 5);
    lf.cells[size_t(2) * 9 + 5] = game::Cell::Void;
    game::SimState sf = game::initial_state(lf);
    sf.form = game::Form::Split;
    sf.small[0] = {4, 2};
    sf.small[1] = {1, 1};
    game::StepResult rf = game::step(lf, sf, game::Dir::PlusX);
    CHECK(rf.kind == game::StepKind::Fall);
    CHECK(!sf.alive);

    // 两个小方块相邻立即合并成躺着的 1x1x2
    game::Level lm = flat(9, 5);
    game::SimState sm = game::initial_state(lm);
    sm.form = game::Form::Split;
    sm.small[0] = {2, 2};
    sm.small[1] = {4, 2};
    sm.active = 0;
    game::step(lm, sm, game::Dir::PlusX);
    CHECK(sm.form == game::Form::Big);
    CHECK((sm.block == (game::Block{3, 2, 2, 1, 1})));

    // 小方块站在洞上不算过关
    game::Level lg = flat(9, 5);
    lg.cells[size_t(2) * 9 + 6] = game::Cell::Goal;
    game::SimState sg = game::initial_state(lg);
    sg.form = game::Form::Split;
    sg.small[0] = {5, 2};
    sg.small[1] = {1, 1};
    game::StepResult rg = game::step(lg, sg, game::Dir::PlusX);
    CHECK(rg.kind == game::StepKind::Ok);
    CHECK(!sg.won);
}

void test_level_format() {
    std::string path = temp_test_path("format");
    {
        std::ofstream f(std::filesystem::u8path(path));
        CHECK(f.good());
        f << "name multi\n"
             "grid 9 5\n"
             "#########\n"
             "#S..#...#\n"
             "#...#...#\n"
             "#...#..O#\n"
             "#########\n"
             "end\n"
             "bridge A 4 1 4 2 lock-open\n"
             "bridge B 4 3 4 3 active lock-closed\n"
             "button round 2 2 A B\n";
        CHECK(f.good());
    }
    game::Level lv;
    std::string err;
    bool ok = game::load_level_file(path, &lv, &err);
    CHECK(ok);
    if (!ok) std::printf("  format error: %s\n", err.c_str());
    if (ok) {
        CHECK(lv.bridges.size() == 2);
        CHECK(lv.buttons.size() == 1);
        CHECK(lv.buttons[0].links.size() == 2);
        if (lv.bridges.size() == 2) {
            CHECK(lv.bridges[0].lock == game::BridgeLock::Open);
            CHECK(lv.bridges[1].lock == game::BridgeLock::Closed);
            CHECK(lv.bridges[1].initially_active);
        }
        if (!lv.buttons.empty() && lv.buttons[0].links.size() == 2) {
            CHECK(lv.buttons[0].links[0].bridge == 0);
            CHECK(lv.buttons[0].links[1].bridge == 1);
            CHECK(lv.buttons[0].links[0].action == game::ButtonLink::LockOpen);
            CHECK(lv.buttons[0].links[1].action == game::ButtonLink::LockClosed);
        }
    }
    std::remove(path.c_str());
}

void test_bad_level_bounds() {
    {
        std::string path = temp_test_path("huge_grid");
        {
            std::ofstream f(std::filesystem::u8path(path));
            CHECK(f.good());
            f << "grid 2000000000 2000000000\n";
        }
        game::Level lv;
        std::string err;
        CHECK(!game::load_level_file(path, &lv, &err));
        std::remove(path.c_str());
    }
    {
        std::string path = temp_test_path("huge_bridge");
        {
            std::ofstream f(std::filesystem::u8path(path));
            CHECK(f.good());
            f << "grid 5 5\n"
                 "#####\n"
                 "#S..#\n"
                 "#...#\n"
                 "#..O#\n"
                 "#####\n"
                 "end\n"
                 "bridge B 0 0 2147483647 2147483647\n";
        }
        game::Level lv;
        std::string err;
        CHECK(!game::load_level_file(path, &lv, &err));
        std::remove(path.c_str());
    }
}

void test_validation_edges() {
    auto write_file = [](const char* tag, const char* body) {
        std::string path = temp_test_path(tag);
        std::ofstream f(std::filesystem::u8path(path));
        CHECK(f.good());
        f << body;
        CHECK(f.good());
        return path;
    };

    {
        std::string path = write_file("leading_space",
            "name leading\n"
            "grid 5 5\n"
            "#####\n"
            "#S.O#\n"
            " #   \n"
            "#####\n"
            "#####\n"
            "end\n");
        game::Level lv;
        std::string err;
        CHECK(game::load_level_file(path, &lv, &err));
        std::remove(path.c_str());
    }
    {
        std::string path = write_file("start_on_wood",
            "name startwood\n"
            "grid 5 5\n"
            "#####\n"
            "#Hw.#\n"
            "#...#\n"
            "#..O#\n"
            "#####\n"
            "end\n");
        game::Level lv;
        std::string err;
        CHECK(!game::load_level_file(path, &lv, &err));
        std::remove(path.c_str());
    }
    {
        std::string path = write_file("duplicate_bridge",
            "name dupebridge\n"
            "grid 5 5\n"
            "#####\n"
            "#S..#\n"
            "#...#\n"
            "#..O#\n"
            "#####\n"
            "end\n"
            "bridge A 3 0 3 0\n"
            "bridge A 4 0 4 0\n");
        game::Level lv;
        std::string err;
        CHECK(!game::load_level_file(path, &lv, &err));
        std::remove(path.c_str());
    }
    {
        std::string path = write_file("x_on_wood",
            "name xonwood\n"
            "grid 5 5\n"
            "#####\n"
            "#S.w#\n"
            "#...#\n"
            "#..O#\n"
            "#####\n"
            "end\n"
            "bridge B 4 1 4 1\n"
            "button x 3 1 B\n");
        game::Level lv;
        std::string err;
        CHECK(!game::load_level_file(path, &lv, &err));
        std::remove(path.c_str());
    }
}

void test_level_orientation() {
    std::string path = temp_test_path("orientation");
    {
        std::ofstream f(std::filesystem::u8path(path));
        CHECK(f.good());
        f << "name orient\n"
             "grid 7 6\n"
             "#######\n"
             "#..V..#\n"
             "#.....#\n"
             "#..O..#\n"
             "#.....#\n"
             "#######\n"
             "end\n";
        CHECK(f.good());
    }
    game::Level lv;
    std::string err;
    bool ok = game::load_level_file(path, &lv, &err);
    CHECK(ok);
    if (!ok) std::printf("  orientation error: %s\n", err.c_str());
    if (ok) {
        // 文本第 0 行在画面上方；内部翻转后 V 的锚点应在 y=3，占 y=3/4。
        CHECK(lv.start.dy == 2);
        CHECK(lv.start.y == 3);
        CHECK(lv.at(3, 3) == game::Cell::Stone);
        CHECK(lv.at(3, 4) == game::Cell::Stone);
        CHECK(lv.at(3, 2) == game::Cell::Goal);
    }
    std::remove(path.c_str());
}

void test_fall_button_trigger() {
    game::Level lv = flat(9, 3);
    lv.cells[size_t(1) * 9 + 4] = game::Cell::Void;
    int bi = add_bridge(lv, {{6, 1}}, true);
    lv.buttons.push_back({4, 1, false, {L(bi, game::ButtonLink::Close)}});
    game::SimState st = game::initial_state(lv);
    st.form = game::Form::Big;
    st.block = {2, 1, 1, 1, 2};
    game::StepResult r = game::step(lv, st, game::Dir::PlusX);
    CHECK(r.kind == game::StepKind::Fall);
    CHECK(r.buttons.size() == 1);
    CHECK(!st.bridge_active[bi]);
    CHECK(!st.alive);
}

void test_button_retract_under_block() {
    game::Level lv = flat(9, 3);
    lv.cells[size_t(1) * 9 + 3] = game::Cell::Void;
    int bi = add_bridge(lv, {{3, 1}}, true);
    lv.buttons.push_back({2, 1, false, {L(bi, game::ButtonLink::Close)}});
    game::SimState st = game::initial_state(lv);
    st.form = game::Form::Big;
    st.block = {1, 1, 1, 1, 2};
    game::StepResult r = game::step(lv, st, game::Dir::PlusX);
    CHECK(r.kind == game::StepKind::Fall);
    CHECK(!st.bridge_active[bi]);
    CHECK(!st.alive);
}

void test_fall_side_direction() {
    {
        game::Level lv = flat(9, 5);
        lv.cells[size_t(2) * 9 + 2] = game::Cell::Void;
        game::SimState st = game::initial_state(lv);
        st.form = game::Form::Big;
        st.block = {1, 1, 1, 2, 1};  // 竖躺，向 +X 滚
        game::StepResult r = game::step(lv, st, game::Dir::PlusX);
        CHECK(r.kind == game::StepKind::Fall);
        CHECK(r.fall_dir == game::Dir::PlusY);  // 上方那格是虚空
    }
    {
        game::Level lv = flat(9, 5);
        lv.cells[size_t(2) * 9 + 2] = game::Cell::Void;
        game::SimState st = game::initial_state(lv);
        st.form = game::Form::Big;
        st.block = {1, 1, 2, 1, 1};  // 横躺，向 +Y 滚
        game::StepResult r = game::step(lv, st, game::Dir::PlusY);
        CHECK(r.kind == game::StepKind::Fall);
        CHECK(r.fall_dir == game::Dir::PlusX);  // 右侧那格是虚空
    }
    {
        game::Level lv = flat(9, 5);
        lv.cells[size_t(1) * 9 + 2] = game::Cell::Void;
        lv.cells[size_t(2) * 9 + 2] = game::Cell::Void;
        game::SimState st = game::initial_state(lv);
        st.form = game::Form::Big;
        st.block = {1, 1, 1, 2, 1};  // 竖躺，向 +X 滚
        game::StepResult r = game::step(lv, st, game::Dir::PlusX);
        CHECK(r.kind == game::StepKind::Fall);
        CHECK(r.fall_dir == game::Dir::PlusX);  // 两格都空，保持原方向
    }
}

void test_split_bridge_retract() {
    game::Level lv = flat(9, 5);
    lv.cells[size_t(1) * 9 + 5] = game::Cell::Void;
    int bi = add_bridge(lv, {{5, 1}}, true);
    lv.buttons.push_back({3, 1, false, {L(bi, game::ButtonLink::Close)}});
    game::SimState st = game::initial_state(lv);
    st.form = game::Form::Split;
    st.active = 0;
    st.small[0] = {2, 1};
    st.small[1] = {5, 1};
    st.bridge_active[bi] = 1;
    st.bridge_locked[bi] = 0;
    game::StepResult r = game::step(lv, st, game::Dir::PlusX);
    CHECK(r.kind == game::StepKind::Fall);
    CHECK(r.fall_small == 1);
    CHECK(!st.alive);
}

void test_split_concurrent_rolls() {
    game::Level lv = flat(11, 7);
    game::Game g;
    g.set_level(&lv);
    g.sim.form = game::Form::Split;
    g.sim.active = 0;
    g.sim.small[0] = {2, 2};
    g.sim.small[1] = {5, 4};
    CHECK(g.phase == game::Phase::Idle);
    CHECK(g.move(game::Dir::PlusX));
    CHECK(g.phase == game::Phase::Rolling);
    CHECK(g.small_rolls[0].active);
    CHECK(!g.move(game::Dir::PlusX));  // 同一个方块仍在翻滚
    g.switch_piece();
    CHECK(g.sim.active == 1);
    CHECK(g.move(game::Dir::PlusY));   // 另一个方块可以立刻开滚
    CHECK(g.small_rolls[1].active);
    for (int i = 0; i < 120 && g.phase == game::Phase::Rolling; ++i)
        g.update(1.0f / 120.0f);
    CHECK(g.phase == game::Phase::Idle);
    CHECK(!g.small_rolls[0].active && !g.small_rolls[1].active);
    CHECK((g.sim.small[0] == game::Small{3, 2}));
    CHECK((g.sim.small[1] == game::Small{5, 5}));
    CHECK(g.sim.active == 1);
}

void test_entry_gate() {
    game::Level lv = flat(9, 5);
    game::Game g;
    g.set_level(&lv);
    g.start_entry();
    CHECK(g.entry);
    CHECK(!g.move(game::Dir::PlusX));
    for (int i = 0; i < 260; ++i) g.update(1.0f / 120.0f);
    CHECK(!g.entry);
    CHECK(g.phase == game::Phase::Idle);
    CHECK(g.move(game::Dir::PlusX));
}

void test_levels(const std::string& dir) {
    std::string err;
    std::vector<game::Level> levels = game::load_levels_dir(dir, &err);
    CHECK(!levels.empty());
    if (levels.empty()) {
        std::printf("  加载错误: %s\n", err.c_str());
        return;
    }
    std::printf("loaded %zu levels from %s\n", levels.size(), dir.c_str());
    for (auto& lv : levels) {
        std::string e;
        CHECK(lv.validate(&e));
        game::Solution s = game::solve_level(lv);
        std::printf("  %-24s %2zu moves%s\n", lv.name.c_str(), s.moves.size(),
                    s.found ? "" : "  <-- UNSOLVED");
        CHECK(s.found);
        if (!s.found) continue;
        game::SimState st = game::initial_state(lv);
        for (const game::Move& m : s.moves) {
            if (m.kind == game::Move::Switch) {
                game::toggle_active(st);
                continue;
            }
            game::StepResult r = game::step(lv, st, m.dir);
            if (r.kind == game::StepKind::Fall) CHECK(false);
        }
        CHECK(st.won);

        // 同时走一遍表现层状态机（翻滚/分裂/合并/入洞）
        game::Game gtest;
        gtest.set_level(&lv);
        auto settle_split_fx = [&]() {
            for (int i = 0; i < 60 && gtest.split_fx_t > 0.0f; ++i)
                gtest.update(1.0f / 120.0f);
        };
        for (const game::Move& m : s.moves) {
            if (m.kind == game::Move::Switch) {
                settle_split_fx();
                gtest.switch_piece();
                continue;
            }
            gtest.move(m.dir);
            int guard = 0;
            while (gtest.phase == game::Phase::Rolling && guard++ < 240)
                gtest.update(1.0f / 120.0f);
            settle_split_fx();
            if (gtest.phase == game::Phase::Falling) break;
        }
        for (int i = 0; i < 300 && gtest.phase != game::Phase::Complete; ++i)
            gtest.update(1.0f / 120.0f);
        CHECK(gtest.phase == game::Phase::Complete);
    }
}

}  // namespace

int main(int argc, char** argv) {
    std::string dir = argc > 1 ? argv[1] : "levels";
    test_geometry();
    test_fall_and_wood();
    test_buttons();
    test_goal();
    test_bridge_support();
    test_split();
    test_split_concurrent_rolls();
    test_fall_button_trigger();
    test_button_retract_under_block();
    test_fall_side_direction();
    test_split_bridge_retract();
    test_level_format();
    test_bad_level_bounds();
    test_validation_edges();
    test_level_orientation();
    test_entry_gate();
    test_levels(dir);
    if (g_fail == 0) std::printf("ALL TESTS PASSED\n");
    else std::printf("%d FAILURES\n", g_fail);
    return g_fail == 0 ? 0 : 1;
}
