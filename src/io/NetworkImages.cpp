#include "io/NetworkImages.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <utility>
#include <vector>

#include "canvas_ity.hpp"     // 外部ライブラリ（external/canvas_ity）
#include "io/Colormap.h"
#include "stb_image_write.h"  // 外部ライブラリ（external/stb）

namespace {

// 1 km を何ピクセルで描くか。セルの大きさによらず同じ縮尺にして、線の太さや点の大きさの見え方をそろえる。
constexpr double kPixelsPerKm = 20.0;

// 地図座標 [km] とピクセル座標の対応を持った描画面。
class MapCanvas {
public:
    MapCanvas(const PopulationGrid& grid)
        : width_(static_cast<int>(std::lround(grid.width * grid.cellSizeKm * kPixelsPerKm))),
          height_(static_cast<int>(std::lround(grid.height * grid.cellSizeKm * kPixelsPerKm))),
          pixelsPerKm_(kPixelsPerKm),
          canvas_(width_, height_) {
        drawPopulationBackground(grid);
    }

    canvas_ity::canvas& ctx() { return canvas_; }

    // 地図座標からピクセル座標へ。画像の y は下向きなので反転する。
    float px(double xKm) const { return static_cast<float>(xKm * pixelsPerKm_); }
    float py(double yKm) const { return static_cast<float>(height_ - yKm * pixelsPerKm_); }
    float scale(double km) const { return static_cast<float>(km * pixelsPerKm_); }

    void setStroke(const Rgb& c, double alpha) {
        canvas_.set_color(canvas_ity::stroke_style, c.r, c.g, c.b, static_cast<float>(alpha));
    }
    void setFill(const Rgb& c, double alpha) {
        canvas_.set_color(canvas_ity::fill_style, c.r, c.g, c.b, static_cast<float>(alpha));
    }

    // 頂点の列を 1 本の折れ線として描く。
    void polyline(const std::vector<std::pair<double, double>>& points, double widthPx) {
        if (points.size() < 2) return;
        canvas_.set_line_width(static_cast<float>(widthPx));
        canvas_.begin_path();
        canvas_.move_to(px(points[0].first), py(points[0].second));
        for (std::size_t k = 1; k < points.size(); ++k) canvas_.line_to(px(points[k].first), py(points[k].second));
        canvas_.stroke();
    }

    void circle(double x, double y, double radiusPx, bool fill) {
        canvas_.begin_path();
        canvas_.arc(px(x), py(y), static_cast<float>(radiusPx), 0.0f, 2.0f * std::numbers::pi_v<float>);
        if (fill) {
            canvas_.fill();
        } else {
            canvas_.stroke();
        }
    }

    void line(double x0, double y0, double x1, double y1, double widthPx) {
        canvas_.set_line_width(static_cast<float>(widthPx));
        canvas_.begin_path();
        canvas_.move_to(px(x0), py(y0));
        canvas_.line_to(px(x1), py(y1));
        canvas_.stroke();
    }

