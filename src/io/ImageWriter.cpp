#include "io/ImageWriter.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "io/Colormap.h"
#include "stb_image_write.h"  // 外部ライブラリ（external/stb）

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
