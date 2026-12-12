#pragma once
#include <string>

#include "network/LineExtraction.h"
#include "network/Smoothing.h"
#include "network/Stations.h"
#include "population/PopulationGrid.h"

// 生成した鉄道網を、3D ビューアに渡すためのテキストファイルに書き出す。
// 1 行に 1 つの記録。先頭の語が記録の種類。# から行末まではコメント。座標の単位は km、原点は地図の左下。
//
//   version 1
//   grid W H CELL_KM                    人口グリッドの大きさ
//   density J V0 V1 ... V(W-1)          人口密度 [人/km²] の J 行目（J = 0 が一番下）。H 行続く
//   node ID X Y KIND                    区間の端の頂点。KIND は junction（分岐点）か end（それ以外の端）
//   track ID NODE_A NODE_B N X0 Y0 ... X(N-1) Y(N-1)
//                                       区間。NODE_A から NODE_B へ向かう滑らかな折れ線（N 点）
//   line ID open|closed R G B N T0 ... T(N-1)
//                                       路線。色（0〜1）と、通る区間の番号を通る順に
//   station ID X Y KIND NODE TRACK OFFSET_KM N L0 ... L(N-1)
//                                       駅。KIND は interchange / terminal / intermediate。
//                                       NODE は分岐点か終点の駅の頂点（無ければ -1）、TRACK と OFFSET_KM は
//                                       途中の駅が乗る区間とその始点からの道のり（無ければ -1 と 0）。最後に通る路線
//
// 番号はどれも 0 から始まり、ファイルの中での登場順。成功したら true を返す。
bool writeNetworkFile(const std::string& path, const PopulationGrid& grid, const LineResult& lines,
                      const SmoothResult& smooth, const StationResult& stations);