    bool save(const std::string& path) {
        std::vector<unsigned char> rgba(static_cast<std::size_t>(width_) * height_ * 4);
        canvas_.get_image_data(rgba.data(), width_, height_, width_ * 4, 0, 0);
        return stbi_write_png(path.c_str(), width_, height_, 4, rgba.data(), width_ * 4) != 0;
    }

private:
    // 人口密度を対数スケールの暗めの灰色で敷く。上に重ねる色が目立つように明るさを抑える。
    void drawPopulationBackground(const PopulationGrid& grid) {
        constexpr double kMinDensity = 100.0;
        double maxDensity = std::ranges::max(grid.density);
        double logMin = std::log10(kMinDensity);
        double logMax = std::log10(std::max(maxDensity, kMinDensity * 10.0));

        std::vector<unsigned char> rgba(static_cast<std::size_t>(width_) * height_ * 4);
        for (int y = 0; y < height_; ++y) {
            // ピクセルの中心が入るセル。画像の y は下向きなので上下反転する。
            int j = std::clamp(static_cast<int>((height_ - y - 0.5) / pixelsPerKm_ / grid.cellSizeKm), 0, grid.height - 1);
            for (int x = 0; x < width_; ++x) {
                int i = std::clamp(static_cast<int>((x + 0.5) / pixelsPerKm_ / grid.cellSizeKm), 0, grid.width - 1);
                double d = std::max(static_cast<double>(grid.at(i, j)), kMinDensity);
                double t = std::clamp((std::log10(d) - logMin) / (logMax - logMin), 0.0, 1.0);
                auto v = static_cast<unsigned char>(std::lround(20.0 + 90.0 * t));
                std::size_t idx = (static_cast<std::size_t>(y) * width_ + x) * 4;
                rgba[idx + 0] = v;
                rgba[idx + 1] = v;
                rgba[idx + 2] = v;
                rgba[idx + 3] = 255;
            }
        }
        canvas_.put_image_data(rgba.data(), width_, height_, width_ * 4, 0, 0);
    }

    int width_;
    int height_;
    double pixelsPerKm_;
    canvas_ity::canvas canvas_;
};

// 区画ごとの値を、対数スケールの色で半透明に塗る。値は最大値に対する割合で、minRatio 以下は塗らない。
void fillZones(MapCanvas& map, const ZoneGrid& zones, const std::vector<double>& values, double minRatio) {
    double maxValue = std::ranges::max(values);
    if (maxValue <= 0.0) return;
    double logMin = std::log10(minRatio);
    for (int k = 0; k < zones.count(); ++k) {
        double ratio = values[k] / maxValue;
        if (ratio <= minRatio) continue;
        double t = (std::log10(ratio) - logMin) / -logMin;
        map.setFill(colormap(t), 0.85);
        double x0 = zones.col(k) * zones.zoneSizeKm;
        double y1 = (zones.row(k) + 1) * zones.zoneSizeKm;
        map.ctx().fill_rectangle(map.px(x0), map.py(y1), map.scale(zones.zoneSizeKm), map.scale(zones.zoneSizeKm));
    }
}

// 区画の境界の細い線。
void drawZoneBorders(MapCanvas& map, const ZoneGrid& zones) {
    map.setStroke({1.0, 1.0, 1.0}, 0.12);
    double w = zones.width * zones.zoneSizeKm;
    double h = zones.height * zones.zoneSizeKm;
    for (int i = 0; i <= zones.width; ++i) map.line(i * zones.zoneSizeKm, 0.0, i * zones.zoneSizeKm, h, 1.0);
    for (int j = 0; j <= zones.height; ++j) map.line(0.0, j * zones.zoneSizeKm, w, j * zones.zoneSizeKm, 1.0);
}

// 流量の多い辺ほど太く明るく描く。細い流れが太い流れに隠れないよう、流量の少ない順に描く。
// alphaScale で全体の濃さを、colorOverride（nullptr でなければ）で色を変えられる。
void drawFlowEdges(MapCanvas& map, const ZoneGraph& graph, const std::vector<double>& flow,
                   const std::vector<int>& edges, double maxFlow, double alphaScale, const Rgb* colorOverride) {
    std::vector<int> sorted = edges;
    std::ranges::sort(sorted, std::less{}, [&](int e) { return flow[e]; });
    map.ctx().line_cap = canvas_ity::circle;
    for (int e : sorted) {
        double ratio = maxFlow > 0.0 ? flow[e] / maxFlow : 0.0;
        double width = 0.8 + 9.0 * std::sqrt(ratio);
        Rgb color = colorOverride ? *colorOverride : colormap(0.35 + 0.65 * std::sqrt(ratio));
        map.setStroke(color, alphaScale * (0.35 + 0.65 * std::sqrt(ratio)));
        const auto& edge = graph.edges[e];
        const auto& a = graph.nodes[edge.a];
        const auto& b = graph.nodes[edge.b];
        map.line(a.x, a.y, b.x, b.y, width);
    }
}

std::vector<std::pair<double, double>> linePoints(const TrackGraph& g, const Line& line) {
    std::vector<std::pair<double, double>> points;
    for (int v : line.nodes) points.push_back({g.nodes[v].x, g.nodes[v].y});
    return points;
}

// 滑らかにした区間を、属する路線の色で描く（段階 5 と 6 で共通）。
void drawSmoothTracks(MapCanvas& map, const LineResult& lines, const SmoothResult& smooth) {
    const TrackGraph& g = lines.graph;
    // 辺 → 路線の番号。区間の色は、その最初の辺が属する路線の色にする。
    std::vector<int> edgeLine(g.edges.size(), -1);
    for (std::size_t k = 0; k < lines.lines.size(); ++k) {
        for (int e : lines.lines[k].edges) edgeLine[e] = static_cast<int>(k);
    }
    for (const SmoothTrack& t : smooth.tracks) {
        const int k = edgeLine[t.edges.front()];
        std::vector<std::pair<double, double>> points;
        for (const PointKm& p : t.points) points.push_back({p.x, p.y});
        map.setStroke(lineColor(k), 0.95);
        map.polyline(points, lines.lines[k].closed ? 6.0 : 3.0);
    }
}

}  // namespace

