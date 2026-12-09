#pragma once
#include <string>
#include <vector>

#include "network/LineExtraction.h"
#include "network/TrackSelection.h"
#include "network/ZoneGrid.h"
#include "population/PopulationGrid.h"

// 鉄道網の各段階を確認するための画像を書き出す。
// どの画像も、人口密度を灰色で下に敷き、その上に各段階の結果を重ねて描く。
// 画像の上が北（y の大きい側）。成功したら true を返す。

// 段階 0: 区画ごとの人口。
bool writeZonesPng(const PopulationGrid& grid, const ZoneGrid& zones, const std::string& path);

// 段階 1: 区画ごとの需要の合計（出る需要 + 着く需要）。
bool writeDemandPng(const PopulationGrid& grid, const ZoneGrid& zones, const std::vector<double>& totalDemand,
                    const std::string& path);

// 段階 2: 辺ごとの流量。線の太さと色で表す。
bool writeFlowPng(const PopulationGrid& grid, const ZoneGrid& zones, const ZoneGraph& graph,
                  const std::vector<double>& flow, const std::string& path);

// 段階 3: 選ばれた線路。消した辺も扱いごとに色を変えて薄く描く。
bool writeTrackPng(const PopulationGrid& grid, const ZoneGrid& zones, const ZoneGraph& graph,
                   const std::vector<double>& flow, const TrackResult& track, const std::string& path);

// 段階 4: 路線ごとに色を変えて描く。閉じた路線は太く、消した短い路線は灰色で細く描く。
// 分岐点は白い点、斜めの交差に足した頂点は水色の丸で示す。
bool writeLinesPng(const PopulationGrid& grid, const LineResult& lines, const std::string& path);
