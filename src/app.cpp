#include "app.h"
#include "solver.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>

namespace app {
namespace {

constexpr int kNormal = 400;
constexpr int kSemi = 600;
constexpr int kBold = 700;

std::wstring two_digits(int n) {
    wchar_t b[8];
    std::swprintf(b, 8, L"%02d", n);
    return b;
}

std::wstring ellipsize(const std::wstring& s, float size, int weight, float maxw) {
    if (platform::text_width(size, weight, s) <= maxw) return s;
    std::wstring out = s;
    while (!out.empty() &&
           platform::text_width(size, weight, out + L"…") > maxw)
        out.pop_back();
    return out + L"…";
}

}  // namespace

bool App::init(const std::string& levels_dir, bool hidden) {
    levels_dir_ = levels_dir;
    levels_ = game::load_levels_dir(levels_dir, &error_);
    if (levels_.empty()) return false;
    names_.clear();
    hints_.clear();
    for (auto& lv : levels_) {
        names_.push_back(platform::to_wide(lv.name));
        hints_.push_back(platform::to_wide(lv.hint));
    }
    if (!platform::init(w_, h_, "3D Push Box", hidden)) return false;
    w_ = platform::width();
    h_ = platform::height();
    bind();
    scene_.menu_background(fb_);
    return true;
}

void App::bind() {
    fb_.bind(platform::pixels(), platform::width(), platform::height());
    ui_.r = &ui_r_;
    // 这里不能重置 ui_.mx/my：render() 每帧都会调用 bind()，重置会让点击坐标永远无效。
}

int App::run() {
    double last = platform::now();
    while (platform::running()) {
        platform::Input in;
        platform::poll(in);
        double tn = platform::now();
        float dt = float(tn - last);
        last = tn;
        if (dt > 0.05f) dt = 0.05f;
        ui_.mx = in.mx;
        ui_.my = in.my;
        ui_.mouse_down = in.mouse_down;
        ui_.click = in.mouse_click;
        action_ = Action{};
        update(dt, in);
        render();
        apply(action_);
        platform::present();
    }
    return 0;
}

void App::update(float dt, const platform::Input& in) {
    time_ += dt;
    if (screen_ == Screen::Levels) {
        int first = level_page_ * kPageSize;
        int count = std::max(0, std::min(int(levels_.size()), first + kPageSize) - first);
        if (focus_ < first) focus_ = first;
        if (focus_ >= first + count) focus_ = first + std::max(0, count - 1);
        bool left = in.key[platform::KeyLeft];
        bool right = in.key[platform::KeyRight];
        bool up = in.key[platform::KeyUp];
        bool down = in.key[platform::KeyDown];
        bool enter = in.key[platform::KeyEnter];
        if (left && !prev_left_) goto_page(level_page_ - 1);
        if (right && !prev_right_) goto_page(level_page_ + 1);
        if (in.wheel != 0) goto_page(level_page_ + (in.wheel > 0 ? -1 : 1));
        first = level_page_ * kPageSize;
        count = std::max(0, std::min(int(levels_.size()), first + kPageSize) - first);
        int local = std::max(0, std::min(count - 1, focus_ - first));
        if (count > 0 && up && !prev_up_) focus_ = first + (local + count - 1) % count;
        if (count > 0 && down && !prev_down_) focus_ = first + (local + 1) % count;
        if (count > 0 && enter && !prev_enter_) {
            action_ = Action{};
            action_.kind = Action::Start;
            action_.level = focus_;
        }
        prev_left_ = left;
        prev_right_ = right;
        prev_up_ = up;
        prev_down_ = down;
        prev_enter_ = enter;
        return;
    }
    if (current_ < 0) return;

    const bool esc = in.key[platform::KeyEsc];
    const bool rkey = in.key[platform::KeyR];
    const bool enter = in.key[platform::KeyEnter];
    const bool tkey = in.key[platform::KeyT];
    if (esc && !prev_esc_) {
        if (paused_) {
            paused_ = false;
        } else if (game_.phase == game::Phase::Complete) {
            demo_active_ = false;
            screen_ = Screen::Levels;
            level_page_ = std::max(0, current_) / kPageSize;
            focus_ = std::max(0, current_);
            prev_left_ = prev_right_ = prev_up_ = prev_down_ = prev_enter_ = true;
            prev_esc_ = prev_r_ = prev_t_ = true;
            return;
        } else {
            paused_ = true;
        }
    }
    if (rkey && !prev_r_) {
        demo_active_ = false;
        action_ = Action{};
        action_.kind = Action::Restart;
    }
    if (enter && !prev_enter_ && !paused_ && game_.phase == game::Phase::Complete) {
        action_ = Action{};
        action_.kind = current_ + 1 < int(levels_.size()) ? Action::Next : Action::Restart;
    }
    const bool demo_toggle = tkey && !prev_t_ && !paused_;
    if (demo_toggle) {
        action_ = Action{};
        action_.kind = Action::Demo;
    }
    prev_esc_ = esc;
    prev_r_ = rkey;
    prev_enter_ = enter;
    prev_t_ = tkey;

    if (paused_) return;

    const bool demo_frame = demo_active_;
    if (demo_active_ && !demo_toggle) {
        if (demo_delay_ > 0.0f) demo_delay_ = std::max(0.0f, demo_delay_ - dt);
        if (game_.phase == game::Phase::Idle && game_.split_fx_t <= 0.0f &&
            demo_delay_ <= 0.0f) {
            if (demo_index_ < demo_moves_.size()) {
                const game::Move m = demo_moves_[demo_index_];
                bool ok = false;
                if (m.kind == game::Move::Switch) {
                    const int before_active = game_.sim.active;
                    game_.switch_piece();
                    ok = game_.sim.active != before_active;
                    demo_delay_ = 0.09f;
                } else {
                    ok = game_.move(m.dir);
                }
                if (ok) {
                    ++demo_index_;
                    if (demo_index_ >= demo_moves_.size()) demo_active_ = false;
                } else if (m.kind == game::Move::Switch) {
                    // 分身动画尚未结束等情况下 switch_piece 会被拒绝，稍后重试。
                    demo_delay_ = 0.02f;
                } else {
                    demo_active_ = false;
                }
            } else {
                demo_active_ = false;
            }
        }
    }

    if (game_.phase != game::Phase::Complete) {
        if (!demo_frame) {
            if (in.key[platform::KeySpace]) game_.switch_piece();
            if (in.key[platform::KeyLeft]) game_.move(game::Dir::MinusX);
            if (in.key[platform::KeyRight]) game_.move(game::Dir::PlusX);
            if (in.key[platform::KeyUp]) game_.move(game::Dir::PlusY);
            if (in.key[platform::KeyDown]) game_.move(game::Dir::MinusY);
        }
        game_.update(dt);
    } else {
        game_.update(dt);
    }
}

void App::start_level(int index) {
    if (index < 0 || index >= int(levels_.size())) return;
    current_ = index;
    focus_ = index;
    game_.set_level(&levels_[index]);
    game_.start_entry();
    screen_ = Screen::Play;
    paused_ = false;
    demo_active_ = false;
    demo_moves_.clear();
    demo_index_ = 0;
    demo_delay_ = 0.0f;
    prev_esc_ = prev_r_ = prev_enter_ = prev_t_ = true;
}

void App::toggle_demo() {
    if (demo_active_) {
        demo_active_ = false;
        return;
    }
    if (current_ < 0) return;
    game::Solution sol = game::solve_level(levels_[size_t(current_)]);
    if (!sol.found) return;
    game_.reset();
    game_.skip_entry();
    paused_ = false;
    demo_moves_ = std::move(sol.moves);
    demo_index_ = 0;
    demo_delay_ = 0.12f;
    demo_active_ = true;
    prev_esc_ = prev_r_ = prev_enter_ = prev_t_ = true;
}

void App::apply(const Action& a) {
    switch (a.kind) {
        case Action::Start:
            start_level(a.level);
            break;
        case Action::Restart:
            demo_active_ = false;
            if (current_ >= 0) {
                game_.reset();
                game_.start_entry();
                paused_ = false;
            }
            break;
        case Action::Levels:
            demo_active_ = false;
            screen_ = Screen::Levels;
            paused_ = false;
            prev_left_ = prev_right_ = prev_up_ = prev_down_ = prev_enter_ = true;
            prev_esc_ = prev_r_ = prev_t_ = true;
            if (current_ >= 0) {
                level_page_ = current_ / kPageSize;
                focus_ = current_;
            } else {
                level_page_ = 0;
                focus_ = 0;
            }
            break;
        case Action::Next:
            if (current_ + 1 < int(levels_.size()))
                start_level(current_ + 1);
            else if (current_ >= 0) {
                game_.reset();
                game_.start_entry();
            }
            break;
        case Action::Resume:
            paused_ = false;
            break;
        case Action::Demo:
            toggle_demo();
            break;
        default:
            break;
    }
}

core::Rect App::card_rect(int index) const {
    const int local = index - level_page_ * kPageSize;
    const int cols = 4;
    const float cw = 280.0f, ch = 200.0f, gap = 22.0f;
    const int page_total = std::min(kPageSize, int(levels_.size()) - level_page_ * kPageSize);
    const int row = local / cols;
    const int first_in_row = row * cols;
    const int in_row = std::max(1, std::min(cols, page_total - first_in_row));
    const float row_width = in_row * cw + (in_row - 1) * gap;
    const float grid_x0 = (float(w_) - (cols * cw + (cols - 1) * gap)) * 0.5f;
    // 不足一整行的页（例如 33 关的第 5 页只有 1 张卡）整页居中，其余按左对齐网格排列。
    const float row_x0 = page_total < cols ? (float(w_) - row_width) * 0.5f : grid_x0;
    const int col = local % cols;
    return {row_x0 + col * (cw + gap), card_top() + row * (ch + gap), cw, ch};
}

float App::card_top() const { return 214.0f; }

int App::page_count() const {
    return std::max(1, (int(levels_.size()) + kPageSize - 1) / kPageSize);
}

void App::goto_page(int page) {
    level_page_ = std::max(0, std::min(page, page_count() - 1));
    focus_ = level_page_ * kPageSize;
}

void App::render() {
    bind();
    ui_r_.begin(fb_, scene_.atlas(), ui_cam_);
    if (screen_ == Screen::Levels)
        render_levels();
    else
        render_play();
}

void App::render_levels() {
    scene_.menu_background(fb_);
    const auto& th = ui_.theme;
    const int pages = page_count();
    int first = level_page_ * kPageSize;
    int last = std::min(int(levels_.size()), first + kPageSize);
    float x0 = (float(w_) - (4 * 280.0f + 3 * 22.0f)) * 0.5f;

    ui::label(ui_, L"3D 推箱子", x0, 40, 48, th.text, kBold);
    ui_r_.fill_round_rect({x0, 112, 72, 5}, 2.5f, th.accent, 1.0f);
    ui::label(ui_, L"选择关卡 · 方向键滚动，让方块竖着落进洞里", x0, 130, 26, th.muted, kNormal);

    char buf[128];
    std::snprintf(buf, sizeof(buf), "LEVELS %d", int(levels_.size()));
    ui::label(ui_, platform::to_wide(buf), float(w_) - 320, 24, 20, th.muted, kSemi);

    if (pages > 1) {
        ui::Hit page_hit;
        core::Rect page_box{float(w_) - 260, 64, 110, 44};
        ui_r_.fill_round_rect(page_box, 9.0f, core::rgba(22, 7, 8), 0.55f);
        ui_r_.stroke_round_rect(page_box, 9.0f, 1.0f, th.border, 0.55f);
        if (level_page_ > 0) {
            core::Rect prev{float(w_) - 320, 64, 50, 44};
            ui::button(ui_, prev, L"<", false, &page_hit, 24.0f);
            if (page_hit.clicked) goto_page(level_page_ - 1);
        }
        std::wstring page_text = std::to_wstring(level_page_ + 1) + L" / " +
                                 std::to_wstring(pages);
        ui::label_center(ui_, page_text, page_box, 22, th.muted, kSemi);
        if (level_page_ + 1 < pages) {
            core::Rect next{float(w_) - 140, 64, 50, 44};
            ui::button(ui_, next, L">", false, &page_hit, 24.0f);
            if (page_hit.clicked) goto_page(level_page_ + 1);
        }
    }

    first = level_page_ * kPageSize;
    last = std::min(int(levels_.size()), first + kPageSize);

    for (int i = first; i < last; ++i) {
        core::Rect r = card_rect(i);
        bool hover = r.contains(ui_.mx, ui_.my);
        bool focused = (i == focus_);
        ui::card(ui_, r, 16, hover || focused);
        if (hover || focused) ui_r_.stroke_round_rect(r, 16, focused ? 2.0f : 1.5f, th.accent, 0.85f);

        ui::label(ui_, two_digits(i + 1), r.x + 20, r.y + 4, 52, th.accent, kBold);
        ui::label(ui_, ellipsize(names_[size_t(i)], 34, kSemi, r.w - 40), r.x + 20, r.y + 76,
                  34, th.text, kSemi);
        ui::label(ui_, ellipsize(hints_[size_t(i)], 22, kNormal, r.w - 40), r.x + 20, r.y + 124,
                  22, th.muted, kNormal);

        if (ui::hit_test(ui_, r).clicked) {
            action_ = Action{};
            action_.kind = Action::Start;
            action_.level = i;
        }
    }

    if (!error_.empty())
        ui::label(ui_, ellipsize(platform::to_wide(error_), 22, kNormal, float(w_) - 120), 60,
                  float(h_) - 96, 22, 0xFFFF8080, kNormal);

    ui::label(ui_, L"EGE 25.11 · 软件 3D 渲染 · 关卡文件位于 levels/*.txt", 60, float(h_) - 44,
              22, th.muted, kNormal);
    if (pages > 1)
        ui::label(ui_, L"↑ ↓ 选择 · Enter 进入 · ← → 翻页", float(w_) - 470, float(h_) - 44,
                  20, th.muted, kSemi);
}

void App::render_play() {
    if (current_ < 0) return;
    const game::Level& lv = levels_[size_t(current_)];
    const auto& th = ui_.theme;
    scene_.render(fb_, lv, game_);

    // 顶部信息栏
    ui_r_.fill_rect({0, 0, float(w_), 112}, core::rgba(8, 2, 4), 0.65f);
    ui_r_.fill_rect({0, 112, float(w_), 1}, core::rgba(255, 92, 52), 0.12f);
    ui::label(ui_, L"第 " + two_digits(current_ + 1) + L" 关", 30, 8, 28, th.muted, kSemi);
    ui::label(ui_, ellipsize(names_[size_t(current_)], 44, kSemi, float(w_) - 670), 30, 36,
              44, th.text, kSemi);

    std::wstring moves = L"步数 " + std::to_wstring(game_.moves);
    ui::label(ui_, moves, float(w_) - 610, 44, 28, th.muted, kNormal);
    if (demo_active_) {
        std::wstring progress = L"自动演示 " + std::to_wstring(demo_index_) + L" / " +
                                std::to_wstring(demo_moves_.size());
        ui::label(ui_, progress, float(w_) - 610, 14, 20, th.accent, kSemi);
    }

    core::Rect demo{float(w_) - 430, 30, 120, 54};
    core::Rect restart{float(w_) - 300, 30, 130, 54};
    core::Rect levels{float(w_) - 160, 30, 120, 54};
    bool interactive = !paused_ && game_.phase != game::Phase::Complete;
    ui::Hit h;
    ui::button(ui_, demo, demo_active_ ? L"停止 T" : L"演示 T", false, &h);
    if (!paused_ && h.clicked) {
        action_ = Action{};
        action_.kind = Action::Demo;
    }
    ui::button(ui_, restart, L"重玩 R", false, &h);
    if (interactive && h.clicked) {
        action_ = Action{};
        action_.kind = Action::Restart;
    }
    ui::button(ui_, levels, L"选关", false, &h);
    if (interactive && h.clicked) {
        action_ = Action{};
        action_.kind = Action::Levels;
    }

    // 底部提示
    ui_r_.fill_rect({0, float(h_ - 70), float(w_), 70}, core::rgba(8, 2, 4), 0.58f);
    ui::label(ui_, ellipsize(hints_[size_t(current_)], 26, kNormal, float(w_) - 800), 30,
              float(h_) - 51, 26, th.muted, kNormal);
    ui::label(ui_, L"方向键 / WASD 滚动 · 空格 切换分身 · R 重玩 · Esc 暂停 · T 演示", float(w_) - 730,
              float(h_) - 48, 22, th.muted, kNormal);

    if (game_.phase == game::Phase::Complete) {
        ui::dim(ui_, 0.66f);
        core::Rect card{float(w_ / 2 - 310), float(h_ / 2 - 190), 620, 380};
        ui::card(ui_, card, 20, false);
        ui::label(ui_, L"过关", card.x + 40, card.y + 28, 58, th.success, kBold);
        std::wstring sub = L"第 " + two_digits(current_ + 1) + L" 关 · 步数 " +
                           std::to_wstring(game_.moves);
        ui::label(ui_, sub, card.x + 44, card.y + 116, 28, th.muted, kNormal);

        core::Rect b1{card.x + 40, card.y + 260, 210, 58};
        core::Rect b2{card.x + 266, card.y + 260, 140, 58};
        core::Rect b3{card.x + 422, card.y + 260, 140, 58};
        bool next_exists = current_ + 1 < int(levels_.size());
        ui::button(ui_, b1, next_exists ? L"下一关 Enter" : L"再玩一次 Enter", true, &h);
        if (h.clicked) {
            action_ = Action{};
            action_.kind = next_exists ? Action::Next : Action::Restart;
        }
        ui::button(ui_, b2, L"重玩 R", false, &h);
        if (h.clicked) {
            action_ = Action{};
            action_.kind = Action::Restart;
        }
        ui::button(ui_, b3, L"选关 Esc", false, &h);
        if (h.clicked) {
            action_ = Action{};
            action_.kind = Action::Levels;
        }
    } else if (paused_) {
        ui::dim(ui_, 0.62f);
        core::Rect card{float(w_ / 2 - 240), float(h_ / 2 - 180), 480, 360};
        ui::card(ui_, card, 20, false);
        ui::label(ui_, L"暂停", card.x + 36, card.y + 22, 44, th.text, kSemi);
        core::Rect b1{card.x + 115, card.y + 96, 250, 54};
        core::Rect b2{card.x + 115, card.y + 166, 250, 54};
        core::Rect b3{card.x + 115, card.y + 236, 250, 54};
        ui::button(ui_, b1, L"继续 Esc", true, &h);
        if (h.clicked) {
            action_ = Action{};
            action_.kind = Action::Resume;
        }
        ui::button(ui_, b2, L"重玩 R", false, &h);
        if (h.clicked) {
            action_ = Action{};
            action_.kind = Action::Restart;
        }
        ui::button(ui_, b3, L"选关", false, &h);
        if (h.clicked) {
            action_ = Action{};
            action_.kind = Action::Levels;
        }
    }
}

bool App::bench(int frames) {
    if (levels_.empty()) return false;
    frames = std::max(1, frames);
    int total_frames = 0;
    double total_ms = 0.0;
    double worst_ms = 0.0;
    int worst_level = 0;
    for (int i = 0; i < int(levels_.size()); ++i) {
        start_level(i);
        game_.skip_entry();
        for (int warm = 0; warm < 6; ++warm) {
            action_ = Action{};
            ui_.mx = ui_.my = -100;
            render();
        }
        double t0 = platform::now();
        for (int f = 0; f < frames; ++f) {
            action_ = Action{};
            ui_.mx = ui_.my = -100;
            render();
        }
        double dt = platform::now() - t0;
        double ms = dt * 1000.0 / frames;
        std::printf("bench level %02d: %6.2f ms/frame (%4.0f fps)\n", i + 1, ms,
                    frames / std::max(1e-6, dt));
        total_frames += frames;
        total_ms += dt * 1000.0;
        if (ms > worst_ms) {
            worst_ms = ms;
            worst_level = i + 1;
        }
    }
    std::printf("bench: %d levels x %d frames, avg %.2f ms/frame (%.0f fps), worst level %02d %.2f ms\n",
                int(levels_.size()), frames, total_ms / std::max(1, total_frames),
                total_frames / std::max(1e-6, total_ms / 1000.0), worst_level, worst_ms);
    return true;
}

bool App::shot_level(int index, const char* path) {
    if (index < 0 || index >= int(levels_.size())) return false;
    start_level(index);
    game_.skip_entry();
    action_ = Action{};
    ui_.mx = ui_.my = -100;
    render();
    return platform::save_png(path);
}

bool App::shot_menu(const char* path) { return shot_menu_page(0, path); }

bool App::shot_menu_page(int page, const char* path) {
    screen_ = Screen::Levels;
    goto_page(page);
    action_ = Action{};
    ui_.mx = ui_.my = -100;
    render();
    return platform::save_png(path);
}

bool App::shot_entry(int index, int frames, const char* path) {
    if (index < 0 || index >= int(levels_.size())) return false;
    start_level(index);
    for (int i = 0; i < frames; ++i) game_.update(1.0f / 120.0f);
    action_ = Action{};
    ui_.mx = ui_.my = -100;
    render();
    return platform::save_png(path);
}

bool App::shot_demo(int index, int frames, const char* path) {
    if (index < 0 || index >= int(levels_.size())) return false;
    start_level(index);
    toggle_demo();
    if (!demo_active_) return false;
    for (int i = 0; i < frames; ++i) {
        platform::Input in{};
        update(1.0f / 120.0f, in);
    }
    action_ = Action{};
    ui_.mx = ui_.my = -100;
    render();
    return platform::save_png(path);
}

bool App::shot_win(int index, const char* path) {
    if (index < 0 || index >= int(levels_.size())) return false;
    start_level(index);
    game_.skip_entry();
    game_.phase = game::Phase::Complete;
    action_ = Action{};
    ui_.mx = ui_.my = -100;
    render();
    return platform::save_png(path);
}

bool App::shot_pause(int index, const char* path) {
    if (index < 0 || index >= int(levels_.size())) return false;
    start_level(index);
    game_.skip_entry();
    paused_ = true;
    action_ = Action{};
    ui_.mx = ui_.my = -100;
    render();
    return platform::save_png(path);
}

bool App::shot_roll(int index, int dir, const char* path) {
    if (index < 0 || index >= int(levels_.size())) return false;
    start_level(index);
    game_.skip_entry();
    const game::Dir dirs[4] = {game::Dir::PlusX, game::Dir::MinusX, game::Dir::PlusY,
                               game::Dir::MinusY};
    game_.move(dirs[dir & 3]);
    // 推进到翻滚中段
    for (int i = 0; i < 16; ++i) game_.update(1.0f / 120.0f);
    action_ = Action{};
    ui_.mx = ui_.my = -100;
    render();
    return platform::save_png(path);
}

bool App::shot_after(int index, const std::string& moves, const char* path, int settle) {
    if (index < 0 || index >= int(levels_.size())) return false;
    start_level(index);
    game_.skip_entry();
    for (size_t mi = 0; mi < moves.size(); ++mi) {
        char c = moves[mi];
        bool more = (mi + 1 < moves.size());
        if (c == 'S' || c == 's') {
            for (int i = 0; i < 60 && game_.split_fx_t > 0.0f; ++i)
                game_.update(1.0f / 120.0f);
            game_.switch_piece();
            continue;
        }
        game::Dir d = game::Dir::PlusX;
        switch (c) {
            case 'L': case 'l': d = game::Dir::MinusX; break;
            case 'U': case 'u': d = game::Dir::PlusY; break;
            case 'D': case 'd': d = game::Dir::MinusY; break;
            default: d = game::Dir::PlusX; break;
        }
        game_.move(d);
        while (game_.phase == game::Phase::Rolling) game_.update(1.0f / 120.0f);
        if (more) {
            for (int i = 0; i < 60 && game_.split_fx_t > 0.0f; ++i)
                game_.update(1.0f / 120.0f);
        }
        if (game_.phase == game::Phase::Falling) break;
        if (game_.phase == game::Phase::Winning) break;
    }
    for (int i = 0; i < settle; ++i) game_.update(1.0f / 120.0f);  // 让桥/按钮过渡到位
    action_ = Action{};
    ui_.mx = ui_.my = -100;
    render();
    return platform::save_png(path);
}

}  // namespace app
