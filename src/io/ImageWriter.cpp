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

    // 1 km を 10 ピクセルで描く（100 m のセルなら 1 セル 1 ピクセル）。セルの大きさによらず同じ縮尺にする。
    constexpr double kPixelsPerKm = 10.0;
    const int width = static_cast<int>(std::lround(grid.width * grid.cellSizeKm * kPixelsPerKm));
    const int height = static_cast<int>(std::lround(grid.height * grid.cellSizeKm * kPixelsPerKm));

    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * height * 3);
    for (int y = 0; y < height; ++y) {
        // ピクセルの中心が入るセル。画像の上が y の大きい側なので上下反転する。
        int j = std::clamp(static_cast<int>((height - y - 0.5) / kPixelsPerKm / grid.cellSizeKm), 0, grid.height - 1);
        for (int x = 0; x < width; ++x) {
            int i = std::clamp(static_cast<int>((x + 0.5) / kPixelsPerKm / grid.cellSizeKm), 0, grid.width - 1);
            double d = std::max(static_cast<double>(grid.at(i, j)), kMinDensity);
            double t = (std::log10(d) - logMin) / (logMax - logMin);
            Rgb c = colormap(t);
            std::size_t idx = (static_cast<std::size_t>(y) * width + x) * 3;
            pixels[idx + 0] = static_cast<std::uint8_t>(std::lround(c.r * 255.0));
            pixels[idx + 1] = static_cast<std::uint8_t>(std::lround(c.g * 255.0));
            pixels[idx + 2] = static_cast<std::uint8_t>(std::lround(c.b * 255.0));
        }
    }
    return stbi_write_png(path.c_str(), width, height, 3, pixels.data(), width * 3) != 0;
}
