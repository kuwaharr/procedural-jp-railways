#include "network/LineExtraction.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <limits>
#include <numeric>
#include <queue>

namespace {

constexpr double kPi = 3.14159265358979323846;

// 区間: 端か分岐点から、接続数 2 の頂点だけを通って、次の端か分岐点まで。
struct Segment {
    std::vector<int> nodes;  // nodes.front() と nodes.back() が端か分岐点
    std::vector<int> edges;
    double lengthKm = 0.0;
    double meanFlow = 0.0;
};

// 1. 線路グラフを作る。
TrackGraph buildTrackGraph(const ZoneGrid& zones, const ZoneGraph& zoneGraph, const std::vector<double>& flow,
                           const TrackResult& track, int& crossingNodes) {
    TrackGraph g;
    std::vector<int> nodeOfZone(zones.count(), -1);
    auto zoneNode = [&](int zone) {
        if (nodeOfZone[zone] == -1) {
            nodeOfZone[zone] = static_cast<int>(g.nodes.size());
            g.nodes.push_back({zones.centerX(zone), zones.centerY(zone), zone});
        }
        return nodeOfZone[zone];
    };
    auto addEdge = [&](int a, int b, double flowValue) {
        double length = std::hypot(g.nodes[a].x - g.nodes[b].x, g.nodes[a].y - g.nodes[b].y);
        g.edges.push_back({a, b, length, flowValue});
    };
    auto findZoneEdge = [&](int a, int b) {
        for (const auto& link : zoneGraph.adjacency[a]) {
            if (link.to == b) return link.edge;
        }
        return -1;
    };

    // 斜めに交差している辺の組を先に見つける。区画 (i, j) の右上への辺と (i + 1, j) の左上への辺。
    std::vector<bool> isCrossing(zoneGraph.edges.size(), false);
    std::vector<std::pair<int, int>> crossings;
    for (int j = 0; j + 1 < zones.height; ++j) {
        for (int i = 0; i + 1 < zones.width; ++i) {
            int up = findZoneEdge(zones.index(i, j), zones.index(i + 1, j + 1));
            int down = findZoneEdge(zones.index(i + 1, j), zones.index(i, j + 1));
            if (up >= 0 && down >= 0 && track.state[up] == EdgeState::Track &&
                track.state[down] == EdgeState::Track) {
                isCrossing[up] = isCrossing[down] = true;
                crossings.push_back({up, down});
            }
        }
    }

    // 交差していない線路の辺はそのまま入れる。
    for (std::size_t e = 0; e < zoneGraph.edges.size(); ++e) {
        if (track.state[e] != EdgeState::Track || isCrossing[e]) continue;
        addEdge(zoneNode(zoneGraph.edges[e].a), zoneNode(zoneGraph.edges[e].b), flow[e]);
    }

    // 交差している辺の組は、交点に頂点を足し、それぞれを 2 本に分ける。
    for (const auto& [up, down] : crossings) {
        const auto& eu = zoneGraph.edges[up];
        const auto& ed = zoneGraph.edges[down];
        int center = static_cast<int>(g.nodes.size());
        g.nodes.push_back({0.5 * (zones.centerX(eu.a) + zones.centerX(eu.b)),
                           0.5 * (zones.centerY(eu.a) + zones.centerY(eu.b)), -1});
        addEdge(zoneNode(eu.a), center, flow[up]);
        addEdge(center, zoneNode(eu.b), flow[up]);
        addEdge(zoneNode(ed.a), center, flow[down]);
        addEdge(center, zoneNode(ed.b), flow[down]);
    }
    crossingNodes = static_cast<int>(crossings.size());

    g.adjacency.resize(g.nodes.size());
    for (std::size_t e = 0; e < g.edges.size(); ++e) {
        g.adjacency[g.edges[e].a].push_back({g.edges[e].b, static_cast<int>(e)});
        g.adjacency[g.edges[e].b].push_back({g.edges[e].a, static_cast<int>(e)});
    }
    return g;
}

int degree(const TrackGraph& g, int node) { return static_cast<int>(g.adjacency[node].size()); }

void finishSegment(const TrackGraph& g, Segment& s) {
    double weighted = 0.0;
    for (int e : s.edges) {
        s.lengthKm += g.edges[e].lengthKm;
        weighted += g.edges[e].flow * g.edges[e].lengthKm;
    }
    s.meanFlow = s.lengthKm > 0.0 ? weighted / s.lengthKm : 0.0;
}

// 2. 端と分岐点で区切って区間を作る。
std::vector<Segment> buildSegments(const TrackGraph& g) {
    std::vector<Segment> segments;
    std::vector<bool> used(g.edges.size(), false);

    // 頂点 start から辺 firstEdge に沿って、接続数 2 の頂点を通り抜けて進む。
    auto walk = [&](int start, int firstEdge) {
        Segment s;
        s.nodes.push_back(start);
        int current = start;
        int edge = firstEdge;
        while (true) {
            used[edge] = true;
            s.edges.push_back(edge);
            current = g.edges[edge].a == current ? g.edges[edge].b : g.edges[edge].a;
            s.nodes.push_back(current);
            if (degree(g, current) != 2 || current == start) break;
            int next = -1;
            for (const auto& link : g.adjacency[current]) {
                if (!used[link.edge]) next = link.edge;
            }
            if (next == -1) break;
            edge = next;
        }
        finishSegment(g, s);
        segments.push_back(s);
    };

    for (std::size_t v = 0; v < g.nodes.size(); ++v) {
        if (degree(g, static_cast<int>(v)) == 2) continue;
        for (const auto& link : g.adjacency[v]) {
            if (!used[link.edge]) walk(static_cast<int>(v), link.edge);
        }
    }
    // 端も分岐点も含まない輪（接続数 2 の頂点だけの輪）が残っていれば、それも 1 つの区間にする。
    for (std::size_t e = 0; e < g.edges.size(); ++e) {
        if (!used[e]) walk(g.edges[e].a, static_cast<int>(e));
    }
    return segments;
}

// 折れ線 path（頂点の列）の先頭から distance [km] だけ進んだ点。折れ線が短ければ最後の点。
void pointAlong(const TrackGraph& g, const std::vector<int>& path, double distance, double& x, double& y) {
    x = g.nodes[path.front()].x;
    y = g.nodes[path.front()].y;
    double remaining = distance;
    for (std::size_t k = 1; k < path.size(); ++k) {
        const auto& p = g.nodes[path[k - 1]];
        const auto& q = g.nodes[path[k]];
        double len = std::hypot(q.x - p.x, q.y - p.y);
        if (len >= remaining) {
            double t = remaining / len;
            x = p.x + (q.x - p.x) * t;
            y = p.y + (q.y - p.y) * t;
            return;
        }
        remaining -= len;
        x = q.x;
        y = q.y;
    }
}

// 向き (ax, ay) から (bx, by) への曲がる角度 [度]（0〜180）。
double turnDegrees(double ax, double ay, double bx, double by) {
    double la = std::hypot(ax, ay);
    double lb = std::hypot(bx, by);
    if (la == 0.0 || lb == 0.0) return 180.0;
    double c = std::clamp((ax * bx + ay * by) / (la * lb), -1.0, 1.0);
    return std::acos(c) * 180.0 / kPi;
}

// 区間を、頂点 from から始まる向きの頂点の列として返す。
std::vector<int> orientedNodes(const Segment& s, int from) {
    std::vector<int> nodes = s.nodes;
    if (nodes.front() != from) std::reverse(nodes.begin(), nodes.end());
    return nodes;
}

// 2'. 点 (cx, cy) を囲む輪のうち、辺の重み 長さ ÷ 相対流量 の合計が最小のもの。
// 返り値は輪が通る頂点の列（先頭の頂点を最後にもう一度入れる）。見つからなければ空。
//
// 方法: (cx, cy) から右へ水平な半直線を引く。輪が点を囲むのは、輪がこの半直線を奇数回横切るとき。
// 「頂点 v, これまでに半直線を横切った回数の偶奇 p」を状態とし、半直線を横切る辺を通ると p が反転する
// グラフを考える。状態 (v, 0) から (v, 1) への最短経路は、v を通り点を囲む最短の閉じた道になる。
// これをすべての v について求め、長さが minRingKm 以上で、同じ頂点を 2 回通らないもののうち最小のものを選ぶ。
std::vector<int> findEnclosingRing(const TrackGraph& g, double cx, double cy, double minRingKm) {
    // 半直線が頂点をちょうど通らないよう、y を少しずらす（頂点は 0.5 km 単位の位置にしかない）。
    const double rayY = cy + 0.123;
    double maxFlow = 0.0;
    for (const auto& e : g.edges) maxFlow = std::max(maxFlow, e.flow);
    if (maxFlow <= 0.0) return {};

    std::size_t edgeCount = g.edges.size();
    std::vector<double> weight(edgeCount);
    std::vector<bool> crossesRay(edgeCount);
    for (std::size_t e = 0; e < edgeCount; ++e) {
        const auto& a = g.nodes[g.edges[e].a];
        const auto& b = g.nodes[g.edges[e].b];
        weight[e] = g.edges[e].lengthKm / std::max(g.edges[e].flow / maxFlow, 1e-9);
        bool straddles = (a.y < rayY) != (b.y < rayY);
        if (straddles) {
            double x = a.x + (rayY - a.y) / (b.y - a.y) * (b.x - a.x);
            crossesRay[e] = x > cx;
        }
    }

    const double inf = std::numeric_limits<double>::infinity();
    std::size_t n = g.nodes.size();
    std::vector<int> best;
    double bestCost = inf;
    std::vector<double> dist(2 * n);
    std::vector<int> parent(2 * n);  // 直前の状態
    for (std::size_t source = 0; source < n; ++source) {
        if (g.adjacency[source].size() < 2) continue;  // 端は輪に含まれない
        std::fill(dist.begin(), dist.end(), inf);
        std::fill(parent.begin(), parent.end(), -1);
        using Item = std::pair<double, int>;
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> queue;
        int start = static_cast<int>(2 * source);
        int goal = start + 1;
        dist[start] = 0.0;
        queue.push({0.0, start});
        while (!queue.empty()) {
            auto [d, state] = queue.top();
            queue.pop();
            if (d > dist[state]) continue;
            if (state == goal || d >= bestCost) break;
            int v = state / 2;
            int parity = state % 2;
            for (const auto& link : g.adjacency[v]) {
                int next = 2 * link.to + (crossesRay[link.edge] ? 1 - parity : parity);
                double nd = d + weight[link.edge];
                if (nd < dist[next]) {
                    dist[next] = nd;
                    parent[next] = state;
                    queue.push({nd, next});
                }
            }
        }
        if (dist[goal] >= bestCost) continue;

        // 経路を復元し、同じ頂点を 2 回通らないことと長さを確かめる。
        std::vector<int> cycle;
        for (int state = goal; state != -1; state = parent[state]) cycle.push_back(state / 2);
        std::reverse(cycle.begin(), cycle.end());  // source, ..., source
        std::vector<int> sorted(cycle.begin(), cycle.end() - 1);
        std::sort(sorted.begin(), sorted.end());
        if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end()) continue;
        double length = 0.0;
        for (std::size_t k = 1; k < cycle.size(); ++k) {
            const auto& a = g.nodes[cycle[k - 1]];
            const auto& b = g.nodes[cycle[k]];
            length += std::hypot(a.x - b.x, a.y - b.y);
        }
        if (length < minRingKm) continue;
        bestCost = dist[goal];
        best = cycle;
    }
    return best;
}

