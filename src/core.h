// 基础数学、颜色、帧缓冲与相机。不依赖任何 GUI 库。
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace core {

constexpr float kPi = 3.14159265358979323846f;

inline uint32_t rgba(int r, int g, int b, int a = 255) {
    r = r < 0 ? 0 : (r > 255 ? 255 : r);
    g = g < 0 ? 0 : (g > 255 ? 255 : g);
    b = b < 0 ? 0 : (b > 255 ? 255 : b);
    a = a < 0 ? 0 : (a > 255 ? 255 : a);
    return (uint32_t(a) << 24) | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
}
inline int red(uint32_t c) { return int((c >> 16) & 255); }
inline int green(uint32_t c) { return int((c >> 8) & 255); }
inline int blue(uint32_t c) { return int(c & 255); }
inline int alpha(uint32_t c) { return int((c >> 24) & 255); }

inline uint32_t shade(uint32_t c, float s) {
    int r = int(red(c) * s + 0.5f);
    int g = int(green(c) * s + 0.5f);
    int b = int(blue(c) * s + 0.5f);
    return rgba(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b, alpha(c));
}

inline uint32_t mix(uint32_t a, uint32_t b, float t) {
    t = t < 0 ? 0 : (t > 1 ? 1 : t);
    return rgba(int(red(a) + (red(b) - red(a)) * t + 0.5f),
                int(green(a) + (green(b) - green(a)) * t + 0.5f),
                int(blue(a) + (blue(b) - blue(a)) * t + 0.5f),
                int(alpha(a) + (alpha(b) - alpha(a)) * t + 0.5f));
}

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float mn(float a, float b) { return a < b ? a : b; }
inline float mx(float a, float b) { return a > b ? a : b; }
inline float smoothstep(float t) {
    t = clampf(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

struct Vec3 {
    float x = 0, y = 0, z = 0;
};
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(Vec3 v) { return std::sqrt(dot(v, v)); }
inline Vec3 normalize(Vec3 v) {
    float l = length(v);
    return l > 1e-8f ? v * (1.0f / l) : Vec3{};
}

struct Vec2i {
    int x = 0, y = 0;
    bool operator==(const Vec2i& o) const { return x == o.x && y == o.y; }
    bool operator!=(const Vec2i& o) const { return !(*this == o); }
};

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    float right() const { return x + w; }
    float bottom() const { return y + h; }
    bool contains(float px, float py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
    Rect moved(float dx, float dy) const { return {x + dx, y + dy, w, h}; }
};

// 颜色缓冲由 EGE 提供；这里只保存指针与深度缓冲，避免每帧整屏拷贝。
struct Framebuffer {
    int w = 0, h = 0;
    uint32_t* px = nullptr;
    std::vector<float> zbuf;

    void bind(uint32_t* pixels, int width, int height) {
        if (w != width || h != height) zbuf.assign(size_t(width) * size_t(height), 0.0f);
        w = width;
        h = height;
        px = pixels;
    }
    void clear_depth() { std::fill(zbuf.begin(), zbuf.end(), 0.0f); }
};

struct Camera {
    Vec3 pos, right, up, fwd;
    float focal = 0.0f;

    void look(Vec3 target, Vec3 from_dir, float distance, int viewport_h, float fov_deg = 36.0f) {
        pos = target + normalize(from_dir) * distance;
        fwd = normalize(target - pos);
        right = normalize(cross(fwd, Vec3{0, 0, 1}));
        up = cross(right, fwd);
        focal = 0.5f * float(viewport_h) / std::tan(fov_deg * 0.5f * kPi / 180.0f);
    }
};

}  // namespace core
