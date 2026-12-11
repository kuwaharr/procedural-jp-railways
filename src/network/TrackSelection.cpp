#include "network/TrackSelection.h"

#include <algorithm>
#include <queue>

namespace {

// 線路の辺だけを数えた、区画ごとの接続数。
std::vector<int> trackDegrees(const ZoneGraph& graph, const std::vector<EdgeState>& state) {
    std::vector<int> degree(graph.adjacency.size(), 0);
    for (std::size_t e = 0; e < graph.edges.size(); ++e) {
        if (state[e] != EdgeState::Track) continue;
        ++degree[graph.edges[e].a];
        ++degree[graph.edges[e].b];
    }
    return degree;
}

// 2. 一番大きいつながった部分（線路の総延長で比べる）以外を RemovedComponent にする。
void keepLargestComponent(const ZoneGraph& graph, std::vector<EdgeState>& state) {
    std::size_t n = graph.adjacency.size();
    std::vector<int> component(n, -1);
    std::vector<double> lengthOf;  // 部分ごとの総延長

    for (std::size_t start = 0; start < n; ++start) {
        if (component[start] != -1) continue;
        // 線路の辺を持たない区画は飛ばす。
        bool hasTrack = std::ranges::any_of(graph.adjacency[start],
                                            [&](const auto& link) { return state[link.edge] == EdgeState::Track; });
        if (!hasTrack) continue;

        int id = static_cast<int>(lengthOf.size());
        lengthOf.push_back(0.0);
        std::queue<int> queue;
        component[start] = id;
        queue.push(static_cast<int>(start));
        while (!queue.empty()) {
            int u = queue.front();
            queue.pop();
            for (const auto& link : graph.adjacency[u]) {
                if (state[link.edge] != EdgeState::Track) continue;
                if (u < link.to) lengthOf[id] += graph.edges[link.edge].lengthKm;  // 各辺を 1 回だけ数える
                if (component[link.to] == -1) {
                    component[link.to] = id;
                    queue.push(link.to);
                }
            }
        }
    }
    if (lengthOf.empty()) return;

    int largest = static_cast<int>(std::ranges::max_element(lengthOf) - lengthOf.begin());
    for (std::size_t e = 0; e < graph.edges.size(); ++e) {
        if (state[e] == EdgeState::Track && component[graph.edges[e].a] != largest) {
            state[e] = EdgeState::RemovedComponent;
        }
    }
}

// 3. 分岐点から伸びる短い行き止まりを消す。1 本でも消したら true。
bool pruneShortSpurs(const ZoneGraph& graph, double minSpurKm, std::vector<EdgeState>& state) {
    std::vector<int> degree = trackDegrees(graph, state);
    bool removedAny = false;

    for (std::size_t leaf = 0; leaf < degree.size(); ++leaf) {
        if (degree[leaf] != 1) continue;

        // 行き止まりの区画から、接続数が 2 の区画を通り抜けて進み、分岐点か別の端に着くまでたどる。
        std::vector<int> path;
        double length = 0.0;
        int current = static_cast<int>(leaf);
        int previousEdge = -1;
        while (true) {
            int nextEdge = -1;
            int nextNode = -1;
            for (const auto& link : graph.adjacency[current]) {
                if (state[link.edge] == EdgeState::Track && link.edge != previousEdge) {
                    nextEdge = link.edge;
                    nextNode = link.to;
                    break;
                }
            }
            if (nextEdge == -1) break;
            path.push_back(nextEdge);
            length += graph.edges[nextEdge].lengthKm;
            previousEdge = nextEdge;
            current = nextNode;
            if (degree[current] != 2) break;
        }

        // 分岐点に着いた短い枝だけを消す。別の端に着いた（1 本の線だけの）場合は残す。
        if (degree[current] >= 3 && length < minSpurKm) {
            for (int e : path) state[e] = EdgeState::RemovedSpur;
            --degree[current];
            degree[leaf] = 0;
            removedAny = true;
        }
    }
    return removedAny;
}

}  // namespace

TrackResult selectTrack(const ZoneGrid& zones, const ZoneGraph& graph, const std::vector<double>& flow,
                        const TrackParams& params) {
    TrackResult result;
    std::size_t edgeCount = graph.edges.size();
    result.state.assign(edgeCount, EdgeState::BelowThreshold);

    // 1. 流量の基準で選ぶ。
    double maxFlow = std::ranges::max(flow);
    for (std::size_t e = 0; e < edgeCount; ++e) {
        if (maxFlow > 0.0 && flow[e] >= params.theta * maxFlow) result.state[e] = EdgeState::Track;
    }

    // 2. 一番大きい部分だけ残す。3. 短い行き止まりを消す。
    // 行き止まりを消しても部分が分かれることはないので、2 は 1 回でよい。
    keepLargestComponent(graph, result.state);
    while (pruneShortSpurs(graph, params.minSpurKm, result.state)) {
    }

    // 集計。
    std::vector<int> degree = trackDegrees(graph, result.state);
    int nodeCount = 0;
    for (int d : degree) {
        if (d > 0) ++nodeCount;
        if (d >= 3) ++result.junctionCount;
        if (d == 1) ++result.endCount;
    }
    for (std::size_t e = 0; e < edgeCount; ++e) {
        if (result.state[e] != EdgeState::Track) continue;
        ++result.trackEdgeCount;
        result.trackLengthKm += graph.edges[e].lengthKm;
    }
    // つながった部分が 1 つなので、独立な輪の数は 辺 − 頂点 + 1。
    if (nodeCount > 0) result.cycleRank = result.trackEdgeCount - nodeCount + 1;

    // 斜めの交差: 区画 (i, j) の右上への辺と、(i + 1, j) の左上への辺は、4 区画の真ん中で交わる。
    // 両方が線路だと、分岐点のない場所で線路が交差していることになる（後の段階で扱う）。
    auto findEdge = [&](int a, int b) {
        auto it = std::ranges::find(graph.adjacency[a], b, &ZoneGraph::Link::to);
        return it != graph.adjacency[a].end() ? it->edge : -1;
    };
    for (int j = 0; j + 1 < zones.height; ++j) {
        for (int i = 0; i + 1 < zones.width; ++i) {
            int up = findEdge(zones.index(i, j), zones.index(i + 1, j + 1));
            int down = findEdge(zones.index(i + 1, j), zones.index(i, j + 1));
            if (up >= 0 && down >= 0 && result.state[up] == EdgeState::Track &&
                result.state[down] == EdgeState::Track) {
                ++result.diagonalCrossings;
            }
        }
    }
    return result;
}