class LineBuilder {
public:
    LineBuilder(const TrackGraph& g, const std::vector<Segment>& segments, const LineParams& params)
        : g_(g), segments_(segments), params_(params), used_(segments.size(), false),
          segmentsAt_(g.nodes.size()) {
        for (std::size_t s = 0; s < segments.size(); ++s) {
            segmentsAt_[segments[s].nodes.front()].push_back(static_cast<int>(s));
            if (segments[s].nodes.back() != segments[s].nodes.front()) {
                segmentsAt_[segments[s].nodes.back()].push_back(static_cast<int>(s));
            }
        }
    }

    // 2'. 輪（頂点の列）が通る区間を使用済みにし、1 本の閉じた路線として返す。
    // 輪は分岐点の間を区間ごとに通るので、輪の辺を含む区間をすべて取り出せばよい。
    Line takeRing(const std::vector<int>& cycle) {
        std::vector<bool> inRing(g_.edges.size(), false);
        for (std::size_t k = 1; k < cycle.size(); ++k) {
            for (const auto& link : g_.adjacency[cycle[k - 1]]) {
                if (link.to == cycle[k]) inRing[link.edge] = true;
            }
        }
        std::vector<int> segs;
        for (std::size_t s = 0; s < segments_.size(); ++s) {
            if (inRing[segments_[s].edges.front()]) {
                used_[s] = true;
                segs.push_back(static_cast<int>(s));
            }
        }
        return makeLine(cycle, segs);
    }

