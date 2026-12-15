#pragma once

#include <filesystem>
#include <string>

// 鉄道網の設定ファイルを読み、そこで指定された人口（生成するか、グリッドのファイルを読む）から段階 6（駅）までを
// 実行する。生成した人口（population.asc。読み込んだときは書き出さない）、各段階の確認用の画像、
// 3D ビューアに渡す線路網ファイル（network.txt）を networkFileFor(configPath) のフォルダに書き出す。
// 進み具合と統計は標準出力に出す。成功なら 0、失敗（設定や人口のファイルの誤り、書き出しの失敗）なら 1 を返す。
int runNetgen(const std::string& configPath);

// runNetgen が network.txt を書き出す場所（out/設定ファイル名/network.txt）。
std::filesystem::path networkFileFor(const std::string& configPath);
