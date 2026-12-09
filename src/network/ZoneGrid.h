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

// 区画の中心を頂点とし、上下左右と斜めの隣（8 近傍）を辺で結んだ無向グラフ。
struct ZoneGraph {
    struct Edge {
        int a = 0;               // 端の区画の番号
        int b = 0;
        double lengthKm = 0.0;   // 区画の中心どうしの距離（1 区画分、または斜めで √2 区画分）
        double relDensity = 0.0; // 両端の区画の相対密度の平均
    };
    struct Link {
        int to = 0;    // 隣の区画の番号
        int edge = 0;  // その辺の番号
    };

    std::vector<Edge> edges;
    std::vector<std::vector<Link>> adjacency;  // 区画ごとの隣と辺の一覧
};

// 人口グリッドを zoneSizeKm 四方の区画にまとめる。
// zoneSizeKm はセルの大きさの整数倍に丸める。端で余ったセルは使わない。
ZoneGrid aggregateZones(const PopulationGrid& grid, double zoneSizeKm);

// 区画の 8 近傍グラフを作る。
ZoneGraph buildZoneGraph(const ZoneGrid& zones);
