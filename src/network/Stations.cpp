#include "network/Stations.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

// 点 (x, y) から半径 radiusKm 以内に中心があるセルのそれぞれについて fn(セルの番号) を呼ぶ。
template <class Fn>
void forEachCellInRadius(const PopulationGrid& grid, double x, double y, double radiusKm, Fn fn) {
    const int i0 = std::max(0, static_cast<int>(std::floor((x - radiusKm) / grid.cellSizeKm)));
    const int i1 = std::min(grid.width - 1, static_cast<int>(std::floor((x + radiusKm) / grid.cellSizeKm)));
    const int j0 = std::max(0, static_cast<int>(std::floor((y - radiusKm) / grid.cellSizeKm)));
    const int j1 = std::min(grid.height - 1, static_cast<int>(std::floor((y + radiusKm) / grid.cellSizeKm)));
    for (int j = j0; j <= j1; ++j) {
        for (int i = i0; i <= i1; ++i) {
            const double dx = grid.cellCenterX(i) - x;
            const double dy = grid.cellCenterY(j) - y;
            if (dx * dx + dy * dy <= radiusKm * radiusKm) fn(static_cast<std::size_t>(j) * grid.width + i);
        }
    }
}

// 折れ線の始点からの道のり s の位置。
PointKm pointAt(const std::vector<PointKm>& p, const std::vector<double>& cumulative, double s) {
    auto it = std::ranges::upper_bound(cumulative, s);
    std::size_t k = std::min<std::size_t>(std::max<std::ptrdiff_t>(it - cumulative.begin(), 1), p.size() - 1);
    const double len = cumulative[k] - cumulative[k - 1];
    const double t = len > 0.0 ? (s - cumulative[k - 1]) / len : 0.0;
    return {p[k - 1].x + t * (p[k].x - p[k - 1].x), p[k - 1].y + t * (p[k].y - p[k - 1].y)};
}

std::vector<double> cumulativeLengths(const std::vector<PointKm>& p) {
    std::vector<double> c(p.size(), 0.0);
    for (std::size_t k = 1; k < p.size(); ++k) c[k] = c[k - 1] + std::hypot(p[k].x - p[k - 1].x, p[k].y - p[k - 1].y);
    return c;
}

}  // namespace

