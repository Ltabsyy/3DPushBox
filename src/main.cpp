#include "app.h"

#include "platform.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include <windows.h>
#include <shellapi.h>

namespace {

std::string wide_to_utf8(const wchar_t* s) {
    int need = WideCharToMultiByte(CP_UTF8, 0, s, -1, nullptr, 0, nullptr, nullptr);
    if (need <= 1) return {};
    std::string out(size_t(need), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s, -1, out.data(), need, nullptr, nullptr);
    out.resize(size_t(need - 1));
    return out;
}

std::vector<std::string> command_line_args() {
    std::vector<std::string> out;
    int n = 0;
    LPWSTR* w = CommandLineToArgvW(GetCommandLineW(), &n);
    if (!w) return out;
    for (int i = 0; i < n; ++i) out.push_back(wide_to_utf8(w[i]));
    LocalFree(w);
    return out;
}

bool is_dir(const std::string& p) {
    std::error_code ec;
    try {
        return std::filesystem::is_directory(std::filesystem::u8path(p), ec);
    } catch (...) {
        return false;
    }
}

std::string find_levels_dir() {
    const std::string exe = platform::exe_dir();
    const std::string candidates[] = {exe + "levels", exe + "../levels", "levels", "../levels"};
    for (const auto& c : candidates)
        if (!c.empty() && is_dir(c)) return c;
    return "levels";
}

struct Config {
    enum Mode { Run, Shot, Menu, MenuPage, Win, Pause, Roll, After, Entry, DemoShot, Bench } mode = Run;
    std::string levels_dir;
    int level = 0;
    int dir = 0;
    int page = 0;
    int frames = 0;
    std::string moves;
    std::string out;
};

int run_app(const Config& cfg, bool gui) {
    app::App a;
    if (!a.init(cfg.levels_dir, cfg.mode != Config::Run)) {
        std::string msg = a.error().empty() ? "无法加载关卡（levels 目录）" : a.error();
        if (gui)
            MessageBoxW(nullptr, platform::to_wide(msg).c_str(), L"3D 推箱子",
                        MB_ICONERROR | MB_OK);
        else
            std::fprintf(stderr, "%s\n", msg.c_str());
        return 1;
    }

    bool ok = true;
    switch (cfg.mode) {
        case Config::Run: return a.run();
        case Config::Shot: ok = a.shot_level(cfg.level, cfg.out.c_str()); break;
        case Config::Menu: ok = a.shot_menu(cfg.out.c_str()); break;
        case Config::MenuPage: ok = a.shot_menu_page(cfg.page, cfg.out.c_str()); break;
        case Config::Win: ok = a.shot_win(cfg.level, cfg.out.c_str()); break;
        case Config::Pause: ok = a.shot_pause(cfg.level, cfg.out.c_str()); break;
        case Config::Roll: ok = a.shot_roll(cfg.level, cfg.dir, cfg.out.c_str()); break;
        case Config::After: ok = a.shot_after(cfg.level, cfg.moves, cfg.out.c_str(), cfg.frames); break;
        case Config::Entry: ok = a.shot_entry(cfg.level, cfg.frames, cfg.out.c_str()); break;
        case Config::DemoShot: ok = a.shot_demo(cfg.level, cfg.frames, cfg.out.c_str()); break;
        case Config::Bench: ok = a.bench(cfg.frames); break;
    }
    if (!ok) {
        std::string msg = "截图失败: " + cfg.out;
        if (gui)
            MessageBoxW(nullptr, platform::to_wide(msg).c_str(), L"3D 推箱子", MB_ICONERROR);
        else std::fprintf(stderr, "%s\n", msg.c_str());
        return 1;
    }
    return 0;
}

}  // namespace

int main(int, char**) {
    Config cfg;
    cfg.levels_dir = find_levels_dir();

    std::vector<std::string> args = command_line_args();
    std::vector<char*> argv;
    argv.reserve(args.size());
    for (auto& s : args) argv.push_back(s.data());
    const int argc = int(argv.size());

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto need = [&](int n) {
            if (i + n >= argc) {
                std::fprintf(stderr, "参数不足: %s\n", arg.c_str());
                std::exit(2);
            }
        };
        try {
            if (arg == "--levels") {
                need(1);
                cfg.levels_dir = argv[++i];
            } else if (arg == "--shot") {
                need(2);
                cfg.mode = Config::Shot;
                cfg.level = std::stoi(argv[++i]) - 1;
                cfg.out = argv[++i];
            } else if (arg == "--shot-menu") {
                need(1);
                cfg.mode = Config::Menu;
                cfg.out = argv[++i];
            } else if (arg == "--shot-menu-page") {
                need(2);
                cfg.mode = Config::MenuPage;
                cfg.page = std::stoi(argv[++i]) - 1;
                cfg.out = argv[++i];
            } else if (arg == "--shot-win") {
                need(2);
                cfg.mode = Config::Win;
                cfg.level = std::stoi(argv[++i]) - 1;
                cfg.out = argv[++i];
            } else if (arg == "--shot-pause") {
                need(2);
                cfg.mode = Config::Pause;
                cfg.level = std::stoi(argv[++i]) - 1;
                cfg.out = argv[++i];
            } else if (arg == "--shot-roll") {
                need(3);
                cfg.mode = Config::Roll;
                cfg.level = std::stoi(argv[++i]) - 1;
                std::string d = argv[++i];
                cfg.dir = (d == "L" || d == "l") ? 1 : (d == "U" || d == "u") ? 2
                          : (d == "D" || d == "d") ? 3
                                                   : 0;
                cfg.out = argv[++i];
            } else if (arg == "--shot-after") {
                need(3);
                cfg.mode = Config::After;
                cfg.level = std::stoi(argv[++i]) - 1;
                cfg.moves = argv[++i];
                cfg.frames = 30;
                cfg.out = argv[++i];
            } else if (arg == "--shot-after-frames") {
                need(4);
                cfg.mode = Config::After;
                cfg.level = std::stoi(argv[++i]) - 1;
                cfg.moves = argv[++i];
                cfg.frames = std::stoi(argv[++i]);
                cfg.out = argv[++i];
            } else if (arg == "--shot-entry") {
                need(3);
                cfg.mode = Config::Entry;
                cfg.level = std::stoi(argv[++i]) - 1;
                cfg.frames = std::stoi(argv[++i]);
                cfg.out = argv[++i];
            } else if (arg == "--shot-demo") {
                need(3);
                cfg.mode = Config::DemoShot;
                cfg.level = std::stoi(argv[++i]) - 1;
                cfg.frames = std::stoi(argv[++i]);
                cfg.out = argv[++i];
            } else if (arg == "--bench") {
                need(1);
                cfg.mode = Config::Bench;
                cfg.frames = std::stoi(argv[++i]);
            } else if (arg == "--help") {
                std::printf("用法: 3dpushbox [--levels DIR] [--shot N OUT | --shot-menu OUT | --shot-entry N FRAMES OUT | --shot-demo N FRAMES OUT | --bench FRAMES]\n");
                return 0;
            }
        } catch (...) {
            std::fprintf(stderr, "参数无效: %s\n", arg.c_str());
            return 2;
        }
    }
    return run_app(cfg, false);
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    Config cfg;
    cfg.levels_dir = find_levels_dir();
    return run_app(cfg, true);
}
