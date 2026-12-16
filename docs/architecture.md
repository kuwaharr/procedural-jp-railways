# 構成

現在実装されている構造をまとめる。方針と、なぜそうしたかは `docs/decisions.md` に書く。ビルドと実行の方法、各段階の出力の一覧は `README.md` にある。

## 全体の流れ

```
鉄道網の設定ファイル (configs/networks/*.net.cfg)
  └─ population = の指す先
       ├─ 人口の設定ファイル (.pop.cfg) → 生成器で人口を生成
       └─ 人口グリッド (.asc)      → そのまま読み込む
  └─ netgen: 人口 → 段階 0〜6 → out/設定ファイル名/population.asc（生成した人口。読み込んだときは書き出さず、前回の分を消す）
                               → out/設定ファイル名/*.png（各段階の確認用の画像）
                               → out/設定ファイル名/network.txt（線路網ファイル）
                                      └─ viewer: 読み込んで 3D で表示
railways = netgen のあとに、書き出した network.txt で viewer を開く
```

- 生成と表示は、線路網ファイル（`network.txt`）だけで受け渡す。ビューアは生成のコードに依存しない。
- 段階 0 以降は人口グリッド（`PopulationGrid`）だけを見て、人口がどこから来たかを知らない。
- 生成は決定的で、同じ設定ファイルからは同じ結果になる（乱数は人口の生成だけが使い、シードから作る）。書き出した `population.asc` を読ませても、元と同じ `network.txt` になる。
- 進み具合と各段階の統計（線路の総延長、環状線の有無、駅の数、駅間隔など）は標準出力に出す。

## 構成要素

| 場所 | 役割 |
|---|---|
| `apps/` | 実行ファイルの入口。`netgen`、`viewer`、`railways`。引数は設定ファイル（viewer は線路網ファイル）だけ。 |
| `src/pipeline/` | 生成全体の実行（`runNetgen`）。設定の読み込み、人口の用意（生成か読み込み）、各段階の呼び出し、人口グリッド・画像・線路網ファイルの書き出し、統計の出力。`netgen` と `railways` が共有する。 |
| `src/population/` | 人口密度グリッド（`PopulationGrid`）と、解析的な関数による生成器（`AnalyticGenerator`）。 |
| `src/noise/` | 値ノイズとフラクタルノイズ（生成器が使う）。 |
| `src/network/` | 鉄道網の生成の各段階。1 段階 1 ファイル。 |
| `src/io/` | 設定ファイルの読み込み（`Settings`）、人口グリッドのファイルの読み書き（`AsciiGrid`）、人口の PNG（`ImageWriter`）、各段階の確認用の画像（`NetworkImages`）、線路網ファイルの書き出し（`NetworkFile`）、共通の色（`Colormap`）。 |
| `src/viewer/` | 3D ビューア。線路網ファイルの読み込み（`NetworkData`）、形の作成（`Scene`、`Mesh`）、シェーダー（`Shaders`、`ShaderProgram`）、カメラ（`Camera`）、ウィンドウと描画のループ（`RunViewer`）。 |
| `configs/` | 設定ファイルのプリセット。`networks/`（鉄道網）、`populations/`（人口の設定ファイルの例。`default.pop.cfg` だけで、プリセットからは使わない）、`grids/`（人口のプリセットのグリッド。鉄道網のプリセットはすべてこれを使う）に分ける。`default.net.cfg` と `default.pop.cfg` がすべてのキーと既定値の一覧を兼ねる。試行錯誤用の `scratch/` は git で無視する。 |
| `data/` | 実データの人口グリッド。git で無視する。 |
| `external/` | 外部のコードだけを置く。出所は `external/README.md`。 |

## 生成の段階

各段階は前の段階の結果を引数で受け取り、結果の構造体を返す関数になっている。座標はすべて km、原点は地図の左下。

