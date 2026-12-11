#pragma once
#include <algorithm>
#include <iterator>

// 画像の色付けに使う共通の色の段階。
struct Rgb {
    double r, g, b;
};

// 暗い紫 → 赤 → 黄 → 白 に変わる色の段階。t は [0, 1]。
inline Rgb colormap(double t) {
    static const Rgb stops[] = {
        {0.02, 0.02, 0.08},
        {0.30, 0.05, 0.45},
        {0.80, 0.20, 0.25},
        {0.98, 0.60, 0.10},
        {1.00, 1.00, 0.85},
    };
    constexpr int n = std::ssize(stops);
    t = std::clamp(t, 0.0, 1.0) * (n - 1);
    int k = std::min(static_cast<int>(t), n - 2);
    double f = t - k;
    return {stops[k].r + (stops[k + 1].r - stops[k].r) * f,
            stops[k].g + (stops[k + 1].g - stops[k].g) * f,
            stops[k].b + (stops[k + 1].b - stops[k].b) * f};
}