StationResult placeStations(const PopulationGrid& grid, const LineResult& lines, const SmoothResult& smooth,
                            const StationParams& params) {
    const TrackGraph& g = lines.graph;
    StationResult result;
    const double cellArea = grid.cellAreaKm2();
    result.totalPopulation = grid.totalPopulation();

    std::vector<bool> covered(grid.density.size(), false);
    // 駅の徒歩圏の人口を「含まれた」とし、新しく含めた人口を返す。
    auto cover = [&](double x, double y) {
        double added = 0.0;
        forEachCellInRadius(grid, x, y, params.walkRadiusKm, [&](std::size_t c) {
            if (covered[c]) return;
            covered[c] = true;
            added += grid.density[c] * cellArea;
        });
        return added;
    };

    // 1. 分岐点と終点の駅。接続数は残した路線の辺だけで数える。
    std::vector<int> degree(g.nodes.size(), 0);
    for (const Line& line : lines.lines) {
        for (int e : line.edges) {
            ++degree[g.edges[e].a];
            ++degree[g.edges[e].b];
        }
    }
    std::vector<bool> isTerminal(g.nodes.size(), false);
    for (const Line& line : lines.lines) {
        if (line.closed) continue;
        isTerminal[line.nodes.front()] = true;
        isTerminal[line.nodes.back()] = true;
    }
    std::vector<int> nodeStation(g.nodes.size(), -1);  // 頂点 → その頂点にある駅の番号
    for (std::size_t v = 0; v < g.nodes.size(); ++v) {
        if (degree[v] < 3 && !isTerminal[v]) continue;
        Station s;
        s.x = smooth.nodePositions[v].x;
        s.y = smooth.nodePositions[v].y;
        s.kind = degree[v] >= 3 ? StationKind::Interchange : StationKind::Terminal;
        s.node = static_cast<int>(v);
        nodeStation[v] = static_cast<int>(result.stations.size());
        result.stations.push_back(std::move(s));
    }
    for (std::size_t k = 0; k < lines.lines.size(); ++k) {
        for (int v : lines.lines[k].nodes) {
            const int s = nodeStation[v];
            if (s >= 0 && (result.stations[s].lines.empty() || result.stations[s].lines.back() != static_cast<int>(k))) {
                result.stations[s].lines.push_back(static_cast<int>(k));
            }
        }
    }
    for (Station& s : result.stations) s.newPopulation = cover(s.x, s.y);

    // 2. 候補点。各区間の両端は分岐点か終点なので、その間だけに並べる。
    struct Candidate {
        int track = 0;
        double offsetKm = 0.0;
        PointKm p;
    };
    std::vector<Candidate> candidates;
    std::vector<std::vector<double>> cumulative(smooth.tracks.size());
    for (std::size_t t = 0; t < smooth.tracks.size(); ++t) {
        const std::vector<PointKm>& p = smooth.tracks[t].points;
        cumulative[t] = cumulativeLengths(p);
        const double length = cumulative[t].back();
        for (double s = params.candidateSpacingKm; s < length - 0.5 * params.candidateSpacingKm;
             s += params.candidateSpacingKm) {
            candidates.push_back({static_cast<int>(t), s, pointAt(p, cumulative[t], s)});
        }
    }

    // 3〜4. 新しい人口が最も多い候補に駅を置くことを、σ を下回るまでくり返す。
    //       置くたびに全候補を数え直す（候補は数千、1 候補あたりのセルは約 200 なので十分速い）。
    std::vector<int> edgeLine(g.edges.size(), -1);
    for (std::size_t k = 0; k < lines.lines.size(); ++k) {
        for (int e : lines.lines[k].edges) edgeLine[e] = static_cast<int>(k);
    }
    while (!candidates.empty()) {
        double bestGain = -1.0;
        std::size_t best = 0;
        for (std::size_t c = 0; c < candidates.size(); ++c) {
            double gain = 0.0;
            forEachCellInRadius(grid, candidates[c].p.x, candidates[c].p.y, params.walkRadiusKm, [&](std::size_t cell) {
                if (!covered[cell]) gain += grid.density[cell] * cellArea;
            });
            if (gain > bestGain) {
                bestGain = gain;
                best = c;
            }
        }
        if (bestGain < params.sigma) break;
        const Candidate& c = candidates[best];
        Station s;
        s.x = c.p.x;
        s.y = c.p.y;
        s.kind = StationKind::Intermediate;
        s.track = c.track;
        s.offsetKm = c.offsetKm;
        s.lines = {edgeLine[smooth.tracks[c.track].edges.front()]};
        s.newPopulation = cover(s.x, s.y);
        result.stations.push_back(std::move(s));
        candidates.erase(candidates.begin() + static_cast<std::ptrdiff_t>(best));
    }
    for (std::size_t c = 0; c < covered.size(); ++c) {
        if (covered[c]) result.coveredPopulation += grid.density[c] * cellArea;
    }

    // 駅間隔: 各路線を始点からたどり、通る駅の道のりを並べて、隣どうしの差を取る。
    std::vector<std::vector<int>> trackStations(smooth.tracks.size());  // 区間 → その上の途中の駅
    for (std::size_t s = 0; s < result.stations.size(); ++s) {
        if (result.stations[s].track >= 0) trackStations[result.stations[s].track].push_back(static_cast<int>(s));
    }
    for (const Line& original : lines.lines) {
        // 閉じた路線の始点は区間の途中にあることがある（環状線の始点が接続数 2 の頂点の場合）ので、
        // 区間の境目から始まるように回す。
        Line line = original;
        line.edges = edgesInOrder(g, line.nodes);
        if (line.closed) {
            const std::size_t m = line.edges.size();
            std::size_t k0 = 0;
            for (std::size_t k = 0; k < m; ++k) {
                // 頂点 nodes[k] から辺 edges[k] へ進むところが、ある区間の始まり（どちら向きでも）なら、そこから回す。
                const SmoothTrack& t = smooth.tracks[smooth.edgeTrack[line.edges[k]]];
                if ((t.edges.front() == line.edges[k] && t.nodes.front() == line.nodes[k]) ||
                    (t.edges.back() == line.edges[k] && t.nodes.back() == line.nodes[k])) {
                    k0 = k;
                    break;
                }
            }
            std::ranges::rotate(line.edges, line.edges.begin() + static_cast<std::ptrdiff_t>(k0));
            line.nodes.pop_back();
            std::ranges::rotate(line.nodes, line.nodes.begin() + static_cast<std::ptrdiff_t>(k0));
            line.nodes.push_back(line.nodes.front());
        }
        std::vector<double> at;  // 路線の始点からの道のり
        double base = 0.0;
        if (nodeStation[line.nodes.front()] >= 0) at.push_back(0.0);
        std::size_t k = 0;
        while (k < line.edges.size()) {
            const int t = smooth.edgeTrack[line.edges[k]];
            const SmoothTrack& track = smooth.tracks[t];
            const bool forward = track.edges.front() == line.edges[k];  // 区間を始点側から通るか
            const double length = track.lengthKm;
            std::vector<double> offsets;
            for (int s : trackStations[t]) {
                offsets.push_back(forward ? result.stations[s].offsetKm : length - result.stations[s].offsetKm);
            }
            std::ranges::sort(offsets);
            for (double o : offsets) at.push_back(base + o);
            base += length;
            k += track.edges.size();
            if (nodeStation[line.nodes[k]] >= 0) at.push_back(base);
        }
        if (line.closed && at.size() >= 2 && at.front() == 0.0 && nodeStation[line.nodes.front()] >= 0) at.pop_back();
        for (std::size_t i = 1; i < at.size(); ++i) result.spacingsKm.push_back(at[i] - at[i - 1]);
        if (line.closed && !at.empty()) result.spacingsKm.push_back(base - at.back() + at.front());
    }
    return result;
}
