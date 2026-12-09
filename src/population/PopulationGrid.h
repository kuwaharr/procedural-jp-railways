#pragma once
#include <cstddef>
#include <vector>

// 人口密度を焼き込んだ 2D グリッド。後の段階（駅配置など）はこれだけを見る。
// 座標系: 原点 (0, 0) はグリッドの左下隅、x は右向き、y は上向き、単位は km。
// セル (i, j) は x 方向 i 番目、y 方向 j 番目で、中心は ((i + 0.5) * cellSizeKm, (j + 0.5) * cellSizeKm)。
struct PopulationGrid {
    int width = 0;              // x 方向のセル数
    int height = 0;             // y 方向のセル数
    double cellSizeKm = 0.0;    // 1 セルの一辺の長さ [km]
    std::vector<float> density; // 人口密度 [人/km²]。インデックスは j * width + i

    PopulationGrid() = default;
    PopulationGrid(int w, int h, double cellKm)
        : width(w), height(h), cellSizeKm(cellKm), density(static_cast<std::size_t>(w) * h, 0.0f) {}

    float& at(int i, int j) { return density[static_cast<std::size_t>(j) * width + i]; }
    float at(int i, int j) const { return density[static_cast<std::size_t>(j) * width + i]; }

    double cellCenterX(int i) const { return (i + 0.5) * cellSizeKm; }
    double cellCenterY(int j) const { return (j + 0.5) * cellSizeKm; }
    double cellAreaKm2() const { return cellSizeKm * cellSizeKm; }

    // セルの人口 = 密度 × 面積 の総和。
    double totalPopulation() const {
        double sum = 0.0;
        for (float d : density) sum += d;
        return sum * cellAreaKm2();
    }
};
