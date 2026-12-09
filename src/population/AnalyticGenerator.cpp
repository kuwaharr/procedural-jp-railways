#include "population/AnalyticGenerator.h"

#include <cmath>
#include <random>

#include "noise/ValueNoise.h"

namespace {

constexpr double kPi = 3.14159265358979323846;

double uniform(std::mt19937 &rng, double lo, double hi) { return std::uniform_real_distribution<double>(lo, hi)(rng); }

// 都心と副都心の配置を決める。
std::vector<Center> placeCenters(const AnalyticParams &p, std::mt19937 &rng) {
    std::vector<Center> centers;

    // 都心: 範囲の中央付近。
    double mid = p.extentKm * 0.5;
    double maxOffset = p.extentKm * p.mainOffsetFraction;
    Center main;
    main.x = mid + uniform(rng, -maxOffset, maxOffset);
    main.y = mid + uniform(rng, -maxOffset, maxOffset);
    main.weight = 1.0;
    main.decayKm = p.mainDecayKm;
    centers.push_back(main);

    // 副都心: 都心の周りに、角度をおおむね等間隔にばらして置く。
    // 完全にランダムな角度だと片側に固まることがあるため、等間隔の角度に揺らぎを足す。
    int n = p.subcenterCount;
    double startAngle = uniform(rng, 0.0, 2.0 * kPi);
    for (int k = 0; k < n; ++k) {
        double angle = startAngle + 2.0 * kPi * k / n + uniform(rng, -0.4, 0.4) * (2.0 * kPi / n);
        double dist = uniform(rng, p.subDistanceMinKm, p.subDistanceMaxKm);
        Center c;
        c.x = main.x + dist * std::cos(angle);
        c.y = main.y + dist * std::sin(angle);
        c.weight = uniform(rng, p.subWeightMin, p.subWeightMax);
        c.decayKm = uniform(rng, p.subDecayMinKm, p.subDecayMaxKm);
        centers.push_back(c);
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

    int cells = static_cast<int>(std::lround(p.extentKm / p.cellSizeKm));
    PopulationGrid grid(cells, cells, p.cellSizeKm);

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

AnalyticParams varyParams(const AnalyticParams &base, std::uint32_t seed) {
    // 中心の配置とは別の乱数列にするため、シードをずらす。
    std::mt19937 rng(seed ^ 0x85ebca6bU);
    AnalyticParams p = base;
    p.subcenterCount = std::uniform_int_distribution<int>(3, 9)(rng);
    p.mainDecayKm = uniform(rng, 3.5, 7.0);
    p.subWeightMax = uniform(rng, 0.3, 0.6);
    p.subWeightMin = p.subWeightMax * 0.4;
    p.noiseAmplitude = uniform(rng, 0.2, 0.5);
    p.noiseWavelengthKm = uniform(rng, 4.0, 10.0);
    return p;
}
