#include "network/Smoothing.h"

#include <algorithm>
#include <cmath>

namespace {

// Chaikin 法を 1 回かける。各辺を 1:3 と 3:1 に分ける 2 点で置き換え、角を削る。
// 先頭と末尾の点はそのまま残す。直線上に並んだ点は直線上に残る。
std::vector<PointKm> chaikinOnce(const std::vector<PointKm>& p) {
    if (p.size() < 3) return p;
    std::vector<PointKm> out;
    out.reserve(p.size() * 2);
    out.push_back(p.front());
    for (std::size_t k = 0; k + 1 < p.size(); ++k) {
        const PointKm& a = p[k];
        const PointKm& b = p[k + 1];
        out.push_back({0.75 * a.x + 0.25 * b.x, 0.75 * a.y + 0.25 * b.y});
        out.push_back({0.25 * a.x + 0.75 * b.x, 0.25 * a.y + 0.75 * b.y});
    }
    out.push_back(p.back());
    return out;
}

double polylineLength(const std::vector<PointKm>& p) {
    double sum = 0.0;
    for (std::size_t k = 0; k + 1 < p.size(); ++k) sum += std::hypot(p[k + 1].x - p[k].x, p[k + 1].y - p[k].y);
    return sum;
}

// 点 c が、a から b への向きの左なら正、右なら負、一直線上なら 0。
double orient(const PointKm& a, const PointKm& b, const PointKm& c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

// 線分 ab と cd が、互いの内側で真に交わるか。端点で接するだけの場合（分岐点で出会う場合）は交わりとしない。
bool properlyIntersect(const PointKm& a, const PointKm& b, const PointKm& c, const PointKm& d, PointKm& at) {
    const double d1 = orient(c, d, a), d2 = orient(c, d, b);
    const double d3 = orient(a, b, c), d4 = orient(a, b, d);
    if (!(((d1 > 0 && d2 < 0) || (d1 < 0 && d2 > 0)) && ((d3 > 0 && d4 < 0) || (d3 < 0 && d4 > 0)))) return false;
    const double t = d1 / (d1 - d2);
    at = {a.x + t * (b.x - a.x), a.y + t * (b.y - a.y)};
    return true;
}

}  // namespace

SmoothResult smoothTracks(const LineResult& lines, const SmoothParams& params) {
    const TrackGraph& g = lines.graph;
    const std::size_t nodeCount = g.nodes.size();
    SmoothResult result;
    result.edgeTrack.assign(g.edges.size(), -1);

    // 1. 残した路線の辺だけで接続数を数え、区切りの頂点を決める。
    //    消した短い路線の辺は数えないので、その分岐は分岐点にならない。
    std::vector<bool> used(g.edges.size(), false);
    for (const Line& line : lines.lines) {
        for (int e : line.edges) used[e] = true;
    }
    std::vector<int> degree(nodeCount, 0);
    for (std::size_t e = 0; e < g.edges.size(); ++e) {
        if (!used[e]) continue;
        ++degree[g.edges[e].a];
        ++degree[g.edges[e].b];
    }
    std::vector<bool> isBreak(nodeCount, false);
    for (std::size_t v = 0; v < nodeCount; ++v) isBreak[v] = degree[v] > 0 && degree[v] != 2;
    // 開いた路線の端は、接続数が 2 でも区切る（2 本の路線が端どうしで接する場合）。
    for (const Line& line : lines.lines) {
        if (line.closed) continue;
        isBreak[line.nodes.front()] = true;
        isBreak[line.nodes.back()] = true;
    }

    // start から辺 firstEdge に沿って、次の区切りの頂点まで進み、1 つの区間を作る。
    auto walk = [&](int start, int firstEdge) {
        SmoothTrack t;
        t.nodes.push_back(start);
        int v = start;
        int e = firstEdge;
        while (true) {
            result.edgeTrack[e] = static_cast<int>(result.tracks.size());
            t.edges.push_back(e);
            v = g.edges[e].a == v ? g.edges[e].b : g.edges[e].a;
            t.nodes.push_back(v);
            if (isBreak[v]) break;
            // 接続数 2 の頂点なので、まだ使っていない残した辺がちょうど 1 本ある（輪を一周した場合は無い）。
            int next = -1;
            for (const auto& link : g.adjacency[v]) {
                if (used[link.edge] && result.edgeTrack[link.edge] == -1) {
                    next = link.edge;
                    break;
                }
            }
            if (next == -1) break;
            e = next;
        }
        result.tracks.push_back(std::move(t));
    };

    // 区切りの頂点から出る辺を順にたどる。
    for (std::size_t v = 0; v < nodeCount; ++v) {
        if (!isBreak[v]) continue;
        for (const auto& link : g.adjacency[v]) {
            if (used[link.edge] && result.edgeTrack[link.edge] == -1) walk(static_cast<int>(v), link.edge);
        }
    }
    // 残った辺は、区切りの頂点を 1 つも含まない輪。番号の最も小さい頂点を区切りとして固定する。
    for (std::size_t e = 0; e < g.edges.size(); ++e) {
        if (!used[e] || result.edgeTrack[e] != -1) continue;
        int start = std::min(g.edges[e].a, g.edges[e].b);
        isBreak[start] = true;
        walk(start, static_cast<int>(e));
    }

    // 2. 頂点を路線に沿ってならす。
    //    neighbors[v] は、v を途中で通る路線ごとの (前の頂点, 次の頂点)。閉じた路線では先頭の頂点も途中とみなす。
    //    開いた路線の端としてしか現れない頂点は組を持たず、そこを通る別の路線があればその路線に従って動く。
    std::vector<std::vector<std::pair<int, int>>> neighbors(nodeCount);
    for (const Line& line : lines.lines) {
        const std::vector<int>& n = line.nodes;
        const std::size_t m = n.size();
        if (line.closed) {
            // n.front() == n.back() なので、最後の要素は飛ばす。
            for (std::size_t k = 0; k + 1 < m; ++k) {
                const int prev = k == 0 ? n[m - 2] : n[k - 1];
                neighbors[n[k]].push_back({prev, n[k + 1]});
            }
        } else {
            for (std::size_t k = 1; k + 1 < m; ++k) neighbors[n[k]].push_back({n[k - 1], n[k + 1]});
        }
    }
    std::vector<PointKm> pos(nodeCount);
    for (std::size_t v = 0; v < nodeCount; ++v) pos[v] = {g.nodes[v].x, g.nodes[v].y};
    // 各頂点を「前後の中点の平均」へ、その差の factor 倍だけ動かす。全頂点を同時に動かす。
    auto relaxStep = [&](double factor) {
        std::vector<PointKm> next = pos;
        for (std::size_t v = 0; v < nodeCount; ++v) {
            if (degree[v] <= 1 || neighbors[v].empty()) continue;  // 網の端は動かさない
            double tx = 0.0, ty = 0.0;
            for (auto [a, b] : neighbors[v]) {
                tx += 0.5 * (pos[a].x + pos[b].x);
                ty += 0.5 * (pos[a].y + pos[b].y);
            }
            tx /= static_cast<double>(neighbors[v].size());
            ty /= static_cast<double>(neighbors[v].size());
            next[v] = {pos[v].x + factor * (tx - pos[v].x), pos[v].y + factor * (ty - pos[v].y)};
        }
        pos = std::move(next);
    };
    for (int k = 0; k < params.relaxIterations; ++k) {
        relaxStep(params.lambda);
        relaxStep(params.mu);
    }
    for (std::size_t v = 0; v < nodeCount; ++v) {
        result.maxDisplacementKm =
            std::max(result.maxDisplacementKm, std::hypot(pos[v].x - g.nodes[v].x, pos[v].y - g.nodes[v].y));
    }

    // 3. 区間ごとに Chaikin 法をかける。
    for (SmoothTrack& t : result.tracks) {
        std::vector<PointKm> points;
        points.reserve(t.nodes.size());
        for (int v : t.nodes) points.push_back(pos[v]);
        for (int k = 0; k < params.chaikinIterations; ++k) points = chaikinOnce(points);
        t.lengthKm = polylineLength(points);
        t.points = std::move(points);
    }
    result.nodePositions = std::move(pos);

    // 4. 交差の検査。すべての区間の、折れ線を作る短い線分どうしを総当たりで調べる（合わせて数千本なので十分速い）。
    //    同じ区間の隣り合う線分は端点を共有するだけなので、真の交わりにはならない。
    struct Piece {
        PointKm a, b;
    };
    std::vector<Piece> pieces;
    for (const SmoothTrack& t : result.tracks) {
        for (std::size_t k = 0; k + 1 < t.points.size(); ++k) pieces.push_back({t.points[k], t.points[k + 1]});
    }
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        for (std::size_t j = i + 1; j < pieces.size(); ++j) {
            PointKm at;
            if (properlyIntersect(pieces[i].a, pieces[i].b, pieces[j].a, pieces[j].b, at)) result.crossings.push_back(at);
        }
    }
    return result;
}

std::vector<int> edgesInOrder(const TrackGraph& g, const std::vector<int>& nodes) {
    std::vector<int> edges;
    for (std::size_t k = 0; k + 1 < nodes.size(); ++k) {
        for (const auto& link : g.adjacency[nodes[k]]) {
            if (link.to == nodes[k + 1]) {
                edges.push_back(link.edge);
                break;
            }
        }
    }
    return edges;
}

std::vector<int> tracksInOrder(const TrackGraph& g, const Line& line, const SmoothResult& smooth) {
    std::vector<int> tracks;
    for (int e : edgesInOrder(g, line.nodes)) {
        const int t = smooth.edgeTrack[e];
        if (tracks.empty() || tracks.back() != t) tracks.push_back(t);
    }
    // 閉じた路線の始点が区間の途中にあると、その区間が先頭と末尾の両方に現れるので、1 つにする。
    if (line.closed && tracks.size() > 1 && tracks.front() == tracks.back()) tracks.pop_back();
    return tracks;
}
