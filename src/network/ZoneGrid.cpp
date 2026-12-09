#include "network/ZoneGrid.h"

#include <algorithm>
#include <cmath>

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
    double maxPop = *std::max_element(zones.population.begin(), zones.population.end());
    if (maxPop > 0.0) {
        for (int k = 0; k < zones.count(); ++k) zones.relDensity[k] = zones.population[k] / maxPop;
    }
    return zones;
}

ZoneGraph buildZoneGraph(const ZoneGrid& zones) {
    ZoneGraph graph;
    graph.adjacency.resize(zones.count());

    // 各区画から「右、上、右上、左上」の 4 方向にだけ辺を張る。
    // 残りの 4 方向は隣の区画から張られるので、これで 8 近傍の辺がちょうど 1 本ずつできる。
    const int offsets[4][2] = {{1, 0}, {0, 1}, {1, 1}, {-1, 1}};
    for (int j = 0; j < zones.height; ++j) {
        for (int i = 0; i < zones.width; ++i) {
            for (const auto& o : offsets) {
                int ni = i + o[0];
                int nj = j + o[1];
                if (ni < 0 || ni >= zones.width || nj < 0 || nj >= zones.height) continue;

                ZoneGraph::Edge e;
                e.a = zones.index(i, j);
                e.b = zones.index(ni, nj);
                e.lengthKm = std::hypot(o[0], o[1]) * zones.zoneSizeKm;
                e.relDensity = 0.5 * (zones.relDensity[e.a] + zones.relDensity[e.b]);

                int id = static_cast<int>(graph.edges.size());
                graph.edges.push_back(e);
                graph.adjacency[e.a].push_back({e.b, id});
                graph.adjacency[e.b].push_back({e.a, id});
            }
        }
    }
    return graph;
}