    // 3. 端から路線を作る。流量の多い区間に接する端から順に始める。
    void buildFromEnds(std::vector<Line>& lines) {
        std::vector<int> ends;
        for (std::size_t v = 0; v < g_.nodes.size(); ++v) {
            if (degree(g_, static_cast<int>(v)) == 1) ends.push_back(static_cast<int>(v));
        }
        std::stable_sort(ends.begin(), ends.end(), [&](int a, int b) {
            return segments_[segmentsAt_[a][0]].meanFlow > segments_[segmentsAt_[b][0]].meanFlow;
        });
        for (int end : ends) {
            int s = segmentsAt_[end][0];
            if (used_[s]) continue;  // 反対側の端から来た路線がすでに使った
            std::vector<int> path = orientedNodes(segments_[s], end);
            std::vector<int> segs = {s};
            used_[s] = true;
            extend(path, segs, end);
            lines.push_back(makeLine(path, segs));
        }
    }

    // 4. 残った区間から路線を作る。流量の多い区間から順に始め、両方向に伸ばす。
    void buildFromRemaining(std::vector<Line>& lines) {
        std::vector<int> order(segments_.size());
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(),
                         [&](int a, int b) { return segments_[a].meanFlow > segments_[b].meanFlow; });
        for (int s : order) {
            if (used_[s]) continue;
            used_[s] = true;
            int start = segments_[s].nodes.front();
            std::vector<int> path = segments_[s].nodes;
            std::vector<int> segs = {s};
            // 前へ伸ばす。出発点に戻ってきたら閉じた路線。
            bool closed = extend(path, segs, start);
            if (!closed) {
                // 後ろへ伸ばす: 列を反転して前へ伸ばし、もう一度反転する。
                std::reverse(path.begin(), path.end());
                std::reverse(segs.begin(), segs.end());
                extend(path, segs, -1);
                std::reverse(path.begin(), path.end());
                std::reverse(segs.begin(), segs.end());
            }
            Line line = makeLine(path, segs);
            line.closed = closed || path.front() == path.back();
            lines.push_back(line);
        }
    }

