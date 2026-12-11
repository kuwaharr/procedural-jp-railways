#include "network/ZoneGrid.h"

#include <algorithm>
#include <cmath>
#include <numbers>

ZoneGrid aggregateZones(const PopulationGrid& grid, double zoneSizeKm) {
    // 1 区画に何セル並べるか。
    int factor = std::max(1, static_cast<int>(std::lround(zoneSizeKm / grid.cellSizeKm)));

    ZoneGrid zones;
    zones.width = grid.width / factor;
    zones.height = grid.height / factor;
    zones.zoneSizeKm = factor * grid.cellSizeKm;
    zones.population.assign(zones.count(), 0.0);
    zones.relDensity.assign(zones.count(), 0.0);

    // 区画に含まれるセルの人口（密度 × 面積）を足し合わせる。
    double cellArea = grid.cellAreaKm2();
    for (int zj = 0; zj < zones.height; ++zj) {
        for (int zi = 0; zi < zones.width; ++zi) {
            double sum = 0.0;
            for (int j = zj * factor; j < (zj + 1) * factor; ++j) {
                for (int i = zi * factor; i < (zi + 1) * factor; ++i) {
                    sum += grid.at(i, j) * cellArea;
                }
            }
            zones.population[zones.index(zi, zj)] = sum;
        }
    }

    // 区画の面積はすべて同じなので、平均密度の比は人口の比と同じになる。
    double maxPop = std::ranges::max(zones.population);
    if (maxPop > 0.0) {
        for (int k = 0; k < zones.count(); ++k) zones.relDensity[k] = zones.population[k] / maxPop;
    }
    return zones;
}

ZoneGraph buildZoneGraph(const ZoneGrid& zones) {
    ZoneGraph graph;
    auto addNode = [&](double x, double y, int zone, double relDensity) {
        graph.nodes.push_back({.x = x, .y = y, .zone = zone, .relDensity = relDensity});
        graph.adjacency.emplace_back();
        return graph.nodeCount() - 1;
    };
    auto addEdge = [&](int a, int b, double lengthKm) {
        double relDensity = 0.5 * (graph.nodes[a].relDensity + graph.nodes[b].relDensity);
        int id = static_cast<int>(graph.edges.size());
        graph.edges.push_back({.a = a, .b = b, .lengthKm = lengthKm, .relDensity = relDensity});
        graph.adjacency[a].push_back({.to = b, .edge = id});
        graph.adjacency[b].push_back({.to = a, .edge = id});
    };

    // 区画の中心。頂点の番号を区画の番号とそろえるため、区画の番号順に作る。
    for (int k = 0; k < zones.count(); ++k) addNode(zones.centerX(k), zones.centerY(k), k, zones.relDensity[k]);

    // 上下左右: 各区画から右と上にだけ辺を張る（左と下は隣の区画から張られる）。
    for (int j = 0; j < zones.height; ++j) {
        for (int i = 0; i < zones.width; ++i) {
            if (i + 1 < zones.width) addEdge(zones.index(i, j), zones.index(i + 1, j), zones.zoneSizeKm);
            if (j + 1 < zones.height) addEdge(zones.index(i, j), zones.index(i, j + 1), zones.zoneSizeKm);
        }
    }

    // 斜め: 4 区画 (i, j), (i + 1, j), (i, j + 1), (i + 1, j + 1) が接する角に頂点を置き、
    // 4 つの区画の中心と結ぶ。
    const double halfDiagonalKm = std::numbers::sqrt2 / 2.0 * zones.zoneSizeKm;
    for (int j = 0; j + 1 < zones.height; ++j) {
        for (int i = 0; i + 1 < zones.width; ++i) {
            const int around[4] = {zones.index(i, j), zones.index(i + 1, j), zones.index(i, j + 1),
                                   zones.index(i + 1, j + 1)};
            double relDensity = 0.0;
            for (int z : around) relDensity += 0.25 * zones.relDensity[z];
            int corner = addNode((i + 1) * zones.zoneSizeKm, (j + 1) * zones.zoneSizeKm, -1, relDensity);
            for (int z : around) addEdge(z, corner, halfDiagonalKm);
        }
    }
    return graph;
}
