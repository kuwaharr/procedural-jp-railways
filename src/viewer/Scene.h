#pragma once
#include <cstdint>
#include <vector>

#include "viewer/Mesh.h"
#include "viewer/NetworkData.h"

// 線路網のデータから、描く形（三角形）を作る。座標は地図の km をそのまま使い、z を上にする。
//   地面: 地図全体を覆う平らな長方形。人口密度はテクスチャで色を付ける。
//   線路: 区間ごとに、滑らかな折れ線に沿った帯。路線の色で、環状線は太くする。
//   駅: 白い箱。乗換駅、終点、途中の駅の順に小さくする。
// 見やすさのため、線路の幅と駅の大きさは実物より大きくしている。

// 地面の長方形。テクスチャ座標は地図の左下が (0, 0)、右上が (1, 1)。
MeshData buildGround(const NetworkData& data);

// 人口密度を対数で明るさに直した灰色の画像（RGB、1 セル 1 画素、一番下の行から）。
std::vector<std::uint8_t> buildPopulationImage(const NetworkData& data);

MeshData buildTracks(const NetworkData& data);
MeshData buildStations(const NetworkData& data);
