#pragma once
#include <cstdint>
#include <vector>

#include "population/PopulationGrid.h"

// 解析的な関数で人口密度を作り、グリッドに焼き込む生成器。
//
// 密度のモデル:
//   base(p)    = Σ_k  w_k * exp(-|p - c_k| / L_k)          （都心・副都心ごとの指数減衰の山の和。Clark の指数モデル）
//   density(p) = peak * base(p) * max(0, 1 + a * fbm(p / λ))  （ノイズで揺らす）
// 最後に、グリッド全体の人口が totalPopulation になるよう定数倍して正規化する。

// 都心または副都心 1 つ分。
struct Center {
    double x = 0.0;       // 位置 [km]
    double y = 0.0;
    double weight = 1.0;  // 山の高さ（都心を 1 とした相対値）
    double decayKm = 1.0; // 減衰の距離 L [km]。この距離で密度が 1/e になる
};

// 生成のパラメータ。既定値はここにあり、人口の設定ファイル（io/Settings）で一部を上書きできる。
struct AnalyticParams {
    // グリッド。範囲は 1 km の整数倍、セルの一辺は 1 km を割り切れる値にする（設定ファイルの読み込みで確かめる）。
    double widthKm = 40.0;    // 範囲の幅（x 方向）[km]
    double heightKm = 40.0;   // 範囲の高さ（y 方向）[km]
    double cellSizeKm = 0.1;  // セルの一辺 [km]

    // 総人口 [人]
    double totalPopulation = 4'000'000.0;

    // 都心
    double mainDecayKm = 5.0;          // 都心の減衰の距離 [km]
    double mainOffsetFraction = 0.1;   // 都心の位置を範囲の中央から最大でどれだけずらすか（x は幅、y は高さに対する割合）

    // 副都心
    int subcenterCount = 6;
    double subDistanceMinKm = 4.0;     // 都心からの距離の範囲 [km]
    double subDistanceMaxKm = 15.0;
    double subWeightMin = 0.2;         // 山の高さの範囲（都心 = 1）
    double subWeightMax = 0.5;
    double subDecayMinKm = 1.5;        // 減衰の距離の範囲 [km]
    double subDecayMaxKm = 3.0;

    // ノイズ
    double noiseAmplitude = 0.35;      // a: 密度を何割まで揺らすか
    double noiseWavelengthKm = 6.0;    // λ: 最も大きい模様の大きさ [km]
    int noiseOctaves = 4;
};

// 生成結果。グリッドに加えて、確認用に中心の一覧も返す。
struct AnalyticResult {
    PopulationGrid grid;
    std::vector<Center> centers;  // [0] が都心
};

// seed から中心の位置などを決めて生成する。
AnalyticResult generateAnalytic(const AnalyticParams& params, std::uint32_t seed);
