#pragma once
#include <vector>

#include "network/TrackSelection.h"
#include "network/ZoneGrid.h"

// 段階 4: 線路を路線に分ける。
//   1. 線路グラフを作る。斜めの線路どうしが区画の中心以外で交差している所には頂点を足し、
//      両方の辺をそこで分ける（交点が普通の分岐点になる）。
//   2. 接続数が 2 でない頂点（端と分岐点）で線路を区切り、「区間」にする。
//   3. 端から路線を作る。流量の多い区間に接する端から順に始め、分岐点では、まだ使っていない区間のうち
//      一番まっすぐ進めるものにつなぐ。向きは、分岐点から数 km 手前と数 km 先の点への向きで比べる。
//   4. 端からの路線で使われずに残った区間から、同じ規則で路線を作る。出発点に戻ってきたら閉じた路線にする。
//   5. 短い路線を消す（閉じた路線は除く）。

struct LineParams {
    double lookAheadKm = 3.0;       // 向きを測るとき、分岐点から何 km 先（手前）の点を見るか（固定の定数）
    double maxTurnDegrees = 60.0;   // これより大きく曲がる区間にはつながない（固定の定数）
    double minLineKm = 4.0;         // これより短い路線は消す（固定の定数）。閉じた路線は消さない
    double minRingKm = 8.0;         // 環状線とみなす輪の最小の長さ（固定の定数）。都心の小さな輪と区別する
};

// 線路だけを取り出したグラフ。頂点は区画の中心か、斜めの交差の交点。
struct TrackGraph {
    struct Node {
        double x = 0.0;  // 位置 [km]
        double y = 0.0;
        int zone = -1;   // 対応する区画の番号。交点なら -1
    };
    struct Edge {
        int a = 0;
        int b = 0;
        double lengthKm = 0.0;
        double flow = 0.0;  // 元の辺の流量（交点で分けた辺は元の辺の流量を引き継ぐ）
    };
    struct Link {
        int to = 0;
        int edge = 0;
    };

    std::vector<Node> nodes;
    std::vector<Edge> edges;
    std::vector<std::vector<Link>> adjacency;
};

// 1 本の路線。nodes は通る頂点の列。閉じた路線では先頭の頂点を最後にもう一度入れる。
struct Line {
    std::vector<int> nodes;
    std::vector<int> edges;
    bool closed = false;
    double lengthKm = 0.0;
    double meanFlow = 0.0;  // 長さで重み付けした流量の平均
};

struct LineResult {
    TrackGraph graph;
    std::vector<Line> lines;          // 残した路線（長い順）
    std::vector<Line> removedLines;   // 短いので消した路線（確認の画像用）
    int ringLine = -1;                // 先に取り出した環状線の、lines の中での番号。見つからなければ -1
    int crossingNodes = 0;            // 斜めの交差に足した頂点の数
    int junctionCount = 0;            // 分岐点（接続数 3 以上）の数
    int componentCount = 0;           // 残した路線だけで見た、つながった部分の数（1 が望ましい）
    int unassignedEdges = 0;          // どの路線にも属さない辺の数（0 でなければ規則の不備）
};

LineResult extractLines(const ZoneGrid& zones, const ZoneGraph& zoneGraph, const std::vector<double>& flow,
                        const TrackResult& track, const LineParams& params);
