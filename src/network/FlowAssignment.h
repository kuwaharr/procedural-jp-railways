#pragma once
#include <vector>

#include "network/Demand.h"
#include "network/ZoneGrid.h"

// 段階 2: 需要を区画のグラフ（区画の中心と角）上の最短経路に流し、辺ごとの流量を求める。
//
// 辺 e のコスト:
//   c_e = 長さ × (1 + κ × 相対密度) × (1 + F_e / F平均)^(-γ)
//
// コストは流量に、流量はコストで選んだ経路に依存するので、次をくり返す。
//   1. 今の流量 F からコストを計算する。
//   2. すべての需要を、そのコストでの最短経路 1 本に全量流し、新しい流量 F_new を得る。
//   3. F ← (1 - λ) F + λ F_new と少しずつ更新する（1 回目は F = F_new）。
// 流量の変化が十分小さくなるか、回数の上限に達したら止める。

struct FlowParams {
    double gamma = 0.5;        // γ: 集約の強さ（ユーザーの入力）。0 以上 1 未満を想定
    double kappa = 3.0;        // κ: 市街地での建設の難しさ（ユーザーの入力）
    double lambda = 0.5;       // λ: 1 回でどれだけ新しい流量に寄せるか（固定の定数）
    int maxIterations = 20;    // くり返しの上限（固定の定数）
    double tolerance = 0.02;   // 流量の変化の割合がこれ未満なら止める（固定の定数）
};

struct FlowResult {
    std::vector<double> flow;                  // 最終的な辺ごとの流量
    std::vector<std::vector<double>> history;  // 各回の更新後の流量（確認の画像用）
    std::vector<double> changes;               // 各回の流量の変化の割合
};

// 辺のコスト。meanFlow が 0（1 回目）のときは流量の項を 1 とする。
double edgeCost(const ZoneGraph::Edge& e, double flow, double meanFlow, const FlowParams& params);

FlowResult assignFlows(const ZoneGrid& zones, const ZoneGraph& graph, const DemandModel& demand,
                       const FlowParams& params);