bool writeZonesPng(const PopulationGrid& grid, const ZoneGrid& zones, const std::string& path) {
    MapCanvas map(grid);
    fillZones(map, zones, zones.population, 1e-3);
    drawZoneBorders(map, zones);
    return map.save(path);
}

bool writeDemandPng(const PopulationGrid& grid, const ZoneGrid& zones, const std::vector<double>& totalDemand,
                    const std::string& path) {
    MapCanvas map(grid);
    fillZones(map, zones, totalDemand, 1e-3);
    drawZoneBorders(map, zones);
    return map.save(path);
}

bool writeFlowPng(const PopulationGrid& grid, const ZoneGraph& graph, const std::vector<double>& flow,
                  const std::string& path) {
    MapCanvas map(grid);
    double maxFlow = std::ranges::max(flow);
    // 最大流量の 0.5% に満たない辺は描かない（ほぼすべての辺に少しずつ流れがあり、全部描くと埋まるため）。
    std::vector<int> edges;
    for (std::size_t e = 0; e < flow.size(); ++e) {
        if (flow[e] >= 0.005 * maxFlow) edges.push_back(static_cast<int>(e));
    }
    drawFlowEdges(map, graph, flow, edges, maxFlow, 1.0, nullptr);
    return map.save(path);
}

bool writeTrackPng(const PopulationGrid& grid, const ZoneGraph& graph, const std::vector<double>& flow,
                   const TrackResult& track, const std::string& path) {
    MapCanvas map(grid);
    double maxFlow = std::ranges::max(flow);

    std::vector<int> below, component, spur, kept;
    for (std::size_t e = 0; e < flow.size(); ++e) {
        int id = static_cast<int>(e);
        switch (track.state[e]) {
            case EdgeState::BelowThreshold:
                if (flow[e] >= 0.005 * maxFlow) below.push_back(id);
                break;
            case EdgeState::RemovedComponent: component.push_back(id); break;
            case EdgeState::RemovedSpur: spur.push_back(id); break;
            case EdgeState::Track: kept.push_back(id); break;
        }
    }

    const Rgb gray{0.75, 0.75, 0.75};
    const Rgb blue{0.30, 0.60, 1.00};
    const Rgb green{0.30, 0.90, 0.40};
    const Rgb red{1.00, 0.25, 0.20};
    drawFlowEdges(map, graph, flow, below, maxFlow, 0.35, &gray);     // 基準に届かない流れ
    drawFlowEdges(map, graph, flow, component, maxFlow, 0.9, &blue);  // つながっていないので消した
    drawFlowEdges(map, graph, flow, spur, maxFlow, 0.9, &green);      // 短い行き止まりとして消した
    drawFlowEdges(map, graph, flow, kept, maxFlow, 1.0, &red);        // 線路
    return map.save(path);
}