private:
    // path の末尾の頂点から、一番まっすぐ進める未使用の区間をつないでいく。
    // closeAt の頂点に戻ってきたら止めて true を返す（閉じた路線）。
    bool extend(std::vector<int>& path, std::vector<int>& segs, int closeAt) {
        while (true) {
            int v = path.back();
            if (v == closeAt && path.size() > 1) return true;
            if (degree(g_, v) < 3) return false;  // 端（接続数 1）

            // 入ってくる向き: 数 km 手前の点から v へ。
            std::vector<int> back(path.rbegin(), path.rend());
            double bx, by;
            pointAlong(g_, back, params_.lookAheadKm, bx, by);
            double inX = g_.nodes[v].x - bx;
            double inY = g_.nodes[v].y - by;

            int best = -1;
            double bestTurn = params_.maxTurnDegrees;
            for (int s : segmentsAt_[v]) {
                if (used_[s]) continue;
                std::vector<int> ahead = orientedNodes(segments_[s], v);
                double ax, ay;
                pointAlong(g_, ahead, params_.lookAheadKm, ax, ay);
                double turn = turnDegrees(inX, inY, ax - g_.nodes[v].x, ay - g_.nodes[v].y);
                if (turn < bestTurn) {
                    bestTurn = turn;
                    best = s;
                }
            }
            if (best == -1) return false;  // まっすぐ進める区間がない

            used_[best] = true;
            std::vector<int> ahead = orientedNodes(segments_[best], v);
            path.insert(path.end(), ahead.begin() + 1, ahead.end());
            segs.push_back(best);
        }
    }

    Line makeLine(const std::vector<int>& path, const std::vector<int>& segs) const {
        Line line;
        line.nodes = path;
        double weighted = 0.0;
        for (int s : segs) {
            line.edges.insert(line.edges.end(), segments_[s].edges.begin(), segments_[s].edges.end());
            line.lengthKm += segments_[s].lengthKm;
            weighted += segments_[s].meanFlow * segments_[s].lengthKm;
        }
        line.meanFlow = line.lengthKm > 0.0 ? weighted / line.lengthKm : 0.0;
        line.closed = path.size() > 2 && path.front() == path.back();
        return line;
    }

    const TrackGraph& g_;
    const std::vector<Segment>& segments_;
    const LineParams& params_;
    std::vector<bool> used_;
    std::vector<std::vector<int>> segmentsAt_;  // 頂点ごとの、そこを端に持つ区間
};

}  // namespace

