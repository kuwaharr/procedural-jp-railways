#include "network/Demand.h"

#include <algorithm>
#include <cmath>
#include <functional>

DemandModel::DemandModel(const ZoneGrid& zones, const DemandParams& params) : zones_(zones) {
    decay_.assign(static_cast<std::size_t>(zones.width) * zones.height, 0.0);
    double cutoffKm = params.cutoffFactor * params.distanceScaleKm;
    for (int dj = 0; dj < zones.height; ++dj) {
        for (int di = 0; di < zones.width; ++di) {
            double d = std::hypot(di, dj) * zones.zoneSizeKm;
            if (d <= cutoffKm) decay_[dj * zones.width + di] = std::exp(-d / params.distanceScaleKm);
        }
    }

    // s = 1 のときの需要の合計を求め、合計が tripsPerPerson × 総人口 になるように s を決める。
    double rawTotal = 0.0;
    for (int i = 0; i < zones.count(); ++i) {
        for (int j = 0; j < zones.count(); ++j) rawTotal += (*this)(i, j);
    }
    double totalPopulation = std::ranges::fold_left(zones.population, 0.0, std::plus{});
    scale_ = rawTotal > 0.0 ? params.tripsPerPerson * totalPopulation / rawTotal : 0.0;
}

std::vector<double> DemandModel::totalPerZone() const {
    int n = zones_.count();
    std::vector<double> total(n, 0.0);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            double t = (*this)(i, j);
            total[i] += t;  // i から出る
            total[j] += t;  // j に着く
        }
    }
    return total;
}
