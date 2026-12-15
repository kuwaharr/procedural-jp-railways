#pragma once
#include <cstdint>
#include <string>

#include "network/Demand.h"
#include "network/FlowAssignment.h"
#include "network/Stations.h"
#include "network/TrackSelection.h"
#include "population/AnalyticGenerator.h"

// 設定ファイルは 2 種類あり、名前の末尾で区別する。鉄道網の設定は「名前.net.cfg」、人口の設定は「名前.pop.cfg」。
// どちらも 1 行に 1 つの「キー = 値」。# から行末まではコメント。空行は無視する。
// 知らないキー、同じキーの重複、数値として読めない値、範囲外の値はエラーにする。
// ファイルに書かれなかった値は、各構造体の既定値のまま。

// 鉄道網の設定ファイル（*.net.cfg。netgen と railways に渡すもの）。
struct NetworkSettings {
    // 人口の入力のパス（必須）。リポジトリの直下（実行する場所）からの相対パスか、絶対パス。
    //   .pop.cfg: 人口の設定ファイル。生成器で人口を作る。
    //   .asc: 人口グリッド（ESRI ASCII Grid、形式は io/AsciiGrid.h）。そのまま読む。
    std::string populationPath;
    DemandParams demand;     // 段階 1
    FlowParams flow;         // 段階 2
    TrackParams track;       // 段階 3
    StationParams stations;  // 段階 6
};

// 人口の設定ファイル（*.pop.cfg。生成器のパラメータ）。
struct PopulationSettings {
    std::uint32_t seed = 1;     // 乱数のシード（中心の位置とノイズの模様）
    AnalyticParams population;  // 人口の生成
};

// ファイル名の末尾（大文字・小文字は区別しない）で、設定ファイルの種類を見分ける。
bool isNetworkConfig(const std::string& path);
bool isPopulationConfig(const std::string& path);

// 設定ファイルを読み込む。名前の末尾が種類に合わないとき（鉄道網の設定に *.pop.cfg を渡したなど）もエラーにする。
// 失敗したら false を返し、error に理由（行番号を含む）を入れる。
bool loadNetworkSettings(const std::string& path, NetworkSettings& settings, std::string& error);
bool loadPopulationSettings(const std::string& path, PopulationSettings& settings, std::string& error);

// 鉄道網の設定ファイルに対応する出力フォルダ。configs/networks/mono.net.cfg なら out/mono。
std::string outputFolderFor(const std::string& configPath);
