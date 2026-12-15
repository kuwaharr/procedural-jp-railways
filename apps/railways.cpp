// netgen と viewer を続けて実行する。設定ファイルから鉄道網を生成して画像と network.txt を書き出し、
// 書き出した network.txt を読み込んで 3D で表示する。
//
// 使い方: railways CONFIG
//   CONFIG  鉄道網の設定ファイル（例: configs/networks/default.net.cfg）。書き出し先は netgen と同じ out/名前/。
//   ビューアの操作は viewer と同じ（src/viewer/RunViewer.h を参照）。

#include <cstdio>
#include <print>

#include "pipeline/RunNetgen.h"
#include "viewer/RunViewer.h"

int main(int argc, char** argv) {
    if (argc != 2) {
        std::println(stderr, "usage: {} CONFIG", argv[0]);
        return 1;
    }
    if (runNetgen(argv[1]) != 0) return 1;
    return runViewer(networkFileFor(argv[1]).string());
}
