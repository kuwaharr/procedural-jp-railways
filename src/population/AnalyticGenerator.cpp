#include "population/AnalyticGenerator.h"

#include <cmath>
#include <numbers>
#include <random>

#include "noise/ValueNoise.h"

namespace {

using std::numbers::pi;

double uniform(std::mt19937 &rng, double lo, double hi) { return std::uniform_real_distribution<double>(lo, hi)(rng); }

// 都心と副都心の配置を決める。
std::vector<Center> placeCenters(const AnalyticParams &p, std::mt19937 &rng) {
    std::vector<Center> centers;

    // 都心: 範囲の中央付近。副都心の距離などは km で与えるので、範囲の大きさに合わせて伸び縮みしない。
    double maxOffsetX = p.widthKm * p.mainOffsetFraction;
    double maxOffsetY = p.heightKm * p.mainOffsetFraction;
    // 波かっこの中の初期化は書いた順に評価されるので、乱数を引く順番は x, y の順で決まる。
    Center main{
        .x = p.widthKm * 0.5 + uniform(rng, -maxOffsetX, maxOffsetX),
        .y = p.heightKm * 0.5 + uniform(rng, -maxOffsetY, maxOffsetY),
        .weight = 1.0,
        .decayKm = p.mainDecayKm,
    };
    centers.push_back(main);

    // 副都心: 都心の周りに、角度をおおむね等間隔にばらして置く。
    // 完全にランダムな角度だと片側に固まることがあるため、等間隔の角度に揺らぎを足す。
    int n = p.subcenterCount;
    double startAngle = uniform(rng, 0.0, 2.0 * pi);
    for (int k = 0; k < n; ++k) {
        double angle = startAngle + 2.0 * pi * k / n + uniform(rng, -0.4, 0.4) * (2.0 * pi / n);
        double dist = uniform(rng, p.subDistanceMinKm, p.subDistanceMaxKm);
        centers.push_back({
            .x = main.x + dist * std::cos(angle),
            .y = main.y + dist * std::sin(angle),
            .weight = uniform(rng, p.subWeightMin, p.subWeightMax),
            .decayKm = uniform(rng, p.subDecayMinKm, p.subDecayMaxKm),
        });
    }
    return centers;
}

} // namespace

AnalyticResult generateAnalytic(const AnalyticParams &p, std::uint32_t seed) {
    std::mt19937 rng(seed);
    AnalyticResult result;
    result.centers = placeCenters(p, rng);

    // ノイズには中心の配置と別系統のシードを使う。
    ValueNoise noise(seed ^ 0x9e3779b9U);

    int cellsX = static_cast<int>(std::lround(p.widthKm / p.cellSizeKm));
    int cellsY = static_cast<int>(std::lround(p.heightKm / p.cellSizeKm));
    PopulationGrid grid(cellsX, cellsY, p.cellSizeKm);

    // 1. 各セルの中心で関数を評価する（この時点では相対値）。
    for (int j = 0; j < grid.height; ++j) {
        for (int i = 0; i < grid.width; ++i) {
            double x = grid.cellCenterX(i);
            double y = grid.cellCenterY(j);

            double base = 0.0;
            for (const Center &c : result.centers) {
                double r = std::hypot(x - c.x, y - c.y);
                base += c.weight * std::exp(-r / c.decayKm);
            }

            double n = noise.fbm(x / p.noiseWavelengthKm, y / p.noiseWavelengthKm, p.noiseOctaves);
            double modulation = std::max(0.0, 1.0 + p.noiseAmplitude * n);

            grid.at(i, j) = static_cast<float>(base * modulation);
        }
    }

    // 2. 総人口が totalPopulation になるように定数倍する。
    double current = grid.totalPopulation();
    if (current > 0.0) {
        float scale = static_cast<float>(p.totalPopulation / current);
        for (float &d : grid.density)
            d *= scale;
    }

    result.grid = std::move(grid);
    return result;
}