| 段階 | 関数（ファイル） | 入力 → 出力 |
|---|---|---|
| 人口 | `generateAnalytic`（`population/AnalyticGenerator`）か `readAsciiGrid`（`io/AsciiGrid`） | `AnalyticParams`、シード → `PopulationGrid`（大きさは `AnalyticParams` の幅・高さ・セルの一辺。既定は 400×400、100 m）、または `.asc` → `PopulationGrid`（大きさはファイルによる） |
| 0. 区画 | `aggregateZones`、`buildZoneGraph`（`network/ZoneGrid`） | 人口グリッド → 1 km の区画（`ZoneGrid`）と、区画の中心と角を頂点とするグラフ（`ZoneGraph`） |
| 1. 需要 | `DemandModel`（`network/Demand`） | 区画 → 重力モデルの需要（距離ごとの表を前もって計算） |
| 2. 流れ | `assignFlows`（`network/FlowAssignment`） | グラフ、需要 → 辺ごとの流量（くり返しの途中経過も残す） |
| 3. 線路 | `selectTrack`（`network/TrackSelection`） | 流量 → 線路にする辺 |
| 4. 路線 | `extractLines`（`network/LineExtraction`） | 線路 → 路線（環状線を先に探す） |
| 5. 平滑化 | `smoothTracks`（`network/Smoothing`） | 路線 → 区間ごとの滑らかな折れ線と、交差の検査結果 |
| 6. 駅 | `placeStations`（`network/Stations`） | 人口グリッド、路線、折れ線 → 駅 |

各段階の手順の詳細は、それぞれのヘッダーの先頭のコメントに書いてある。

## 入力とパラメータ

- 設定ファイルは 2 種類で、読み込みは `src/io/Settings.h` にある。
    - 鉄道網の設定（`NetworkSettings`）: 人口の入力のパス（`population`、必須）と、段階 1、2、3、6 のパラメータ（D、γ、κ、θ、σ）。
    - 人口の設定（`PopulationSettings`）: シードと人口の生成のパラメータ（`AnalyticParams`）。
- 2 種類の設定ファイルは、ファイル名の末尾（`.net.cfg` と `.pop.cfg`）で見分ける（`isNetworkConfig`、`isPopulationConfig`）。種類に合わないファイルを読ませるとエラーにする。
- `population` のパスは実行する場所（リポジトリの直下）からの相対パスで、末尾（`.pop.cfg` か `.asc`）で種類を決める。
- 出力フォルダーの名前は、鉄道網の設定ファイル名から `.net.cfg` を除いたもの（`outputFolderFor`）。
- 既定値は各パラメータの構造体のメンバーの初期値にあり、`configs/networks/default.net.cfg` と `configs/populations/default.pop.cfg` と同じ値にしてある。
- 段階 4、5 のパラメータ（`LineParams`、`SmoothParams`）と、構造体の中で「固定の定数」と書かれた値（区画の大きさ、流れのくり返しの上限、徒歩圏の半径など）は設定ファイルからは変えられない。

## 人口グリッドのファイル

- ESRI ASCII Grid（`.asc`）。読み書きは `src/io/AsciiGrid.cpp`、形式と決まり（値はセルの人口、単位はメートル、セルの大きさは 1000 m を割り切れる値、NoData は 0 人）は `src/io/AsciiGrid.h` のコメントにある。
- 読み込むときにセルの人口を面積で割って密度にし、書き出すときは密度に面積を掛けて double の最短の表記で書く。
- セルの大きさと範囲が変わっても、段階 0〜6 とビューアはそのまま動く。確認用の画像は 1 km あたりのピクセル数を固定して描く（人口の画像は 10 ピクセル、各段階の画像は 20 ピクセル）。
- 範囲が 2 km 四方より小さいとエラー、1 km の区画が 40×40 より多いと警告を出す。

## 線路網ファイル

- 自作の行単位のテキスト形式。形式の定義は `src/io/NetworkFile.h` のコメントにあり、書き出しは `src/io/NetworkFile.cpp`、読み込みは `src/viewer/NetworkData.cpp`。
- 中身は意味のデータだけ（人口グリッド、区間の頂点と滑らかな折れ線、路線と色、駅）。3D の形はビューアが作る。

## 3D ビューア

- OpenGL 3.3 core、GLSL 3.30。シェーダーは `src/viewer/Shaders.h` に文字列として持つ。
- 地面は人口密度のテクスチャを貼った平らな長方形、線路は折れ線に沿った帯（路線の色、環状線は太く）、駅は箱。照明は平行光源 1 つの Phong。

## ビルドと依存関係

- CMake、C++23（WSL の g++）。警告は `-Wall -Wextra`。既定のビルドの種類は Release。
- ライブラリのターゲット:
    - `railways_core`: 人口、ノイズ、鉄道網、入出力（人口グリッドのファイルを含む）、pipeline。外部は stb_image_write、canvas_ity。
    - `viewer_core`: ビューア。外部は Galogen のローダー、GLM、GLFW、OpenGL。`railways_core` には依存しない。
- GLFW または OpenGL が見つからないときは `viewer` と `railways` を作らず、`netgen` だけを作る。
- 自動テストはない。動作は `netgen` の標準出力の統計と、各段階の確認用の画像で確かめる。
