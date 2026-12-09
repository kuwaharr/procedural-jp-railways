#include "network/FlowAssignment.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <numeric>
#include <queue>
#include <utility>

namespace {

// 1 つの出発区画からの最短経路の木。
struct ShortestPathTree {
    std::vector<double> dist;
    std::vector<int> parentEdge;  // 根へ向かう 1 本目の辺。根と未到達の区画は -1
    std::vector<int> parentNode;  // その辺の向こう側の区画
    std::vector<int> order;       // 距離が確定した順の区画の一覧（根が先頭）
};

// ダイクストラ法。同じ距離の候補は区画の番号が小さいほうを先に確定させ、
// 距離が真に小さくなるときだけ更新するので、同じ入力なら必ず同じ木になる。
void dijkstra(const ZoneGraph& graph, const std::vector<double>& cost, int source, ShortestPathTree& tree) {
    const double inf = std::numeric_limits<double>::infinity();
    std::size_t n = graph.adjacency.size();
    tree.dist.assign(n, inf);
    tree.parentEdge.assign(n, -1);
    tree.parentNode.assign(n, -1);
    tree.order.clear();

    using Item = std::pair<double, int>;  // (距離, 区画)
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> queue;
    tree.dist[source] = 0.0;
    queue.push({0.0, source});
    while (!queue.empty()) {
        auto [d, u] = queue.top();
        queue.pop();
        if (d > tree.dist[u]) continue;  // すでにより短い距離で確定した古い候補
        tree.order.push_back(u);
        for (const ZoneGraph::Link& link : graph.adjacency[u]) {
            double nd = d + cost[link.edge];
            if (nd < tree.dist[link.to]) {
                tree.dist[link.to] = nd;
                tree.parentEdge[link.to] = link.edge;
                tree.parentNode[link.to] = u;
                queue.push({nd, link.to});
            }
        }
    }
}

}  // namespace

double edgeCost(const ZoneGraph::Edge& e, double flow, double meanFlow, const FlowParams& params) {
    double construction = 1.0 + params.kappa * e.relDensity;
    double sharing = meanFlow > 0.0 ? std::pow(1.0 + flow / meanFlow, -params.gamma) : 1.0;
    return e.lengthKm * construction * sharing;
}

FlowResult assignFlows(const ZoneGrid& zones, const ZoneGraph& graph, const DemandModel& demand,
                       const FlowParams& params) {
    std::size_t edgeCount = graph.edges.size();
    int zoneCount = zones.count();

    FlowResult result;
    result.flow.assign(edgeCount, 0.0);
    std::vector<double> cost(edgeCount);
    std::vector<double> newFlow(edgeCount);
    std::vector<double> subtree(zoneCount);
    ShortestPathTree tree;

    for (int iter = 0; iter < params.maxIterations; ++iter) {
        // 1. 今の流量からコストを計算する。
        double meanFlow = std::accumulate(result.flow.begin(), result.flow.end(), 0.0) / edgeCount;
        for (std::size_t e = 0; e < edgeCount; ++e) {
            cost[e] = edgeCost(graph.edges[e], result.flow[e], meanFlow, params);
        }

        // 2. すべての需要を最短経路に流す。
        std::fill(newFlow.begin(), newFlow.end(), 0.0);
        for (int origin = 0; origin < zoneCount; ++origin) {
            if (zones.population[origin] <= 0.0) continue;
            dijkstra(graph, cost, origin, tree);

            // 木の末端から根へ向かって、「その区画より先にある到着区画への需要の合計」を積み上げる。
            // 区画 v の合計を、v から親へ向かう辺に 1 回だけ足せば、経路を 1 本ずつたどらずに済む。
            for (int v = 0; v < zoneCount; ++v) subtree[v] = demand(origin, v);
            for (auto it = tree.order.rbegin(); it != tree.order.rend(); ++it) {
                int v = *it;
                if (v == origin || subtree[v] == 0.0) continue;
                newFlow[tree.parentEdge[v]] += subtree[v];
                subtree[tree.parentNode[v]] += subtree[v];
            }
        }

        // 3. 流量を更新し、変化の割合を記録する。
        double diff = 0.0;
        double total = 0.0;
        for (std::size_t e = 0; e < edgeCount; ++e) {
            diff += std::abs(newFlow[e] - result.flow[e]);
            total += result.flow[e];
        }
        double change = total > 0.0 ? diff / total : 1.0;
        if (iter == 0) {
            result.flow = newFlow;
        } else {
            for (std::size_t e = 0; e < edgeCount; ++e) {
                result.flow[e] = (1.0 - params.lambda) * result.flow[e] + params.lambda * newFlow[e];
            }
        }
        result.history.push_back(result.flow);
        result.changes.push_back(change);
        std::printf("  flow iteration %2d: change %.4f\n", iter + 1, change);

        if (iter > 0 && change < params.tolerance) break;
    }
    return result;
}
