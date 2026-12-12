#pragma once
#include <vector>

#include "network/LineExtraction.h"

// 段階 5: 線路を滑らかにする。
//   1. 残した路線の辺だけを見て、線路を「区間」に分ける。区切るのは、接続数が 2 でない頂点（端と分岐点）と、
//      開いた路線の端の頂点。こうすると、1 つの区間はちょうど 1 本の路線に属する。
//   2. 頂点を路線に沿ってならす（Taubin 法）。各頂点を、そこを通る路線の「前後の頂点の中点」の平均へ少し動かす。
//      分岐点も動くので、路線は分岐点を滑らかに通り抜ける。網の端（接続数 1）は動かさない。
//      ならすだけだと全体が縮むので、縮める一歩（lambda）と押し戻す一歩（mu < 0）を交互に行う。
//   3. 区間ごとに、ならした頂点の列を Chaikin 法で滑らかな折れ線にする。区間の両端の点は動かさない。
//   4. 検査: 違う区間どうし（同じ区間の離れた部分どうしも）が、分岐点以外で交わっていないかを数える。
// 区間の点の列が、3D の線路の形のもとになる。

struct SmoothParams {
    int relaxIterations = 20;  // Taubin 法の（縮める + 押し戻す）の回数（固定の定数）
    double lambda = 0.5;       // 縮める一歩の大きさ（固定の定数）
    double mu = -0.53;         // 押し戻す一歩の大きさ。|mu| を lambda より少し大きくして縮みを打ち消す（固定の定数）
    int chaikinIterations = 3; // Chaikin 法をくり返す回数（固定の定数）
};

struct PointKm {
    double x = 0.0;  // 位置 [km]
    double y = 0.0;
};

// 滑らかにした 1 つの区間。
struct SmoothTrack {
    std::vector<int> nodes;      // 線路グラフの頂点の列。front() と back() が区切りの頂点（輪だけの区間では同じ頂点）
    std::vector<int> edges;      // 線路グラフの辺の列（nodes の隣どうしを結ぶ辺）
    std::vector<PointKm> points; // 滑らかにした折れ線。先頭と末尾は nodes.front() と nodes.back() のならした後の位置
    double lengthKm = 0.0;       // 滑らかにした折れ線の長さ
};

struct SmoothResult {
    std::vector<SmoothTrack> tracks;
    std::vector<int> edgeTrack;          // 線路グラフの辺 → それを含む区間の番号。残した路線に属さない辺は -1
    std::vector<PointKm> nodePositions;  // 線路グラフの頂点の、ならした後の位置
    double maxDisplacementKm = 0.0;      // ならしたことで頂点が動いた距離の最大値
    std::vector<PointKm> crossings;      // 分岐点以外で線路どうしが交わった点（無矛盾なら空）
};

SmoothResult smoothTracks(const LineResult& lines, const SmoothParams& params);

// 路線の頂点の列 nodes の隣どうしを結ぶ辺を、通る順に並べる。
// Line::edges は区間ごとにまとめて足したもので、通る順とは限らないので、順番が要るときはこれを使う。
std::vector<int> edgesInOrder(const TrackGraph& g, const std::vector<int>& nodes);

// 路線が通る区間の番号を、通る順に並べる。閉じた路線では、同じ区間を先頭と末尾に重ねて入れない。
std::vector<int> tracksInOrder(const TrackGraph& g, const Line& line, const SmoothResult& smooth);
