#include "ui.h"

#include "platform.h"

#include <algorithm>

namespace ui {
namespace {
constexpr int kNormal = 400;
constexpr int kSemi = 600;
}  // namespace

Hit hit_test(const Context& c, const core::Rect& r) {
    Hit h;
    h.hovered = r.contains(c.mx, c.my);
    h.down = h.hovered && c.mouse_down;
    h.clicked = h.hovered && c.click;
    return h;
}

void card(Context& c, const core::Rect& r, float radius, bool hovered) {
    auto* g = c.r;
    g->fill_round_rect(r.moved(0, 5), radius, core::rgba(0, 0, 0), 0.34f);
    g->fill_round_rect(r, radius, hovered ? c.theme.card_hover : c.theme.card,
                       hovered ? 0.94f : 0.88f);
    g->stroke_round_rect(r, radius, 1.0f, c.theme.border, hovered ? 1.0f : 0.72f);
    if (hovered) {
        g->fill_round_rect({r.x + 1.0f, r.y + 18.0f, 3.0f, r.h - 36.0f}, 1.5f,
                           c.theme.accent, 0.9f);
    }
}

void button(Context& c, const core::Rect& r, const std::wstring& label_text, bool primary,
            Hit* out, float font_size) {
    Hit h = hit_test(c, r);
    if (out) *out = h;
    uint32_t bg = primary ? c.theme.accent : c.theme.button;
    if (h.hovered) bg = primary ? c.theme.accent_hover : c.theme.button_hover;
    float y = r.y + (h.down ? 1.0f : 0.0f);
    core::Rect rr = r.moved(0, y - r.y);
    if (!primary) c.r->fill_round_rect(rr.moved(0, 2), 9.0f, core::rgba(0, 0, 0), 0.18f);
    c.r->fill_round_rect(rr, 9.0f, bg, 1.0f);
    if (primary)
        c.r->stroke_round_rect(rr, 9.0f, 1.0f, core::rgba(255, 255, 255), 0.18f);
    else
        c.r->stroke_round_rect(rr, 9.0f, 1.0f, c.theme.border, 0.9f);

    float tw = platform::text_width(font_size, kSemi, label_text);
    float lh = platform::line_height(font_size);
    float tx = rr.x + (rr.w - tw) * 0.5f;
    float ty = rr.y + (rr.h - lh) * 0.5f + 1.0f;
    platform::draw_text(tx, ty, font_size, kSemi, primary ? c.theme.accent_text : c.theme.text,
                        label_text);
}

void label(Context& c, const std::wstring& text, float x, float y, float size, uint32_t color,
           int weight) {
    (void)c;
    platform::draw_text(x, y, size, weight, color, text);
}

void label_center(Context& c, const std::wstring& text, const core::Rect& r, float size,
                  uint32_t color, int weight) {
    (void)c;
    float tw = platform::text_width(size, weight, text);
    float lh = platform::line_height(size);
    platform::draw_text(r.x + (r.w - tw) * 0.5f, r.y + (r.h - lh) * 0.5f + 1.0f, size, weight,
                        color, text);
}

void dim(Context& c, float a) {
    c.r->fill_rect({0, 0, float(c.r->fb()->w), float(c.r->fb()->h)}, core::rgba(5, 1, 2), a);
}

}  // namespace ui
