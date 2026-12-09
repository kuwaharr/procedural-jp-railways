#pragma once
#include <cstdint>
#include <vector>

#include "network/ZoneGrid.h"

// 段階 3: 流量の多い辺を線路として選ぶ。
//   1. 流量が θ × 最大流量 以上の辺を線路の候補にする。
//   2. 候補のうち、つながった部分で線路の総延長が最も長いものだけを残す。
//   3. 分岐点から伸びる短い行き止まり（minSpurKm 未満）を消す。消すと新しい行き止まりが
//      できることがあるので、消すものがなくなるまでくり返す。

struct TrackParams {
    double theta = 0.05;     // θ: 採算の基準（ユーザーの入力）。最大流量に対する割合
    double minSpurKm = 2.0;  // これより短い行き止まりは消す（固定の定数）
};

// 各辺がどう扱われたか。確認の画像で色分けするために残す。
enum class EdgeState : std::uint8_t {
    BelowThreshold,    // 流量が基準に届かない
    Track,             // 線路
    RemovedComponent,  // 基準は超えたが、一番大きい部分とつながっていない
    RemovedSpur,       // 基準は超えたが、短い行き止まりとして消した
};

struct TrackResult {
    std::vector<EdgeState> state;  // 辺ごとの扱い
    int trackEdgeCount = 0;
    double trackLengthKm = 0.0;
    int junctionCount = 0;         // 線路が 3 本以上集まる区画の数
    int endCount = 0;              // 線路の端（行き止まり）の区画の数
    int cycleRank = 0;             // 独立な輪の数（辺の数 − 頂点の数 + 1）。0 なら輪がない
    int diagonalCrossings = 0;     // 斜めの線路どうしが区画の中心以外で交差している箇所の数
};

TrackResult selectTrack(const ZoneGrid& zones, const ZoneGraph& graph, const std::vector<double>& flow,
                        const TrackParams& params);