bool writeLinesPng(const PopulationGrid& grid, const LineResult& lines, const std::string& path) {
    MapCanvas map(grid);
    const TrackGraph& g = lines.graph;
    map.ctx().line_cap = canvas_ity::circle;
    map.ctx().line_join = canvas_ity::rounded;

    map.setStroke({0.7, 0.7, 0.7}, 0.6);
    for (const Line& line : lines.removedLines) map.polyline(linePoints(g, line), 2.0);

    // 閉じた路線を先に太く描き、その上に開いた路線を描く。
    for (int pass = 0; pass < 2; ++pass) {
        for (std::size_t k = 0; k < lines.lines.size(); ++k) {
            const Line& line = lines.lines[k];
            if (line.closed != (pass == 0)) continue;
            map.setStroke(lineColor(static_cast<int>(k)), 0.95);
            map.polyline(linePoints(g, line), line.closed ? 8.0 : 4.0);
        }
    }

    for (std::size_t v = 0; v < g.nodes.size(); ++v) {
        if (g.adjacency[v].size() >= 3) {
            map.setFill({1.0, 1.0, 1.0}, 0.9);
            map.circle(g.nodes[v].x, g.nodes[v].y, 2.5, true);
        }
    }
    return map.save(path);
}

bool writeSmoothPng(const PopulationGrid& grid, const LineResult& lines, const SmoothResult& smooth,
                    const std::string& path) {
    MapCanvas map(grid);
    const TrackGraph& g = lines.graph;
    map.ctx().line_cap = canvas_ity::circle;
    map.ctx().line_join = canvas_ity::rounded;

    // 滑らかにする前の折れ線。
    map.setStroke({0.7, 0.7, 0.7}, 0.6);
    for (const Line& line : lines.lines) map.polyline(linePoints(g, line), 1.5);

    drawSmoothTracks(map, lines, smooth);

    // 区間の両端（端と分岐点）。ならした後の位置に描く。
    map.setFill({1.0, 1.0, 1.0}, 0.9);
    for (const SmoothTrack& t : smooth.tracks) {
        for (const PointKm& p : {t.points.front(), t.points.back()}) map.circle(p.x, p.y, 2.5, true);
    }

    // 分岐点以外での交差（あれば赤い輪で示す）。
    map.setStroke({1.0, 0.0, 0.0}, 1.0);
    map.ctx().set_line_width(2.0f);
    for (const PointKm& p : smooth.crossings) map.circle(p.x, p.y, 8.0, false);
    return map.save(path);
}

bool writeStationsPng(const PopulationGrid& grid, const LineResult& lines, const SmoothResult& smooth,
                      const StationResult& stations, const std::string& path) {
    MapCanvas map(grid);
    map.ctx().line_cap = canvas_ity::circle;
    map.ctx().line_join = canvas_ity::rounded;

    // 徒歩圏（薄く塗る）。
    map.setFill({1.0, 1.0, 1.0}, 0.08);
    for (const Station& s : stations.stations) map.circle(s.x, s.y, map.scale(0.8), true);

    drawSmoothTracks(map, lines, smooth);

    // 駅。乗換駅は大きく、終点は中くらい、途中の駅は小さく、白地に黒の縁で描く。
    map.ctx().set_line_width(1.0f);
    for (const Station& s : stations.stations) {
        const double radius = s.kind == StationKind::Interchange ? 4.5 : s.kind == StationKind::Terminal ? 3.5 : 2.5;
        map.setFill({1.0, 1.0, 1.0}, 1.0);
        map.circle(s.x, s.y, radius, true);
        map.setStroke({0.0, 0.0, 0.0}, 1.0);
        map.circle(s.x, s.y, radius, false);
    }
    return map.save(path);
}
