#pragma once
#include <cstdint>
#include <string>

#include "network/Demand.h"
#include "network/FlowAssignment.h"
#include "network/Stations.h"
#include "network/TrackSelection.h"
#include "population/AnalyticGenerator.h"

// 設定ファイルから読み込む入力のまとまり。ファイルに書かれなかった値は、各構造体の既定値のまま。
struct Settings {
    std::uint32_t seed = 1;     // 乱数のシード（中心の位置とノイズの模様）
    AnalyticParams population;  // 人口の生成
    DemandParams demand;        // 段階 1
    FlowParams flow;            // 段階 2
    TrackParams track;          // 段階 3
    StationParams stations;     // 段階 6
};

// 設定ファイルを読み込み、settings に書き込む。
// 形式は 1 行に 1 つの「キー = 値」。# から行末まではコメント。空行は無視する。
// 知らないキー、同じキーの重複、数値として読めない値、範囲外の値はエラーにする。
// 失敗したら false を返し、error に理由（行番号を含む）を入れる。
bool loadSettings(const std::string& path, Settings& settings, std::string& error);

// 設定ファイルに対応する出力フォルダ。configs/mono.cfg なら out/mono。
std::string outputFolderFor(const std::string& configPath);
