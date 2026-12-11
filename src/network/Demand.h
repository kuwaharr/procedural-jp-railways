#pragma once
#include <cstdlib>
#include <vector>

#include "network/ZoneGrid.h"

// 段階 1: 区画間の移動需要（重力モデル）。
//
//   T_ij = s * P_i * P_j * exp(-d_ij / D)
//
// P は区画の人口、d_ij は区画の中心どうしの直線距離、D は移動距離の尺度 [km]。
// 係数 s は、需要の合計 Σ T_ij が「1 人が 1 日に鉄道で移動する回数 × 総人口」になるように決める。
// こうすると需要の単位は「1 日の移動の回数」[回/日] になり、人口を k 倍すると需要も k 倍になる。
// どの組の需要が多いかという比は、s によらない。

struct DemandParams {
    double distanceScaleKm = 12.0; // D: 移動距離の尺度 [km]（ユーザーの入力）
    double cutoffFactor = 6.0;     // 距離が D のこの倍数を超える組は需要 0 とみなす（exp(-6) ≈ 0.25%）
    double tripsPerPerson = 1.0;   // 1 人が 1 日に鉄道で移動する回数（固定の定数）
};

// 需要を毎回 exp で計算しないための表。距離は区画の番号の差 (di, dj) だけで決まるので、
// exp(-d / D) を差ごとに前もって計算しておく。
class DemandModel {
public:
    DemandModel(const ZoneGrid& zones, const DemandParams& params);

    // 区画 i から j への需要 T_ij。i == j のときは 0。
    double operator()(int i, int j) const {
        if (i == j) return 0.0;
        int di = std::abs(zones_.col(i) - zones_.col(j));
        int dj = std::abs(zones_.row(i) - zones_.row(j));
        return scale_ * zones_.population[i] * zones_.population[j] * decay_[dj * zones_.width + di];
    }

    // 区画ごとの需要の合計（その区画から出る需要 + その区画に着く需要）[回/日]。確認用。
    std::vector<double> totalPerZone() const;

private:
    const ZoneGrid& zones_;
    std::vector<double> decay_;  // 差 (di, dj) に対する exp(-d / D)。カットオフより遠ければ 0
    double scale_ = 1.0;         // 係数 s
};
