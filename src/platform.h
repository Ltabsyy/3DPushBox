// EGE 平台层：窗口、输入、计时、文字、PNG。其他模块不直接接触 EGE。
#pragma once

#include <cstdint>
#include <string>

namespace platform {

enum Key {
    KeyLeft = 0,
    KeyRight,
    KeyUp,
    KeyDown,
    KeySpace,
    KeyEsc,
    KeyR,
    KeyEnter,
    KeyN,
    KeyM,
    KeyCount
};

struct Input {
    float mx = 0, my = 0;
    bool mouse_down = false;
    bool mouse_click = false;  // 本帧按下
    bool key[KeyCount] = {};
    bool quit = false;
    int wheel = 0;
};

bool init(int width, int height, const char* caption, bool hidden = false);
void shutdown();
uint32_t* pixels();
int width();
int height();

void poll(Input& in);
void present();
double now();
bool running();

void draw_text(float x, float y, float size, int weight, uint32_t color, const std::wstring& text);
float text_width(float size, int weight, const std::wstring& text);
float line_height(float size);
bool save_png(const char* path);

std::string exe_dir();
std::wstring to_wide(const std::string& utf8);

}  // namespace platform
