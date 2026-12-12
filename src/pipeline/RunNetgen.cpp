// 設定ファイルから人口と鉄道網を生成し、確認用の画像と network.txt を書き出す（netgen と railways の本体）。

#include "pipeline/RunNetgen.h"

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
#include "io/NetworkFile.h"
#include "io/NetworkImages.h"
#include "io/Settings.h"
#include "network/Demand.h"
#include "network/FlowAssignment.h"
#include "network/LineExtraction.h"
#include "network/Smoothing.h"
#include "network/Stations.h"
#include "network/TrackSelection.h"
#include "network/ZoneGrid.h"
#include "population/AnalyticGenerator.h"

namespace {

constexpr double kZoneSizeKm = 1.0;  // 区画の大きさ（固定の定数）

double secondsSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

}  // namespace

std::filesystem::path networkFileFor(const std::string& configPath) {
    return std::filesystem::path(outputFolderFor(configPath)) / "network.txt";
}

int runNetgen(const std::string& configPath) {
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
    std::println("network: D={:.2f} km, gamma={:.2f}, kappa={:.2f}, theta={:.0f} trips/day, sigma={:.0f} people",
                 demandParams.distanceScaleKm, flowParams.gamma, flowParams.kappa, trackParams.theta,
                 settings.stations.sigma);
    check(writeDensityPng(grid, outPath("population.png")), outPath("population.png"));

    auto start = std::chrono::steady_clock::now();

    // 段階 0: 区画。
    ZoneGrid zones = aggregateZones(grid, kZoneSizeKm);
    ZoneGraph graph = buildZoneGraph(zones);
    std::println("stage 0: {} x {} zones ({:.1f} km), {} nodes (zone centers and corners), {} edges", zones.width,
                 zones.height, zones.zoneSizeKm, graph.nodeCount(), graph.edges.size());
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
        check(writeFlowPng(grid, graph, flow, outPath(file)), outPath(file));
    }
    std::println("stage 2: {} iterations, max flow {:.0f} trips/day ({:.1f} s so far)", flows.history.size(),
                 std::ranges::max(flows.flow), secondsSince(start));

    // 段階 3: 線路。
    TrackResult track = selectTrack(graph, flows.flow, trackParams);
    check(writeTrackPng(grid, graph, flows.flow, track, outPath("stage3_track.png")), outPath("stage3_track.png"));
    std::println("stage 3: {} track edges, {:.1f} km, {} junctions, {} ends, {} independent cycles",
                 track.trackEdgeCount, track.trackLengthKm, track.junctionCount, track.endCount, track.cycleRank);

    // 段階 4: 路線。
    LineResult lines = extractLines(zones, graph, flows.flow, track, LineParams{});
    check(writeLinesPng(grid, lines, outPath("stage4_lines.png")), outPath("stage4_lines.png"));
    auto closedCount = std::ranges::count(lines.lines, true, &Line::closed);
    if (lines.ringLine >= 0) {
        std::println("stage 4: ring line found, {:.1f} km", lines.lines[lines.ringLine].lengthKm);
    } else {
        std::println("stage 4: no ring line found");
    }
    std::println("stage 4: {} lines ({} closed), {} short lines removed, {} junctions, "
                 "{} edges not in exactly one line, {} connected parts",
                 lines.lines.size(), closedCount, lines.removedLines.size(), lines.junctionCount,
                 lines.unassignedEdges, lines.componentCount);
    for (auto [k, line] : std::views::enumerate(lines.lines)) {
        std::println("  line {:2}: {:5.1f} km{}", k, line.lengthKm, line.closed ? " (closed)" : "");
    }

    // 段階 5: 平滑化。
    SmoothResult smooth = smoothTracks(lines, SmoothParams{});
    check(writeSmoothPng(grid, lines, smooth, outPath("stage5_smooth.png")), outPath("stage5_smooth.png"));
    std::size_t pointCount = 0;
    for (const SmoothTrack& t : smooth.tracks) pointCount += t.points.size();
    std::println("stage 5: {} track sections, {} points, {:.1f} km after smoothing", smooth.tracks.size(), pointCount,
                 std::ranges::fold_left(smooth.tracks, 0.0, [](double s, const SmoothTrack& t) { return s + t.lengthKm; }));
    std::println("stage 5: nodes moved at most {:.2f} km, {} crossings outside junctions", smooth.maxDisplacementKm,
                 smooth.crossings.size());
    for (const PointKm& p : smooth.crossings) std::println("  crossing at ({:.2f}, {:.2f}) km", p.x, p.y);

    // 段階 6: 駅。
    StationResult stations = placeStations(grid, lines, smooth, settings.stations);
    check(writeStationsPng(grid, lines, smooth, stations, outPath("stage6_stations.png")),
          outPath("stage6_stations.png"));
    auto kindCount = [&](StationKind kind) { return std::ranges::count(stations.stations, kind, &Station::kind); };
    std::vector<double> spacings = stations.spacingsKm;
    std::ranges::sort(spacings);
    std::println("stage 6: {} stations ({} interchanges, {} terminals, {} intermediate), {:.0f}% of population "
                 "within walking distance",
                 stations.stations.size(), kindCount(StationKind::Interchange), kindCount(StationKind::Terminal),
                 kindCount(StationKind::Intermediate), 100.0 * stations.coveredPopulation / stations.totalPopulation);
    if (!spacings.empty()) {
        std::println("stage 6: station spacing along lines: median {:.2f} km, min {:.2f} km, max {:.2f} km",
                     spacings[spacings.size() / 2], spacings.front(), spacings.back());
    }

    // 3D ビューアに渡すファイル。
    check(writeNetworkFile(outPath("network.txt"), grid, lines, smooth, stations), outPath("network.txt"));

    std::println("done in {:.1f} s, images in {}/", secondsSince(start), outDir.string());
    return imagesOk ? 0 : 1;
}
