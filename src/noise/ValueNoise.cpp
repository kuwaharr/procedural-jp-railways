#include "noise/ValueNoise.h"

#include <cmath>

namespace {

// 32 ビット整数のハッシュ（ビットをよく混ぜる定番の手順）。
std::uint32_t hash32(std::uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

// 3 次のスムーズステップ。補間の重みを 0 と 1 の付近でなだらかにし、格子の継ぎ目を目立たなくする。
double smooth(double t) {
    return t * t * (3.0 - 2.0 * t);
}

double lerp(double a, double b, double t) {
    return a + (b - a) * t;
}

}  // namespace

double ValueNoise::latticeValue(std::int32_t ix, std::int32_t iy) const {
    // x, y, シードを順にハッシュに混ぜ込む。
    std::uint32_t h = hash32(static_cast<std::uint32_t>(ix) ^ hash32(static_cast<std::uint32_t>(iy) ^ hash32(seed_)));
    // 上位 24 ビットを [0, 1) の実数にしてから [-1, 1) に写す。
    return (h >> 8) * (1.0 / 16777216.0) * 2.0 - 1.0;
}

double ValueNoise::sample(double x, double y) const {
    double fx = std::floor(x);
    double fy = std::floor(y);
    auto ix = static_cast<std::int32_t>(fx);
    auto iy = static_cast<std::int32_t>(fy);
    double tx = smooth(x - fx);
    double ty = smooth(y - fy);

    // 周囲 4 つの格子点の値を双線形に補間する。
    double v00 = latticeValue(ix, iy);
    double v10 = latticeValue(ix + 1, iy);
    double v01 = latticeValue(ix, iy + 1);
    double v11 = latticeValue(ix + 1, iy + 1);
    return lerp(lerp(v00, v10, tx), lerp(v01, v11, tx), ty);
}

double ValueNoise::fbm(double x, double y, int octaves, double lacunarity, double gain) const {
    double sum = 0.0;
    double amplitude = 1.0;
    double frequency = 1.0;
    double amplitudeSum = 0.0;
    for (int i = 0; i < octaves; ++i) {
        // オクターブごとに座標を少しずらし、格子点が重なって模様が揃うのを避ける。
        double offset = 17.31 * i;
        sum += amplitude * sample(x * frequency + offset, y * frequency + offset);
        amplitudeSum += amplitude;
        amplitude *= gain;
        frequency *= lacunarity;
    }
    return sum / amplitudeSum;
}
