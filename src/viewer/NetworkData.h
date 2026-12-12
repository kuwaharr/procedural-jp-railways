#pragma once
#include <string>
#include <vector>

// netgen が書き出した線路網ファイル（network.txt）の中身。形式は src/io/NetworkFile.h を参照。
// ビューアはこれだけを見る（生成のコードには依存しない）。
struct NetworkData {
    struct Point {
        double x = 0.0;  // [km]
        double y = 0.0;
    };
    struct Node {
        Point p;
        bool junction = false;
    };
    struct Track {
        int nodeA = 0;
        int nodeB = 0;
        std::vector<Point> points;  // nodeA から nodeB へ向かう滑らかな折れ線
    };
    struct Line {
        bool closed = false;
        float r = 1.0f, g = 1.0f, b = 1.0f;  // 色（0〜1）
        std::vector<int> tracks;             // 通る区間（通る順）
    };
    enum class StationKind { Interchange, Terminal, Intermediate };
    struct Station {
        Point p;
        StationKind kind = StationKind::Intermediate;
        std::vector<int> lines;
    };

    int gridWidth = 0;
    int gridHeight = 0;
    double cellSizeKm = 0.0;
    std::vector<float> density;  // 人口密度 [人/km²]。インデックスは j * gridWidth + i（j = 0 が一番下）

    std::vector<Node> nodes;
    std::vector<Track> tracks;
    std::vector<Line> lines;
    std::vector<Station> stations;
    std::vector<int> trackLine;  // 区間 → それが属する路線（読み込み後に作る）

    double widthKm() const { return gridWidth * cellSizeKm; }
    double heightKm() const { return gridHeight * cellSizeKm; }
};

// ファイルを読み込む。形式の誤りや、存在しない番号への参照があれば false を返し、error に理由（行番号を含む）を入れる。
bool readNetworkFile(const std::string& path, NetworkData& data, std::string& error);
