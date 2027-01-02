#ifndef CORE_SHIM_RAYLIB_H
#define CORE_SHIM_RAYLIB_H

#include <chrono>
#include <cmath>
#include <cstdint>
#include <random>

struct Color {
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;
};

struct Vector2 {
    float x;
    float y;
};

struct Rectangle {
    float x;
    float y;
    float width;
    float height;
};

struct Camera2D {
    Vector2 offset;
    Vector2 target;
    float rotation;
    float zoom;
};

static constexpr Color WHITE = { 255, 255, 255, 255 };
static constexpr Color GOLD  = { 255, 203,   0, 255 };
static constexpr Color BLANK = {   0,   0,   0,   0 };

inline bool IsWindowReady() { return false; }
inline int GetScreenWidth() { return 1280; }
inline int GetScreenHeight() { return 800; }

inline std::mt19937& CoreShimRng() {
    static std::mt19937 s_rng(1042u);
    return s_rng;
}

inline void SetRandomSeed(unsigned int seed) {
    CoreShimRng().seed(seed);
}

inline int GetRandomValue(int minVal, int maxVal) {
    if (minVal > maxVal) {
        int tmp = minVal;
        minVal = maxVal;
        maxVal = tmp;
    }
    if (minVal == maxVal) return minVal;
    std::uniform_int_distribution<int> dist(minVal, maxVal);
    return dist(CoreShimRng());
}

inline double GetTime() {
    static const auto s_start = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(now - s_start).count();
}

inline bool CheckCollisionPointRec(Vector2 point, Rectangle rec) {
    return (point.x >= rec.x) && (point.x < (rec.x + rec.width)) &&
           (point.y >= rec.y) && (point.y < (rec.y + rec.height));
}

inline Vector2 GetWorldToScreen2D(Vector2 position, Camera2D camera) {
    float dx = position.x - camera.target.x;
    float dy = position.y - camera.target.y;
    float rad = camera.rotation * 0.01745329251994329577f;
    float c = std::cos(rad);
    float s = std::sin(rad);
    float rx = (dx * c - dy * s) * camera.zoom + camera.offset.x;
    float ry = (dx * s + dy * c) * camera.zoom + camera.offset.y;
    return Vector2{ rx, ry };
}

#endif // CORE_SHIM_RAYLIB_H
