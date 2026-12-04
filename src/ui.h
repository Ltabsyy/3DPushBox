// 轻量立即模式 UI：圆角卡片、按钮、文字。全部画进软件帧缓冲。
#pragma once

#include "core.h"
#include "raster.h"

#include <string>

namespace ui {

struct Theme {
    uint32_t card = 0xFF160A0C;
    uint32_t card_hover = 0xFF251114;
    uint32_t border = 0xFF5A2024;
    uint32_t text = 0xFFF5EDE8;
    uint32_t muted = 0xFFB59A95;
    uint32_t accent = 0xFFFF6A2A;
    uint32_t accent_hover = 0xFFFF8A4A;
    uint32_t accent_text = 0xFF1B0601;
    uint32_t button = 0xFF2A1012;
    uint32_t button_hover = 0xFF3A181B;
    uint32_t success = 0xFF9BE3B5;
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
            Hit* hit = nullptr, float font_size = 22.0f);
void label(Context& c, const std::wstring& text, float x, float y, float size, uint32_t color,
           int weight = 400);
void label_center(Context& c, const std::wstring& text, const core::Rect& r, float size,
                  uint32_t color, int weight = 400);
void dim(Context& c, float alpha = 0.62f);

}  // namespace ui
