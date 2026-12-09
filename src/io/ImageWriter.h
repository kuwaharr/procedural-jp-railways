#pragma once
#include <string>

#include "population/PopulationGrid.h"

// 人口密度グリッドを色付きの PNG として書き出す。
// 密度は桁が大きく変わるので対数スケールで色に割り当てる。
// 画像の上が y の大きい側（北）になるよう、行を上下反転して書く。
// 成功したら true を返す。
bool writeDensityPng(const PopulationGrid& grid, const std::string& path);
