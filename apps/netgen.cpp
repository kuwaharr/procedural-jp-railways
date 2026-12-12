// 人口密度グリッドを生成し、そこから鉄道網を生成する。各段階の確認用の画像と、
// 3D ビューアに渡す線路網ファイル（network.txt）を書き出す。
// 現在は段階 0〜6（区画、需要、流れ、線路、路線、平滑化、駅）まで。処理の本体は src/pipeline/RunNetgen.cpp。
//
// 使い方: netgen CONFIG
//   CONFIG  設定ファイル（例: configs/default.cfg）。書けるキーは configs/default.cfg を参照。
//   画像と network.txt は out/CONFIG のファイル名（拡張子を除く）/ の下に書き出す。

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
