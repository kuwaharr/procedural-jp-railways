#pragma once
#include <string>

#include "population/PopulationGrid.h"

// 人口グリッドを ESRI ASCII Grid（.asc）として読み書きする。
//
//   ncols        W
//   nrows        H
//   xllcorner    X      （xllcenter でもよい）
//   yllcorner    Y      （yllcenter でもよい）
//   cellsize     C      セルの一辺 [m]
//   NODATA_value N      （省略できる。省略したら -9999）
//   V V V ...           セルの人口 [人]。1 行目が一番北の行で、各行は西から東の順。H 行続く
//
// このプログラムでの決まり:
//   - 値はセルの人口（人）。読み込むときにセルの面積で割り、密度（人/km²）にする。
//   - 座標の単位はメートル。cellsize は 1000 m を割り切れる値（100、250、500、1000 など）でなければならない。
//   - 地球上の位置（xllcorner など）は使わない。左下の角を原点 (0, 0) とする。
//   - NODATA_value のセルは 0 人とする。
//   - キーの大文字・小文字は区別しない。

// ファイルを読み込み、grid に書き込む。形式の誤りや決まりに合わない値があれば false を返し、error に理由を入れる。
bool readAsciiGrid(const std::string& path, PopulationGrid& grid, std::string& error);

// grid を書き出す。xllcorner と yllcorner は 0 とする。成功したら true を返す。
bool writeAsciiGrid(const std::string& path, const PopulationGrid& grid);
