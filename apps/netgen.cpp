// 人口密度グリッドを生成し、そこから鉄道網を生成する。各段階の確認用の画像を書き出す。
// 現在は段階 0〜4（区画、需要、流れ、線路、路線）まで。
//
// 使い方: netgen CONFIG
//   CONFIG  設定ファイル（例: configs/default.cfg）。書けるキーは configs/default.cfg を参照。
//   画像は out/CONFIG のファイル名（拡張子を除く）/ の下に書き出す。

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

#include "io/ImageWriter.h"
#include "io/NetworkImages.h"
#include "io/Settings.h"
#include "network/Demand.h"
#include "network/FlowAssignment.h"
#include "network/LineExtraction.h"
#include "network/TrackSelection.h"
#include "network/ZoneGrid.h"
#include "population/AnalyticGenerator.h"

namespace {

constexpr double kZoneSizeKm = 1.0;  // 区画の大きさ（固定の定数）

double secondsSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

}  // namespace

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
    const DemandParams& demandParams = settings.demand;
    const FlowParams& flowParams = settings.flow;
    const TrackParams& trackParams = settings.track;

    // 出力先は out/設定ファイル名/。
    const std::filesystem::path outDir = outputFolderFor(configPath);
    std::error_code ec;
    std::filesystem::create_directories(outDir, ec);
    if (ec) {
        std::fprintf(stderr, "failed to create %s: %s\n", outDir.string().c_str(), ec.message().c_str());
        return 1;
    }
    auto outPath = [&](const std::string& file) { return (outDir / file).string(); };
    bool imagesOk = true;
    auto check = [&](bool ok, const std::string& path) {
        if (!ok) {
            std::fprintf(stderr, "failed to write %s\n", path.c_str());
            imagesOk = false;
        }
    };

    // 人口。
    AnalyticResult population = generateAnalytic(settings.population, settings.seed);
    const PopulationGrid& grid = population.grid;
    std::printf("config: %s\n", configPath.c_str());
    std::printf("population: seed=%u, %d subcenters, total %.0f\n", settings.seed,
                settings.population.subcenterCount, grid.totalPopulation());
    std::printf("network: D=%.2f km, gamma=%.2f, kappa=%.2f, theta=%.3f\n", demandParams.distanceScaleKm,
                flowParams.gamma, flowParams.kappa, trackParams.theta);
    check(writeDensityPng(grid, outPath("population.png")), outPath("population.png"));

    auto start = std::chrono::steady_clock::now();

    // 段階 0: 区画。
    ZoneGrid zones = aggregateZones(grid, kZoneSizeKm);
    ZoneGraph graph = buildZoneGraph(zones);
    std::printf("stage 0: %d x %d zones (%.1f km), %zu edges\n", zones.width, zones.height, zones.zoneSizeKm,
                graph.edges.size());
    check(writeZonesPng(grid, zones, outPath("stage0_zones.png")), outPath("stage0_zones.png"));

    // 段階 1: 需要。
    DemandModel demand(zones, demandParams);
    check(writeDemandPng(grid, zones, demand.totalPerZone(), outPath("stage1_demand.png")),
          outPath("stage1_demand.png"));
    std::printf("stage 1: demand model ready\n");

    // 段階 2: 流れ。
    std::printf("stage 2: assigning flows\n");
    FlowResult flows = assignFlows(zones, graph, demand, flowParams);
    for (std::size_t k = 0; k < flows.history.size(); ++k) {
        char file[64];
        std::snprintf(file, sizeof(file), "stage2_flow_iter%02zu.png", k + 1);
        check(writeFlowPng(grid, zones, graph, flows.history[k], outPath(file)), outPath(file));
    }
    std::printf("stage 2: %zu iterations (%.1f s so far)\n", flows.history.size(), secondsSince(start));

    // 段階 3: 線路。
    TrackResult track = selectTrack(zones, graph, flows.flow, trackParams);
    check(writeTrackPng(grid, zones, graph, flows.flow, track, outPath("stage3_track.png")),
          outPath("stage3_track.png"));
    std::printf("stage 3: %d track edges, %.1f km, %d junctions, %d ends, %d independent cycles, "
                "%d diagonal crossings\n",
                track.trackEdgeCount, track.trackLengthKm, track.junctionCount, track.endCount, track.cycleRank,
                track.diagonalCrossings);

    // 段階 4: 路線。
    LineResult lines = extractLines(zones, graph, flows.flow, track, LineParams{});
    check(writeLinesPng(grid, lines, outPath("stage4_lines.png")), outPath("stage4_lines.png"));
    int closedCount = 0;
    for (const Line& line : lines.lines) closedCount += line.closed ? 1 : 0;
    if (lines.ringLine >= 0) {
        std::printf("stage 4: ring line found, %.1f km\n", lines.lines[lines.ringLine].lengthKm);
    } else {
        std::printf("stage 4: no ring line found\n");
    }
    std::printf("stage 4: %zu lines (%d closed), %zu short lines removed, %d junctions, %d crossing nodes added, "
                "%d edges not in exactly one line, %d connected parts\n",
                lines.lines.size(), closedCount, lines.removedLines.size(), lines.junctionCount, lines.crossingNodes,
                lines.unassignedEdges, lines.componentCount);
    for (std::size_t k = 0; k < lines.lines.size(); ++k) {
        const Line& line = lines.lines[k];
        std::printf("  line %2zu: %5.1f km%s\n", k, line.lengthKm, line.closed ? " (closed)" : "");
    }

    std::printf("done in %.1f s, images in %s/\n", secondsSince(start), outDir.string().c_str());
    return imagesOk ? 0 : 1;
}
