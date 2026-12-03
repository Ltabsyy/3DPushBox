#include "platform.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cwchar>

#include <graphics.h>
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

namespace platform {
namespace {

int g_w = 0, g_h = 0;
int g_font_size = -1;
int g_font_weight = -1;
bool g_hidden = false;
bool g_prev_mouse_down = false;

void ensure_font(int size, int weight) {
    if (size == g_font_size && weight == g_font_weight) return;
    g_font_size = size;
    g_font_weight = weight;
    LOGFONTW lf{};
    lf.lfHeight = size;
    lf.lfWeight = weight;
    lf.lfCharSet = DEFAULT_CHARSET;
    std::wcscpy(lf.lfFaceName, L"Microsoft YaHei UI");
    setfont(&lf);
}

}  // namespace

bool init(int width, int height, const char* caption, bool hidden) {
    g_hidden = hidden;
    // 必须在创建窗口前声明 DPI 感知，否则 125%/150% 缩放下窗口会被系统拉伸，既糊又点不准。
    SetProcessDPIAware();
    const int mode = INIT_ANIMATION | (hidden ? INIT_HIDE : 0);
    setinitmode(mode, 80, 60);
    // 显式传 mode：Release 版的 initgraph(w,h) 会默认追加 INIT_WITHLOGO（EGE logo）。
    initgraph(width, height, mode);
    setcaption(caption);
    setrendermode(RENDER_MANUAL);
    g_w = getwidth();
    g_h = getheight();
    return getbuffer(static_cast<PIMAGE>(nullptr)) != nullptr;
}

void shutdown() { closegraph(); }

uint32_t* pixels() { return getbuffer(static_cast<PIMAGE>(nullptr)); }
int width() { return g_w; }
int height() { return g_h; }
bool running() { return is_run() != 0; }

double now() {
    using clock = std::chrono::steady_clock;
    static const auto t0 = clock::now();
    return std::chrono::duration<double>(clock::now() - t0).count();
}

void poll(Input& in) {
    in.mouse_click = false;
    in.wheel = 0;
    for (bool& b : in.key) b = false;

    while (kbmsg()) {
        key_msg k = getkey();
        if (k.msg != key_msg_down) continue;
        switch (k.key) {
            case key_left: in.key[KeyLeft] = true; break;
            case key_right: in.key[KeyRight] = true; break;
            case key_up: in.key[KeyUp] = true; break;
            case key_down: in.key[KeyDown] = true; break;
            case key_space: in.key[KeySpace] = true; break;
            case key_esc: in.key[KeyEsc] = true; break;
            case 0x0D: in.key[KeyEnter] = true; break;
            case 'R': case 'r': in.key[KeyR] = true; break;
            case 'N': case 'n': in.key[KeyN] = true; break;
            case 'M': case 'm': in.key[KeyM] = true; break;
            default: break;
        }
    }

    // 自己取光标位置并转成客户区坐标。EGE 的 mouse_msg.x/y 是屏幕坐标，
    // 直接拿来做 UI 命中会因为窗口位置/缩放而点不中。
    POINT pt{};
    GetCursorPos(&pt);
    ScreenToClient(getHWnd(), &pt);
    in.mx = float(pt.x);
    in.my = float(pt.y);

    const bool down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    in.mouse_click = down && !g_prev_mouse_down;
    in.mouse_down = down;
    g_prev_mouse_down = down;

    while (mousemsg()) {
        mouse_msg m = getmouse();
        if (m.is_wheel()) in.wheel += m.wheel;
    }
}

void present() {
    if (!g_hidden) delay_fps(60);
}

void draw_text(float x, float y, float size, int weight, uint32_t color,
               const std::wstring& text) {
    if (text.empty()) return;
    ensure_font(int(size + 0.5f), weight);
    setbkmode(TRANSPARENT);
    setcolor(EGERGB(int((color >> 16) & 255), int((color >> 8) & 255), int(color & 255)));
    outtextxy(int(x + 0.5f), int(y + 0.5f), text.c_str());
}

float text_width(float size, int weight, const std::wstring& text) {
    if (text.empty()) return 0.0f;
    ensure_font(int(size + 0.5f), weight);
    return float(textwidth(text.c_str()));
}

float line_height(float size) { return std::floor(size * 1.32f); }

bool save_png(const char* path) { return savepng(nullptr, path) == 0; }

std::string exe_dir() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(nullptr, buf, DWORD(std::size(buf)));
    if (n == 0) return {};
    std::wstring path(buf, n);
    size_t slash = path.find_last_of(L"\\/");
    if (slash != std::wstring::npos) path.resize(slash + 1);
    int need = WideCharToMultiByte(CP_UTF8, 0, path.c_str(), int(path.size()), nullptr, 0,
                                   nullptr, nullptr);
    std::string out(size_t(need), '\0');
    WideCharToMultiByte(CP_UTF8, 0, path.c_str(), int(path.size()), out.data(), need, nullptr,
                        nullptr);
    return out;
}

std::wstring to_wide(const std::string& utf8) {
    if (utf8.empty()) return {};
    int need = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), int(utf8.size()), nullptr, 0);
    std::wstring out(size_t(need), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), int(utf8.size()), out.data(), need);
    return out;
}

}  // namespace platform