LineResult extractLines(const ZoneGrid& zones, const ZoneGraph& zoneGraph, const std::vector<double>& flow,
                        const TrackResult& track, const LineParams& params) {
    LineResult result;
    result.graph = buildTrackGraph(zones, zoneGraph, flow, track, result.crossingNodes);
    const TrackGraph& g = result.graph;
    for (std::size_t v = 0; v < g.nodes.size(); ++v) {
        if (degree(g, static_cast<int>(v)) >= 3) ++result.junctionCount;
    }

    std::vector<Segment> segments = buildSegments(g);
    std::vector<Line> lines;
    LineBuilder builder(g, segments, params);

    // 2'. 都心を囲む輪を探し、見つかれば先に環状線にする。都心は最も人口の多い区画の中心。
    int center = static_cast<int>(std::max_element(zones.population.begin(), zones.population.end()) -
                                   zones.population.begin());
    std::vector<int> ring = findEnclosingRing(g, zones.centerX(center), zones.centerY(center), params.minRingKm);
    if (!ring.empty()) lines.push_back(builder.takeRing(ring));

    builder.buildFromEnds(lines);
    builder.buildFromRemaining(lines);

    // 5. 短い路線を消す。短い路線は路線としての意味が薄いので、端が行き止まりか分岐点かによらず消す。
    // 閉じた路線（環状線など）は消さない。
    for (Line& line : lines) {
        if (!line.closed && line.lengthKm < params.minLineKm) {
            result.removedLines.push_back(line);
        } else {
            result.lines.push_back(line);
        }
    }

    // 短い路線を消したことで網が分かれていないかを数える（残した路線の辺だけでつながりを調べる）。
    {
        std::vector<int> parent(g.nodes.size());
        std::iota(parent.begin(), parent.end(), 0);
        auto find = [&](int v) {
            while (parent[v] != v) v = parent[v] = parent[parent[v]];
            return v;
        };
        std::vector<bool> touched(g.nodes.size(), false);
        for (const Line& line : lines) {
            if (!line.closed && line.lengthKm < params.minLineKm) continue;
            for (int e : line.edges) {
                touched[g.edges[e].a] = touched[g.edges[e].b] = true;
                parent[find(g.edges[e].a)] = find(g.edges[e].b);
            }
        }
        for (std::size_t v = 0; v < g.nodes.size(); ++v) {
            if (touched[v] && find(static_cast<int>(v)) == static_cast<int>(v)) ++result.componentCount;
        }
    }

    // 環状線を先頭に置き、残りは長い順に並べる。
    std::stable_sort(result.lines.begin() + (ring.empty() ? 0 : 1), result.lines.end(),
                     [](const Line& a, const Line& b) { return a.lengthKm > b.lengthKm; });
    if (!ring.empty()) result.ringLine = 0;

    // 検査: すべての辺が、残した路線か消した路線のどちらか 1 本だけに属しているか。
    std::vector<int> count(g.edges.size(), 0);
    for (const auto* list : {&result.lines, &result.removedLines}) {
        for (const Line& line : *list) {
            for (int e : line.edges) ++count[e];
        }
    }
    for (int c : count) {
        if (c != 1) ++result.unassignedEdges;
    }
    return result;
}
