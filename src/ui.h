// 轻量立即模式 UI：圆角卡片、按钮、文字。全部画进软件帧缓冲。
#pragma once

#include "core.h"
#include "raster.h"

#include <string>

namespace ui {

struct Theme {
    uint32_t card = 0xFF161E2D;
    uint32_t card_hover = 0xFF1D283D;
    uint32_t border = 0xFF2C3A55;
    uint32_t text = 0xFFE9EEF7;
    uint32_t muted = 0xFF93A1B8;
    uint32_t accent = 0xFFFF9E3D;
    uint32_t accent_hover = 0xFFFFB35E;
    uint32_t accent_text = 0xFF241505;
    uint32_t button = 0xFF243149;
    uint32_t button_hover = 0xFF2E3D5A;
    uint32_t success = 0xFF69DFA4;
};

struct Context {
    render::Rasterizer* r = nullptr;
    float mx = 0, my = 0;
    bool mouse_down = false;
    bool click = false;
    Theme theme;
};

struct Hit {
    bool hovered = false;
    bool clicked = false;
    bool down = false;
};

Hit hit_test(const Context& c, const core::Rect& r);

void card(Context& c, const core::Rect& r, float radius = 14.0f, bool hovered = false);
void button(Context& c, const core::Rect& r, const std::wstring& label, bool primary,
            Hit* hit = nullptr, float font_size = 15.0f);
void label(Context& c, const std::wstring& text, float x, float y, float size, uint32_t color,
           int weight = 400);
void label_center(Context& c, const std::wstring& text, const core::Rect& r, float size,
                  uint32_t color, int weight = 400);
void dim(Context& c, float alpha = 0.62f);

}  // namespace ui
