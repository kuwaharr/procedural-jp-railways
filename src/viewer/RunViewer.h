#pragma once

#include <string>

// netgen が書き出した線路網ファイルを読み込み、ウィンドウを開いて 3D で表示する。
// ウィンドウが閉じられるまで戻らない。成功なら 0、失敗（ファイルの誤り、OpenGL 3.3 が使えない）なら 1 を返す。
// 操作:
//   左ドラッグ   カメラを回す
//   右ドラッグ   カメラを平行に動かす
//   ホイール     近づく・離れる
//   R            カメラを初めの位置に戻す
//   Esc          終了
int runViewer(const std::string& networkFile);
