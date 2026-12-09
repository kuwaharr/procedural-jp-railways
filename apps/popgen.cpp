// 人口密度グリッドを生成して PNG に書き出す。
//
// 使い方: popgen [--seed N] [--vary] [--out NAME]
//   --seed N   乱数のシード（既定 1）。都心・副都心の位置とノイズの模様が変わる。
//   --vary     形に関わるパラメータも、妥当な範囲からシードに基づいて選ぶ。
//   --out NAME 出力ファイル名（既定 population.png）。out/ の下に書き出す。out/ がなければ作る。

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

#include "io/ImageWriter.h"
#include "population/AnalyticGenerator.h"

int main(int argc, char** argv) {
    std::uint32_t seed = 1;
    bool vary = false;
    std::string outName = "population.png";

    for (int a = 1; a < argc; ++a) {
        std::string arg = argv[a];
        if (arg == "--seed" && a + 1 < argc) {
            seed = static_cast<std::uint32_t>(std::strtoul(argv[++a], nullptr, 10));
        } else if (arg == "--vary") {
            vary = true;
        } else if (arg == "--out" && a + 1 < argc) {
            outName = argv[++a];
        } else {
            std::fprintf(stderr, "usage: %s [--seed N] [--vary] [--out NAME]\n", argv[0]);
            return 1;
        }
    }

    // ファイル名だけを受け取り、out/ の下に書き出す。フォルダを含む名前は受け付けない。
    const std::filesystem::path outDir = "out";
    std::filesystem::path name(outName);
    if (name.has_parent_path() || name.filename() != name) {
        std::fprintf(stderr, "--out takes a file name only (written under %s/): %s\n", outDir.string().c_str(),
                     outName.c_str());
        return 1;
    }
    std::string out = (outDir / name).string();

    AnalyticParams params;
    if (vary) params = varyParams(params, seed);

    AnalyticResult result = generateAnalytic(params, seed);
    const PopulationGrid& g = result.grid;

    float maxDensity = *std::max_element(g.density.begin(), g.density.end());
    std::printf("seed=%u vary=%s\n", seed, vary ? "on" : "off");
    std::printf("grid: %d x %d cells, %.3f km/cell, %.1f km square\n", g.width, g.height, g.cellSizeKm,
                g.width * g.cellSizeKm);
    std::printf("total population: %.0f\n", g.totalPopulation());
    std::printf("max density: %.0f /km^2\n", maxDensity);
    std::printf("centers (x km, y km, weight, decay km):\n");
    for (const Center& c : result.centers) {
        std::printf("  %6.2f %6.2f  %.2f  %.2f\n", c.x, c.y, c.weight, c.decayKm);
    }

    // out/ は git で無視しているので、クローン直後には存在しない。なければ作る。
    std::error_code ec;
    std::filesystem::create_directories(outDir, ec);
    if (ec) {
        std::fprintf(stderr, "failed to create %s: %s\n", outDir.string().c_str(), ec.message().c_str());
        return 1;
    }

    if (!writeDensityPng(g, out)) {
        std::fprintf(stderr, "failed to write %s\n", out.c_str());
        return 1;
    }
    std::printf("wrote %s\n", out.c_str());
    return 0;
}
