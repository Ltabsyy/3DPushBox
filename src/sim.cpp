#include "sim.h"

#include <algorithm>
#include <cmath>

namespace game {

RollGeom roll_geometry(const Block& b, Dir d) {
    RollGeom g;
    g.dir = dir_vec(d);
    switch (d) {
        case Dir::PlusX:
            g.pivot = {float(b.x + b.dx), float(b.y) + b.dy * 0.5f, 0};
            break;
        case Dir::MinusX:
            g.pivot = {float(b.x), float(b.y) + b.dy * 0.5f, 0};
            break;
        case Dir::PlusY:
            g.pivot = {float(b.x) + b.dx * 0.5f, float(b.y + b.dy), 0};
            break;
        default:
            g.pivot = {float(b.x) + b.dx * 0.5f, float(b.y), 0};
            break;
    }
    return g;
}

Block rolled_block(const Block& b, Dir d) {
    RollGeom g = roll_geometry(b, d);
    const float minx0 = float(b.x), maxx0 = float(b.x + b.dx);
    const float miny0 = float(b.y), maxy0 = float(b.y + b.dy);
    const float minz0 = 0.0f, maxz0 = float(b.dz);

    float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f, minz = 1e9f, maxz = -1e9f;
    for (int ix = 0; ix <= 1; ++ix)
        for (int iy = 0; iy <= 1; ++iy)
            for (int iz = 0; iz <= 1; ++iz) {
                core::Vec3 p{ix ? maxx0 : minx0, iy ? maxy0 : miny0, iz ? maxz0 : minz0};
                core::Vec3 r = p - g.pivot;
                float along = r.x * g.dir.x + r.y * g.dir.y;
                core::Vec3 perp = r - g.dir * along;
                perp.z = 0;
                // 90°：along' = z, z' = -along
                core::Vec3 q = g.pivot + g.dir * r.z + perp + core::Vec3{0, 0, -along};
                minx = std::min(minx, q.x); maxx = std::max(maxx, q.x);
                miny = std::min(miny, q.y); maxy = std::max(maxy, q.y);
                minz = std::min(minz, q.z); maxz = std::max(maxz, q.z);
            }

    Block out;
    out.x = int(std::lround(minx));
    out.y = int(std::lround(miny));
    out.dx = int(std::lround(maxx - minx));
    out.dy = int(std::lround(maxy - miny));
    out.dz = int(std::lround(maxz - minz));
    return out;
}

SimState initial_state(const Level& lv) {
    SimState st;
    st.block = {lv.start.x, lv.start.y, lv.start.dx, lv.start.dy, lv.start.dz};
    st.bridge_active.assign(lv.bridges.size(), 0);
    for (size_t i = 0; i < lv.bridges.size(); ++i)
        st.bridge_active[i] = lv.bridges[i].initially_active ? 1 : 0;
    st.bridge_locked.assign(lv.bridges.size(), 0);
    st.wood_broken.assign(size_t(lv.w) * size_t(lv.h), 0);
    return st;
}

bool solid(const Level& lv, const SimState& st, int x, int y) {
    if (!lv.inside(x, y)) return false;
    Cell c = lv.at(x, y);
    if (c != Cell::Void) return true;  // 石/木/洞都提供支撑（竖着站洞上会先判胜）
    int bi = lv.bridge_at_cell(x, y);
    return bi >= 0 && bi < int(st.bridge_active.size()) && st.bridge_active[bi] != 0;
}

namespace {

core::Vec2i delta(Dir d) {
    switch (d) {
        case Dir::PlusX: return {1, 0};
        case Dir::MinusX: return {-1, 0};
        case Dir::PlusY: return {0, 1};
        default: return {0, -1};
    }
}

void press_button(const Level& lv, SimState& st, size_t i) {
    const ButtonDef& b = lv.buttons[i];
    for (const ButtonLink& link : b.links) {
        const int bi = link.bridge;
        if (bi < 0 || bi >= int(st.bridge_active.size())) continue;
        if (st.bridge_locked[bi]) continue;
        switch (link.action) {
            case ButtonLink::Open:
                st.bridge_active[bi] = 1;
                break;
            case ButtonLink::Close:
                st.bridge_active[bi] = 0;
                break;
            case ButtonLink::LockOpen:
                st.bridge_active[bi] = 1;
                st.bridge_locked[bi] = 1;
                break;
            case ButtonLink::LockClosed:
                st.bridge_active[bi] = 0;
                st.bridge_locked[bi] = 1;
                break;
            default:
                st.bridge_active[bi] ^= 1;
                break;
        }
    }
}

// 桥收回后，站在桥上的小方块要朝桥外滚下去。优先选桥的轴向，
// 再选第一个当前没有支撑的相邻格。
Dir bridge_fall_dir(const Level& lv, const SimState& st, const Small& s) {
    std::vector<Dir> cand;
    int bi = lv.bridge_at_cell(s.x, s.y);
    if (bi >= 0 && bi < int(lv.bridges.size())) {
        int minx = lv.bridges[bi].cells[0].x, maxx = minx;
        int miny = lv.bridges[bi].cells[0].y, maxy = miny;
        for (const core::Vec2i& c : lv.bridges[bi].cells) {
            minx = std::min(minx, c.x);
            maxx = std::max(maxx, c.x);
            miny = std::min(miny, c.y);
            maxy = std::max(maxy, c.y);
        }
        if (maxx > minx) {
            bool left = (s.x - minx <= maxx - s.x);
            cand.push_back(left ? Dir::MinusX : Dir::PlusX);
            cand.push_back(left ? Dir::PlusX : Dir::MinusX);
        } else if (maxy > miny) {
            bool down = (s.y - miny <= maxy - s.y);
            cand.push_back(down ? Dir::MinusY : Dir::PlusY);
            cand.push_back(down ? Dir::PlusY : Dir::MinusY);
        }
    }
    for (Dir d : {Dir::PlusX, Dir::MinusX, Dir::PlusY, Dir::MinusY}) {
        bool seen = false;
        for (Dir e : cand) seen = seen || (e == d);
        if (!seen) cand.push_back(d);
    }
    for (Dir d : cand) {
        core::Vec2i dv = delta(d);
        if (!solid(lv, st, s.x + dv.x, s.y + dv.y)) return d;
    }
    return cand.empty() ? Dir::PlusX : cand[0];
}

// 平躺的大方块如果只有一侧失去支撑，朝缺支撑的那一侧滚下去，
// 而不是继续沿原来的滚动方向穿过仍然存在的地板。
Dir unsupported_side_dir(const Block& b, int vx, int vy, Dir fallback) {
    if (vx < 0) return fallback;
    const float cx = float(b.x) + b.dx * 0.5f;
    const float cy = float(b.y) + b.dy * 0.5f;
    const float px = float(vx) + 0.5f;
    const float py = float(vy) + 0.5f;
    if (b.dx > 1 && std::fabs(px - cx) > 0.25f) return px < cx ? Dir::MinusX : Dir::PlusX;
    if (b.dy > 1 && std::fabs(py - cy) > 0.25f) return py < cy ? Dir::MinusY : Dir::PlusY;
    return fallback;
}

}  // namespace

StepResult step(const Level& lv, SimState& st, Dir d) {
    StepResult res;

    if (st.form == Form::Split) {
        Small& cur = st.small[st.active];
        Small& other = st.small[1 - st.active];
        core::Vec2i dv = delta(d);
        int nx = cur.x + dv.x, ny = cur.y + dv.y;
        res.from = {cur.x, cur.y, 1, 1, 1};
        res.to = {nx, ny, 1, 1, 1};

        if (nx == other.x && ny == other.y) return res;  // 被另一块挡住
        cur = {nx, ny};

        if (!solid(lv, st, nx, ny)) {
            st.alive = false;
            res.kind = StepKind::Fall;
            res.fall_small = st.active;
            res.fall_dir = d;
            return res;
        }

        // 小方块只能触发圆形按钮
        for (size_t i = 0; i < lv.buttons.size(); ++i) {
            const ButtonDef& b = lv.buttons[i];
            if (!b.hard && b.x == nx && b.y == ny) {
                press_button(lv, st, i);
                res.buttons.push_back(int(i));
            }
        }

        // 按钮把桥收回后，重新检查两个小方块的支撑。
        if (!solid(lv, st, cur.x, cur.y)) {
            st.alive = false;
            res.kind = StepKind::Fall;
            res.fall_small = st.active;
            res.fall_dir = d;
            return res;
        }
        if (!solid(lv, st, other.x, other.y)) {
            st.alive = false;
            res.kind = StepKind::Fall;
            res.fall_small = 1 - st.active;
            res.fall_dir = bridge_fall_dir(lv, st, other);
            return res;
        }

        // 相邻即合并成 1x1x2（朝向由两块的位置决定）
        int dx = nx - other.x, dy = ny - other.y;
        if ((dx == 0 && (dy == 1 || dy == -1)) || (dy == 0 && (dx == 1 || dx == -1))) {
            if (dx != 0) {
                st.block = {std::min(nx, other.x), ny, 2, 1, 1};
            } else {
                st.block = {nx, std::min(ny, other.y), 1, 2, 1};
            }
            st.form = Form::Big;
            st.active = 0;
            res.merge = true;
        }
        return res;
    }

    Block to = rolled_block(st.block, d);
    res.from = st.block;
    res.to = to;
    st.block = to;

    if (to.standing() && lv.at(to.x, to.y) == Cell::Goal) {
        st.won = true;
        res.kind = StepKind::Win;
        return res;
    }

    bool fall = false;
    int vx = -1, vy = -1;
    int fall_count = 0;
    for (int i = 0; i < to.dx; ++i)
        for (int j = 0; j < to.dy; ++j)
            if (!solid(lv, st, to.x + i, to.y + j)) {
                fall = true;
                if (fall_count == 0) {
                    vx = to.x + i;
                    vy = to.y + j;
                }
                ++fall_count;
            }
    if (fall) {
        // 只有一侧悬空时朝空的那边翻；两格都悬空则保持原来的滚动方向。
        res.fall_dir = (fall_count == 1) ? unsupported_side_dir(to, vx, vy, d) : d;
        // 半躺在圆形按钮上掉下去时，也会短暂触发按钮。
        for (size_t i = 0; i < lv.buttons.size(); ++i) {
            const ButtonDef& b = lv.buttons[i];
            if (!b.hard && to.contains(b.x, b.y)) {
                press_button(lv, st, i);
                res.buttons.push_back(int(i));
            }
        }
        st.alive = false;
        res.kind = StepKind::Fall;
        return res;
    }

    if (to.standing()) {
        Cell under = lv.at(to.x, to.y);
        if (under == Cell::Wood) {
            st.wood_broken[size_t(to.y) * size_t(lv.w) + size_t(to.x)] = 1;
            st.alive = false;
            res.kind = StepKind::Fall;
            res.broke_wood = true;
            res.fall_dir = d;
            return res;
        }
    }

    for (size_t i = 0; i < lv.buttons.size(); ++i) {
        const ButtonDef& b = lv.buttons[i];
        bool occupied = b.hard ? (to.standing() && to.x == b.x && to.y == b.y)
                               : to.contains(b.x, b.y);
        if (occupied) {
            press_button(lv, st, i);
            res.buttons.push_back(int(i));
        }
    }

    // 按钮可能把方块脚下的桥收回，必须在按钮生效后重新检查支撑。
    int rx = -1, ry = -1, rcount = 0;
    for (int i = 0; i < to.dx; ++i)
        for (int j = 0; j < to.dy; ++j)
            if (!solid(lv, st, to.x + i, to.y + j)) {
                if (rcount == 0) {
                    rx = to.x + i;
                    ry = to.y + j;
                }
                ++rcount;
            }
    if (rcount > 0) {
        res.fall_dir = (rcount == 1) ? unsupported_side_dir(to, rx, ry, d) : d;
        st.alive = false;
        res.kind = StepKind::Fall;
        return res;
    }

    // 分裂开关：大方块竖着站上去时，两个小方块分别被传送到 A / B 两个目的地
    for (const SplitDef& s : lv.splits) {
        if (to.standing() && to.x == s.x && to.y == s.y) {
            st.form = Form::Split;
            st.small[0] = {s.ax, s.ay};  // A：默认灵魂
            st.small[1] = {s.bx, s.by};  // B
            st.active = 0;
            res.split = true;
            break;
        }
    }
    return res;
}

std::string state_key(const Level& lv, const SimState& st) {
    std::string k;
    k.reserve(32 + lv.bridges.size());
    k.push_back(char(st.form));
    if (st.form == Form::Big) {
        k.push_back(char(st.block.x));
        k.push_back(char(st.block.y));
        k.push_back(char(st.block.dx));
        k.push_back(char(st.block.dy));
        k.push_back(char(st.block.dz));
    } else {
        k.push_back(char(st.small[0].x));
        k.push_back(char(st.small[0].y));
        k.push_back(char(st.small[1].x));
        k.push_back(char(st.small[1].y));
        k.push_back(char(st.active));
    }
    for (size_t i = 0; i < st.bridge_active.size(); ++i) {
        unsigned v = (st.bridge_active[i] ? 1u : 0u) |
                     (i < st.bridge_locked.size() && st.bridge_locked[i] ? 2u : 0u);
        k.push_back(char(v));
    }
    return k;
}

}  // namespace game

