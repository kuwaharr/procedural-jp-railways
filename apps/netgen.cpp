// 人口密度グリッドを生成し、そこから鉄道網を生成する。各段階の確認用の画像を書き出す。
// 現在は段階 0〜4（区画、需要、流れ、線路、路線）まで。
//
// 使い方: netgen CONFIG
//   CONFIG  設定ファイル（例: configs/default.cfg）。書けるキーは configs/default.cfg を参照。
//   画像は out/CONFIG のファイル名（拡張子を除く）/ の下に書き出す。

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <format>
#include <print>
#include <ranges>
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
    const DemandParams& demandParams = settings.demand;
    const FlowParams& flowParams = settings.flow;
    const TrackParams& trackParams = settings.track;

    // 出力先は out/設定ファイル名/。
    const std::filesystem::path outDir = outputFolderFor(configPath);
    std::error_code ec;
    std::filesystem::create_directories(outDir, ec);
    if (ec) {
        std::println(stderr, "failed to create {}: {}", outDir.string(), ec.message());
        return 1;
    }
    auto outPath = [&](const std::string& file) { return (outDir / file).string(); };
    bool imagesOk = true;
    auto check = [&](bool ok, const std::string& path) {
        if (!ok) {
            std::println(stderr, "failed to write {}", path);
            imagesOk = false;
        }
    };

    // 人口。
    AnalyticResult population = generateAnalytic(settings.population, settings.seed);
    const PopulationGrid& grid = population.grid;
    std::println("config: {}", configPath);
    std::println("population: seed={}, {} subcenters, total {:.0f}", settings.seed,
                 settings.population.subcenterCount, grid.totalPopulation());
    std::println("network: D={:.2f} km, gamma={:.2f}, kappa={:.2f}, theta={:.3f}", demandParams.distanceScaleKm,
                 flowParams.gamma, flowParams.kappa, trackParams.theta);
    check(writeDensityPng(grid, outPath("population.png")), outPath("population.png"));

    auto start = std::chrono::steady_clock::now();

    // 段階 0: 区画。
    ZoneGrid zones = aggregateZones(grid, kZoneSizeKm);
    ZoneGraph graph = buildZoneGraph(zones);
    std::println("stage 0: {} x {} zones ({:.1f} km), {} edges", zones.width, zones.height, zones.zoneSizeKm,
                 graph.edges.size());
    check(writeZonesPng(grid, zones, outPath("stage0_zones.png")), outPath("stage0_zones.png"));

    // 段階 1: 需要。
    DemandModel demand(zones, demandParams);
    check(writeDemandPng(grid, zones, demand.totalPerZone(), outPath("stage1_demand.png")),
          outPath("stage1_demand.png"));
    std::println("stage 1: demand model ready");

    // 段階 2: 流れ。
    std::println("stage 2: assigning flows");
    FlowResult flows = assignFlows(zones, graph, demand, flowParams);
    for (auto [k, flow] : std::views::enumerate(flows.history)) {
        std::string file = std::format("stage2_flow_iter{:02}.png", k + 1);
        check(writeFlowPng(grid, zones, graph, flow, outPath(file)), outPath(file));
    }
    std::println("stage 2: {} iterations ({:.1f} s so far)", flows.history.size(), secondsSince(start));

    // 段階 3: 線路。
    TrackResult track = selectTrack(zones, graph, flows.flow, trackParams);
    check(writeTrackPng(grid, zones, graph, flows.flow, track, outPath("stage3_track.png")),
          outPath("stage3_track.png"));
    std::println("stage 3: {} track edges, {:.1f} km, {} junctions, {} ends, {} independent cycles, "
                 "{} diagonal crossings",
                 track.trackEdgeCount, track.trackLengthKm, track.junctionCount, track.endCount, track.cycleRank,
                 track.diagonalCrossings);

    // 段階 4: 路線。
    LineResult lines = extractLines(zones, graph, flows.flow, track, LineParams{});
    check(writeLinesPng(grid, lines, outPath("stage4_lines.png")), outPath("stage4_lines.png"));
    auto closedCount = std::ranges::count(lines.lines, true, &Line::closed);
    if (lines.ringLine >= 0) {
        std::println("stage 4: ring line found, {:.1f} km", lines.lines[lines.ringLine].lengthKm);
    } else {
        std::println("stage 4: no ring line found");
    }
    std::println("stage 4: {} lines ({} closed), {} short lines removed, {} junctions, {} crossing nodes added, "
                 "{} edges not in exactly one line, {} connected parts",
                 lines.lines.size(), closedCount, lines.removedLines.size(), lines.junctionCount, lines.crossingNodes,
                 lines.unassignedEdges, lines.componentCount);
    for (auto [k, line] : std::views::enumerate(lines.lines)) {
        std::println("  line {:2}: {:5.1f} km{}", k, line.lengthKm, line.closed ? " (closed)" : "");
    }

    std::println("done in {:.1f} s, images in {}/", secondsSince(start), outDir.string());
    return imagesOk ? 0 : 1;
}
