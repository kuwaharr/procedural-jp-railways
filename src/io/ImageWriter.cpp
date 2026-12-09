#include "io/ImageWriter.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "stb_image_write.h"  // 外部ライブラリ（external/stb）

namespace {

struct Rgb {
    double r, g, b;
};

// 暗い紫 → 赤 → 黄 → 白 に変わる色の段階。t は [0, 1]。
Rgb colormap(double t) {
    static const Rgb stops[] = {
        {0.02, 0.02, 0.08},
        {0.30, 0.05, 0.45},
        {0.80, 0.20, 0.25},
        {0.98, 0.60, 0.10},
        {1.00, 1.00, 0.85},
    };
    constexpr int n = sizeof(stops) / sizeof(stops[0]);
    t = std::clamp(t, 0.0, 1.0) * (n - 1);
    int k = std::min(static_cast<int>(t), n - 2);
    double f = t - k;
    return {stops[k].r + (stops[k + 1].r - stops[k].r) * f,
            stops[k].g + (stops[k + 1].g - stops[k].g) * f,
            stops[k].b + (stops[k + 1].b - stops[k].b) * f};
}

}  // namespace

bool writeDensityPng(const PopulationGrid& grid, const std::string& path) {
    // 色に割り当てる範囲: 100 人/km² 以下は最も暗い色、最大密度は最も明るい色。
    constexpr double kMinDensity = 100.0;
    double maxDensity = 0.0;
    for (float d : grid.density) maxDensity = std::max(maxDensity, static_cast<double>(d));
    double logMin = std::log10(kMinDensity);
    double logMax = std::log10(std::max(maxDensity, kMinDensity * 10.0));

    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(grid.width) * grid.height * 3);
    for (int j = 0; j < grid.height; ++j) {
        int row = grid.height - 1 - j;  // 上下反転
        for (int i = 0; i < grid.width; ++i) {
            double d = std::max(static_cast<double>(grid.at(i, j)), kMinDensity);
            double t = (std::log10(d) - logMin) / (logMax - logMin);
            Rgb c = colormap(t);
            std::size_t idx = (static_cast<std::size_t>(row) * grid.width + i) * 3;
            pixels[idx + 0] = static_cast<std::uint8_t>(std::lround(c.r * 255.0));
            pixels[idx + 1] = static_cast<std::uint8_t>(std::lround(c.g * 255.0));
            pixels[idx + 2] = static_cast<std::uint8_t>(std::lround(c.b * 255.0));
        }
    }
    return stbi_write_png(path.c_str(), grid.width, grid.height, 3, pixels.data(), grid.width * 3) != 0;
}
