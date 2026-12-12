#pragma once
#include <algorithm>
#include <cmath>
#include <iterator>

// 画像と線路網ファイルの色付けに使う共通の色。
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

// 路線ごとの色。色相を黄金角ずつずらして、隣り合う番号の路線が似た色にならないようにする。
inline Rgb lineColor(int index) {
    double h = std::fmod(index * 0.618033988749895, 1.0) * 6.0;
    double s = 0.75, v = 1.0;
    int k = static_cast<int>(h);
    double f = h - k;
    double p = v * (1.0 - s), q = v * (1.0 - s * f), t = v * (1.0 - s * (1.0 - f));
    switch (k % 6) {
        case 0: return {v, t, p};
        case 1: return {q, v, p};
        case 2: return {p, v, t};
        case 3: return {p, q, v};
        case 4: return {t, p, v};
        default: return {v, p, q};
    }
}
