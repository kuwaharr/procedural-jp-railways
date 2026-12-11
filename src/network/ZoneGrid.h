#pragma once
#include <utility>
#include <vector>

#include "population/PopulationGrid.h"

// 段階 0: 人口グリッドを粗い区画にまとめたものと、区画をつなぐグラフ。
// 座標系は PopulationGrid と同じ（原点は左下、単位は km）。

// 区画の格子。区画 (i, j) の番号は j * width + i。
struct ZoneGrid {
    int width = 0;
    int height = 0;
    double zoneSizeKm = 0.0;
    std::vector<double> population;  // 区画の人口 [人]
    std::vector<double> relDensity;  // 区画の平均密度を、最も密な区画の平均密度で割った値（0〜1）

    int count() const { return width * height; }
    int index(int i, int j) const { return j * width + i; }
    int col(int k) const { return k % width; }
    int row(int k) const { return k / width; }
    double centerX(int k) const { return (col(k) + 0.5) * zoneSizeKm; }
    double centerY(int k) const { return (row(k) + 0.5) * zoneSizeKm; }
};

// 移動と線路の候補を表す無向グラフ。頂点は 2 種類ある。
//   - 区画の中心: 頂点の番号 0 〜 区画数 - 1 は、そのまま区画の番号と同じ。
//   - 角: 4 区画が接する点（区画の格子の内側の交点）。番号は区画数以降。人口はなく、通過するだけ。
// 辺は、上下左右の隣の区画の中心どうしと、区画の中心とその四隅の角を結ぶ。
// 斜めの移動は「区画の中心 → 角 → 斜めの隣の区画の中心」と 2 本の辺を通る。こうしておくと、
// 2 本の斜めの線が交わる所は必ず角の頂点になり、流れの段階からそこで乗り換えられる。
struct ZoneGraph {
    struct Node {
        double x = 0.0;           // 位置 [km]
        double y = 0.0;
        int zone = -1;            // 区画の中心ならその区画の番号、角なら -1
        double relDensity = 0.0;  // 区画の中心ならその区画の相対密度、角なら周りの 4 区画の平均
    };
    struct Edge {
        int a = 0;               // 端の頂点の番号
        int b = 0;
        double lengthKm = 0.0;   // 頂点どうしの距離（上下左右なら 1 区画分、中心と角なら √2/2 区画分）
        double relDensity = 0.0; // 両端の頂点の相対密度の平均
    };
    struct Link {
        int to = 0;    // 隣の頂点の番号
        int edge = 0;  // その辺の番号
    };

    std::vector<Node> nodes;
    std::vector<Edge> edges;
    std::vector<std::vector<Link>> adjacency;  // 頂点ごとの隣と辺の一覧

    int nodeCount() const { return static_cast<int>(nodes.size()); }
};

// 人口グリッドを zoneSizeKm 四方の区画にまとめる。
// zoneSizeKm はセルの大きさの整数倍に丸める。端で余ったセルは使わない。
ZoneGrid aggregateZones(const PopulationGrid& grid, double zoneSizeKm);

// 区画の中心と角を頂点とするグラフを作る。
ZoneGraph buildZoneGraph(const ZoneGrid& zones);
