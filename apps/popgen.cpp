// 人口密度グリッドを生成して PNG に書き出す。
//
// 使い方: popgen CONFIG
//   CONFIG  設定ファイル（例: configs/default.cfg）。人口に関わるキーだけを使い、鉄道網のキーは無視する。
//   out/CONFIG のファイル名（拡張子を除く）/population.png に書き出す（netgen と同じ場所）。

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <print>
#include <string>
#include <system_error>

#include "io/ImageWriter.h"
#include "io/Settings.h"
#include "population/AnalyticGenerator.h"

int main(int argc, char** argv) {
    if (argc != 2) {
        std::println(stderr, "usage: {} CONFIG", argv[0]);
        return 1;
    }
    const std::string configPath = argv[1];
    Settings settings;
    std::string error;
    if (!loadSettings(configPath, settings, error)) {
        std::println(stderr, "{}", error);
        return 1;
    }
    const std::filesystem::path outDir = outputFolderFor(configPath);
    const std::string out = (outDir / "population.png").string();

    AnalyticResult result = generateAnalytic(settings.population, settings.seed);
    const PopulationGrid& g = result.grid;

    float maxDensity = std::ranges::max(g.density);
    std::println("config: {}, seed={}", configPath, settings.seed);
    std::println("grid: {} x {} cells, {:.3f} km/cell, {:.1f} km square", g.width, g.height, g.cellSizeKm,
                 g.width * g.cellSizeKm);
    std::println("total population: {:.0f}", g.totalPopulation());
    std::println("max density: {:.0f} /km^2", maxDensity);
    std::println("centers (x km, y km, weight, decay km):");
    for (const Center& c : result.centers) {
        std::println("  {:6.2f} {:6.2f}  {:.2f}  {:.2f}", c.x, c.y, c.weight, c.decayKm);
    }

    // out/ は git で無視しているので、クローン直後には存在しない。なければ作る。
    std::error_code ec;
    std::filesystem::create_directories(outDir, ec);
    if (ec) {
        std::println(stderr, "failed to create {}: {}", outDir.string(), ec.message());
        return 1;
    }

    if (!writeDensityPng(g, out)) {
        std::println(stderr, "failed to write {}", out);
        return 1;
    }
    std::println("wrote {}", out);
    return 0;
}
