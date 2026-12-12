#include "viewer/Scene.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kTrackHeightKm = 0.02f;         // 線路の帯を地面から浮かせる高さ（地面と重なってちらつかないように）
constexpr float kTrackHalfWidthKm = 0.08f;      // 線路の帯の幅の半分
constexpr float kRingHalfWidthKm = 0.12f;       // 閉じた路線（環状線）の帯の幅の半分
constexpr glm::vec3 kStationColor{0.95f, 0.95f, 0.95f};

Vertex vertex(glm::vec3 pos, glm::vec3 normal, glm::vec3 color) { return {pos, normal, color, {0.0f, 0.0f}}; }

// 底面の中心が (x, y, 0) の箱を足す。上面と 4 つの側面（底面は見えないので作らない）。
void addBox(MeshData& mesh, float x, float y, float halfSize, float height, glm::vec3 color) {
    const float x0 = x - halfSize, x1 = x + halfSize, y0 = y - halfSize, y1 = y + halfSize;
    const glm::vec3 up{0, 0, 1};
    mesh.quad(vertex({x0, y0, height}, up, color), vertex({x1, y0, height}, up, color),
              vertex({x1, y1, height}, up, color), vertex({x0, y1, height}, up, color));
    // 側面: 下の辺の 2 点 (a, b) と外向きの法線。外から見て反時計回りになる順に並べる。
    auto side = [&](glm::vec2 a, glm::vec2 b, glm::vec3 n) {
        mesh.quad(vertex({a, 0.0f}, n, color), vertex({b, 0.0f}, n, color), vertex({b, height}, n, color),
                  vertex({a, height}, n, color));
    };
    side({x0, y0}, {x1, y0}, {0, -1, 0});
    side({x1, y0}, {x1, y1}, {1, 0, 0});
    side({x1, y1}, {x0, y1}, {0, 1, 0});
    side({x0, y1}, {x0, y0}, {-1, 0, 0});
}

}  // namespace

MeshData buildGround(const NetworkData& data) {
    const float w = static_cast<float>(data.widthKm());
    const float h = static_cast<float>(data.heightKm());
    const glm::vec3 up{0, 0, 1}, white{1, 1, 1};
    MeshData mesh;
    mesh.quad({{0, 0, 0}, up, white, {0, 0}}, {{w, 0, 0}, up, white, {1, 0}}, {{w, h, 0}, up, white, {1, 1}},
              {{0, h, 0}, up, white, {0, 1}});
    return mesh;
}

std::vector<std::uint8_t> buildPopulationImage(const NetworkData& data) {
    // 確認の画像と同じく、100 人/km² から最大密度までを対数で明るさに割り当てる（地面なので少し明るめ）。
    constexpr double kMinDensity = 100.0;
    const double maxDensity = data.density.empty() ? kMinDensity : *std::ranges::max_element(data.density);
    const double logMin = std::log10(kMinDensity);
    const double logMax = std::log10(std::max(maxDensity, kMinDensity * 10.0));
    std::vector<std::uint8_t> rgb(data.density.size() * 3);
    for (std::size_t c = 0; c < data.density.size(); ++c) {
        const double d = std::max(static_cast<double>(data.density[c]), kMinDensity);
        const double t = std::clamp((std::log10(d) - logMin) / (logMax - logMin), 0.0, 1.0);
        const auto v = static_cast<std::uint8_t>(std::lround(30.0 + 120.0 * t));
        rgb[c * 3 + 0] = rgb[c * 3 + 1] = rgb[c * 3 + 2] = v;
    }
    return rgb;
}

MeshData buildTracks(const NetworkData& data) {
    MeshData mesh;
    const glm::vec3 up{0, 0, 1};
    for (std::size_t t = 0; t < data.tracks.size(); ++t) {
        const auto& line = data.lines[data.trackLine[t]];
        const glm::vec3 color{line.r, line.g, line.b};
        const float half = line.closed ? kRingHalfWidthKm : kTrackHalfWidthKm;
        const auto& p = data.tracks[t].points;
        // 各点で、前後の点を結ぶ向きに垂直な方向へ幅の半分ずつずらし、帯の左右の点を作る。
        std::vector<glm::vec3> left, right;
        for (std::size_t k = 0; k < p.size(); ++k) {
            const auto& a = p[k == 0 ? 0 : k - 1];
            const auto& b = p[k + 1 < p.size() ? k + 1 : k];
            glm::vec2 dir{static_cast<float>(b.x - a.x), static_cast<float>(b.y - a.y)};
            const float len = glm::length(dir);
            dir = len > 0.0f ? dir / len : glm::vec2{1, 0};
            const glm::vec2 normal{-dir.y, dir.x};
            const glm::vec2 c{static_cast<float>(p[k].x), static_cast<float>(p[k].y)};
            left.push_back({c + half * normal, kTrackHeightKm});
            right.push_back({c - half * normal, kTrackHeightKm});
        }
        for (std::size_t k = 0; k + 1 < p.size(); ++k) {
            mesh.quad(vertex(right[k], up, color), vertex(right[k + 1], up, color), vertex(left[k + 1], up, color),
                      vertex(left[k], up, color));
        }
    }
    return mesh;
}

MeshData buildStations(const NetworkData& data) {
    MeshData mesh;
    for (const auto& s : data.stations) {
        float halfSize = 0.12f, height = 0.10f;  // 途中の駅
        if (s.kind == NetworkData::StationKind::Interchange) {
            halfSize = 0.22f;
            height = 0.18f;
        } else if (s.kind == NetworkData::StationKind::Terminal) {
            halfSize = 0.17f;
            height = 0.14f;
        }
        addBox(mesh, static_cast<float>(s.p.x), static_cast<float>(s.p.y), halfSize, height, kStationColor);
    }
    return mesh;
}
