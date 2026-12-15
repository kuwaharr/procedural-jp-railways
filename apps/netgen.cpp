// 人口密度グリッドを用意し（生成するか、ファイルから読む）、そこから鉄道網を生成する。生成した人口のグリッド
// （population.asc。読み込んだときは書き出さない）、各段階の確認用の画像、3D ビューアに渡す線路網ファイル（network.txt）を
// 書き出す。
// 現在は段階 0〜6（区画、需要、流れ、線路、路線、平滑化、駅）まで。処理の本体は src/pipeline/RunNetgen.cpp。
//
// 使い方: netgen CONFIG
//   CONFIG  鉄道網の設定ファイル（名前.net.cfg。例: configs/networks/default.net.cfg）。
//           書けるキーは configs/networks/default.net.cfg、人口の設定ファイルのキーは configs/populations/default.pop.cfg を参照。
//   書き出し先は out/名前/（名前は CONFIG のファイル名から .net.cfg を除いたもの）。

#include <cstdio>
#include <print>

#include "pipeline/RunNetgen.h"

int main(int argc, char** argv) {
    if (argc != 2) {
        std::println(stderr, "usage: {} CONFIG", argv[0]);
        return 1;
    }
    return runNetgen(argv[1]);
}
