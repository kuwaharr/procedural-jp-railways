#pragma once
#include <vector>

#include "network/LineExtraction.h"
#include "network/Smoothing.h"
#include "population/PopulationGrid.h"

// 段階 6: 駅を置く。
//   1. 分岐点（乗換駅）と、開いた路線の端（終点）には必ず駅を置く。
//   2. 滑らかにした線路の上に、一定の間隔で駅の候補点を並べる。
//   3. 各候補について、徒歩圏（半径 walkRadiusKm）にいて、まだどの駅の徒歩圏にも入っていない人口を数える。
//      それが最も多い候補に駅を置き、その徒歩圏の人口を「含まれた」とする。
//   4. 最も多い候補の人口が σ を下回るまで 3 をくり返す。
// 駅間隔は指定しない。密集地では徒歩圏が重なっても新しい人口が十分あるので駅が近くなり、郊外では離れる。
// 人口は元の 100 m の人口グリッドで数える。

struct StationParams {
    double sigma = 5000.0;            // σ: 駅の設置基準（ユーザーの入力）。徒歩圏の新しい人口がこれ以上なら駅を置く [人]
    double walkRadiusKm = 0.8;        // 徒歩圏の半径（固定の定数）
    double candidateSpacingKm = 0.1;  // 候補点の間隔（固定の定数）
};

enum class StationKind {
    Interchange,   // 分岐点の駅（乗換駅）
    Terminal,      // 開いた路線の端の駅（分岐点でないもの）
    Intermediate,  // 人口で置いた途中の駅
};

struct Station {
    double x = 0.0;  // 位置 [km]（滑らかにした後の座標）
    double y = 0.0;
    StationKind kind = StationKind::Intermediate;
    int node = -1;          // 線路グラフの頂点（分岐点と終点の駅）。途中の駅は -1
    int track = -1;         // 途中の駅が乗っている区間の番号。分岐点と終点の駅は -1
    double offsetKm = 0.0;  // 途中の駅の、区間の始点（points.front()）からの道のり [km]
    std::vector<int> lines; // この駅を通る路線の番号
    double newPopulation = 0.0;  // 置いたときに新しく徒歩圏に含めた人口 [人]
};

struct StationResult {
    std::vector<Station> stations;
    double coveredPopulation = 0.0;  // どれかの駅の徒歩圏に入った人口 [人]
    double totalPopulation = 0.0;    // 全人口 [人]
    std::vector<double> spacingsKm;  // 各路線で隣り合う駅の間の道のり（全路線ぶんをまとめたもの）
};

StationResult placeStations(const PopulationGrid& grid, const LineResult& lines, const SmoothResult& smooth,
                            const StationParams& params);
