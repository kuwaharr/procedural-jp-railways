#include "io/NetworkFile.h"

#include <fstream>
#include <print>
#include <vector>

#include "io/Colormap.h"

namespace {

const char* kindName(StationKind kind) {
    switch (kind) {
        case StationKind::Interchange: return "interchange";
        case StationKind::Terminal: return "terminal";
        default: return "intermediate";
    }
}

}  // namespace

bool writeNetworkFile(const std::string& path, const PopulationGrid& grid, const LineResult& lines,
                      const SmoothResult& smooth, const StationResult& stations) {
    std::ofstream out(path);
    if (!out) return false;
    const TrackGraph& g = lines.graph;

    std::println(out, "# procedural-jp-railways network file. Units: km, origin at the bottom-left corner.");
    std::println(out, "version 1");

    // 人口グリッド。
    std::println(out, "grid {} {} {}", grid.width, grid.height, grid.cellSizeKm);
    for (int j = 0; j < grid.height; ++j) {
        std::print(out, "density {}", j);
        for (int i = 0; i < grid.width; ++i) std::print(out, " {:.0f}", grid.at(i, j));
        std::println(out);
    }

    // 区間の端の頂点に、ファイルの中での番号を振る。
    std::vector<int> fileNode(g.nodes.size(), -1);
    std::vector<int> degree(g.nodes.size(), 0);
    for (const SmoothTrack& t : smooth.tracks) {
        ++degree[t.nodes.front()];
        ++degree[t.nodes.back()];
    }
    int nodeCount = 0;
    for (const SmoothTrack& t : smooth.tracks) {
        for (int v : {t.nodes.front(), t.nodes.back()}) {
            if (fileNode[v] != -1) continue;
            fileNode[v] = nodeCount++;
            const PointKm& p = smooth.nodePositions[v];
            std::println(out, "node {} {:.4f} {:.4f} {}", fileNode[v], p.x, p.y, degree[v] >= 3 ? "junction" : "end");
        }
    }

    // 区間。
    for (std::size_t k = 0; k < smooth.tracks.size(); ++k) {
        const SmoothTrack& t = smooth.tracks[k];
        std::print(out, "track {} {} {} {}", k, fileNode[t.nodes.front()], fileNode[t.nodes.back()], t.points.size());
        for (const PointKm& p : t.points) std::print(out, " {:.4f} {:.4f}", p.x, p.y);
        std::println(out);
    }

    // 路線。色は確認の画像と同じ。
    for (std::size_t k = 0; k < lines.lines.size(); ++k) {
        const Line& line = lines.lines[k];
        const Rgb c = lineColor(static_cast<int>(k));
        const std::vector<int> tracks = tracksInOrder(g, line, smooth);
        std::print(out, "line {} {} {:.3f} {:.3f} {:.3f} {}", k, line.closed ? "closed" : "open", c.r, c.g, c.b,
                   tracks.size());
        for (int t : tracks) std::print(out, " {}", t);
        std::println(out);
    }

    // 駅。
    for (std::size_t k = 0; k < stations.stations.size(); ++k) {
        const Station& s = stations.stations[k];
        std::print(out, "station {} {:.4f} {:.4f} {} {} {} {:.4f} {}", k, s.x, s.y, kindName(s.kind),
                   s.node >= 0 ? fileNode[s.node] : -1, s.track, s.offsetKm, s.lines.size());
        for (int l : s.lines) std::print(out, " {}", l);
        std::println(out);
    }
    return static_cast<bool>(out);
}
