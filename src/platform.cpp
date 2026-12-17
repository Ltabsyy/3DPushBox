#include "platform.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <unordered_map>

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
bool g_hidden = false;
std::unordered_map<uint64_t, HFONT> g_fonts;

HFONT font_for(int size, int weight) {
    if (size < 1) size = 1;
    const uint64_t key = (uint64_t(uint32_t(size)) << 16) | uint32_t(weight & 0xFFFF);
    auto it = g_fonts.find(key);
    if (it != g_fonts.end()) return it->second;
    LOGFONTW lf{};
    lf.lfHeight = -size;
    lf.lfWeight = weight;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = ANTIALIASED_QUALITY;
    std::wcscpy(lf.lfFaceName, L"Microsoft YaHei UI");
    HFONT f = CreateFontIndirectW(&lf);
    g_fonts.emplace(key, f);
    return f;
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
            case 'W': case 'w': in.key[KeyUp] = true; break;
            case 'A': case 'a': in.key[KeyLeft] = true; break;
            case 'S': case 's': in.key[KeyDown] = true; break;
            case 'D': case 'd': in.key[KeyRight] = true; break;
            case 'R': case 'r': in.key[KeyR] = true; break;
            case 'T': case 't': in.key[KeyT] = true; break;
            default: break;
        }
    }

    // EGE 的 kbmsg 只在 Windows 自动重复时再次产生 key_down，按住方向键会先停顿
    // 一个系统重复延迟。这里直接读取物理按键状态，只在前台窗口时生效。
    HWND fg = GetForegroundWindow();
    HWND root = GetAncestor(getHWnd(), GA_ROOT);
    const bool active = fg && root && (fg == root || GetAncestor(fg, GA_ROOT) == root);
    if (active) {
        auto held = [&](int vk, Key k) {
            if (GetAsyncKeyState(vk) & 0x8000) in.key[k] = true;
        };
        held(VK_LEFT, KeyLeft);
        held(VK_RIGHT, KeyRight);
        held(VK_UP, KeyUp);
        held(VK_DOWN, KeyDown);
        held(VK_ESCAPE, KeyEsc);
        held(VK_RETURN, KeyEnter);
        held('R', KeyR);
        held('T', KeyT);
        held('A', KeyLeft);
        held('D', KeyRight);
        held('W', KeyUp);
        held('S', KeyDown);
    }

    // 自己取光标位置并转成客户区坐标。EGE 的 mouse_msg.x/y 是屏幕坐标，
    // 直接拿来做 UI 命中会因为窗口位置/缩放而点不中。
    POINT pt{};
    GetCursorPos(&pt);
    ScreenToClient(getHWnd(), &pt);
    in.mx = float(pt.x);
    in.my = float(pt.y);

    // 只接受 EGE 窗口自己的鼠标消息，避免点击穿透到被其他窗口遮挡的游戏客户区。
    while (mousemsg()) {
        mouse_msg m = getmouse();
        if (m.is_left()) {
            if (m.is_down()) {
                in.mouse_click = true;
                in.mouse_down = true;
            } else if (m.is_up()) {
                in.mouse_down = false;
            }
        }
        if (m.is_wheel()) in.wheel += m.wheel;
    }
}

void present() {
    if (!g_hidden) delay_fps(60);
}

void draw_text(float x, float y, float size, int weight, uint32_t color,
               const std::wstring& text) {
    if (text.empty()) return;
    HDC dc = getHDC();
    if (!dc) return;
    HFONT font = font_for(int(size + 0.5f), weight);
    HFONT old = static_cast<HFONT>(SelectObject(dc, font));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(int((color >> 16) & 255), int((color >> 8) & 255), int(color & 255)));
    TextOutW(dc, int(x + 0.5f), int(y + 0.5f), text.c_str(), int(text.size()));
    SelectObject(dc, old);
}

float text_width(float size, int weight, const std::wstring& text) {
    if (text.empty()) return 0.0f;
    HDC dc = getHDC();
    if (!dc) return 0.0f;
    HFONT font = font_for(int(size + 0.5f), weight);
    HFONT old = static_cast<HFONT>(SelectObject(dc, font));
    SIZE sz{};
    GetTextExtentPoint32W(dc, text.c_str(), int(text.size()), &sz);
    SelectObject(dc, old);
    return float(sz.cx);
}

float line_height(float size) { return std::floor(size * 1.32f); }

bool save_png(const char* path) {
    std::wstring w = to_wide(path);
    return savepng(nullptr, w.c_str()) == 0;
}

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
