// 应用层：选关、游戏画面、HUD、暂停/过关界面与输入分派。
#pragma once

#include "core.h"
#include "game.h"
#include "level.h"
#include "platform.h"
#include "raster.h"
#include "scene.h"
#include "solver.h"
#include "ui.h"

#include <string>
#include <vector>

namespace app {

struct Action {
    enum Kind { None, Start, Restart, Levels, Next, Resume, Demo } kind = None;
    int level = 0;
};

class App {
public:
    bool init(const std::string& levels_dir, bool hidden);
    int run();

    bool shot_level(int index, const char* path);
    bool shot_menu(const char* path);
    bool shot_menu_page(int page, const char* path);
    bool shot_win(int index, const char* path);
    bool shot_pause(int index, const char* path);
    bool shot_roll(int index, int dir, const char* path);
    bool shot_after(int index, const std::string& moves, const char* path, int settle = 30);
    bool shot_entry(int index, int frames, const char* path);
    bool shot_demo(int index, int frames, const char* path);
    bool bench(int frames);

    const std::string& error() const { return error_; }

private:
    enum class Screen { Levels, Play };

    void bind();
    void update(float dt, const platform::Input& in);
    void render();
    void render_levels();
    void render_play();
    void apply(const Action& a);
    void start_level(int index);
    void toggle_demo();

    core::Rect card_rect(int index) const;
    float card_top() const;
    int page_count() const;
    void goto_page(int page);

    static constexpr int kPageSize = 8;

    std::vector<game::Level> levels_;
    std::vector<std::wstring> names_;
    std::vector<std::wstring> hints_;
    std::string levels_dir_;
    std::string error_;

    game::Game game_;
    render::SceneRenderer scene_;
    render::Rasterizer ui_r_;
    core::Camera ui_cam_;
    core::Framebuffer fb_;

    Screen screen_ = Screen::Levels;
    int current_ = -1;
    int level_page_ = 0;
    int focus_ = 0;
    bool prev_left_ = false, prev_right_ = false, prev_up_ = false, prev_down_ = false,
         prev_enter_ = false, prev_esc_ = false, prev_r_ = false, prev_t_ = false;
    bool paused_ = false;

    bool demo_active_ = false;
    std::vector<game::Move> demo_moves_;
    size_t demo_index_ = 0;
    float demo_delay_ = 0.0f;
    float time_ = 0.0f;

    ui::Context ui_;
    Action action_;
    int w_ = 1280, h_ = 720;
};

}  // namespace app
