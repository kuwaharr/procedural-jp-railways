// 人口密度グリッドを生成して PNG に書き出す。
//
// 使い方: popgen CONFIG
//   CONFIG  設定ファイル（例: configs/default.cfg）。人口に関わるキーだけを使い、鉄道網のキーは無視する。
//   out/CONFIG のファイル名（拡張子を除く）/population.png に書き出す（netgen と同じ場所）。

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>

#include "io/ImageWriter.h"
#include "io/Settings.h"
#include "population/AnalyticGenerator.h"

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s CONFIG\n", argv[0]);
        return 1;
    }
    const std::string configPath = argv[1];
    Settings settings;
    std::string error;
    if (!loadSettings(configPath, settings, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    const std::filesystem::path outDir = outputFolderFor(configPath);
    const std::string out = (outDir / "population.png").string();

    AnalyticResult result = generateAnalytic(settings.population, settings.seed);
    const PopulationGrid& g = result.grid;

    float maxDensity = *std::max_element(g.density.begin(), g.density.end());
    std::printf("config: %s, seed=%u\n", configPath.c_str(), settings.seed);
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
