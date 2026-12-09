#pragma once
#include <cstdint>

// 2D の値ノイズ（value noise）と、それを重ねたフラクタルノイズ（fBm）。
// 整数格子点ごとにハッシュで乱数値を決め、その間を滑らかに補間する。
class ValueNoise {
public:
    explicit ValueNoise(std::uint32_t seed) : seed_(seed) {}

    // 1 オクターブ分のノイズ。値はおよそ [-1, 1]。周期 1 の格子上で定義される。
    double sample(double x, double y) const;

    // fBm: 周波数を lacunarity 倍、振幅を gain 倍しながら octaves 回重ねる。
    // 振幅の合計で割るので、値はおよそ [-1, 1] に収まる。
    double fbm(double x, double y, int octaves, double lacunarity = 2.0, double gain = 0.5) const;

private:
    // 格子点 (ix, iy) に対する [-1, 1] の擬似乱数値。
    double latticeValue(std::int32_t ix, std::int32_t iy) const;

    std::uint32_t seed_;
};
