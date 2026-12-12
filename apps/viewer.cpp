// netgen が書き出した線路網ファイルを読み込み、3D で表示する。処理の本体は src/viewer/RunViewer.cpp。
//
// 使い方: viewer NETWORK_FILE   （例: viewer out/default/network.txt）
// 操作:
//   左ドラッグ   カメラを回す
//   右ドラッグ   カメラを平行に動かす
//   ホイール     近づく・離れる
//   R            カメラを初めの位置に戻す
//   Esc          終了

#include <cstdio>
#include <print>

#include "viewer/RunViewer.h"

int main(int argc, char** argv) {
    if (argc != 2) {
        std::println(stderr, "usage: {} NETWORK_FILE", argv[0]);
        return 1;
    }
    return runViewer(argv[1]);
}
