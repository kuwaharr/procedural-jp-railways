#include "viewer/NetworkData.h"

#include <format>
#include <fstream>
#include <sstream>

namespace {

// 1 行ぶんの語を順に読む。読めなかったら ok が false になる。
struct Words {
    std::istringstream in;
    bool ok = true;
    explicit Words(const std::string& line) : in(line) {}
    template <class T>
    T next() {
        T value{};
        if (!(in >> value)) ok = false;
        return value;
    }
    // 番号を読み、0 以上 limit 未満でなければ失敗にする。
    int index(std::size_t limit) {
        const int v = next<int>();
        if (v < 0 || static_cast<std::size_t>(v) >= limit) ok = false;
        return v;
    }
    // 余分な語が残っていないか。
    bool atEnd() {
        std::string rest;
        return !(in >> rest);
    }
};

}  // namespace

bool readNetworkFile(const std::string& path, NetworkData& data, std::string& error) {
    std::ifstream file(path);
    if (!file) {
        error = "cannot open " + path;
        return false;
    }
    data = NetworkData{};
    // line と station は後ろの区間や路線を参照しないが、念のため参照の確認は最後にまとめて行う。
    std::vector<std::pair<int, std::vector<int>>> pendingLineTracks;  // (行番号, 区間の番号)

    std::string text;
    int lineNumber = 0;
    bool sawVersion = false;
    while (std::getline(file, text)) {
        ++lineNumber;
        const std::string where = std::format("{}:{}: ", path, lineNumber);
        if (const auto hash = text.find('#'); hash != std::string::npos) text.erase(hash);
        Words w(text);
        std::string kind;
        if (!(w.in >> kind)) continue;  // 空行

        if (kind == "version") {
            if (w.next<int>() != 1 || !w.ok) {
                error = where + "unsupported version";
                return false;
            }
            sawVersion = true;
        } else if (kind == "grid") {
            data.gridWidth = w.next<int>();
            data.gridHeight = w.next<int>();
            data.cellSizeKm = w.next<double>();
            if (!w.ok || data.gridWidth <= 0 || data.gridHeight <= 0 || data.cellSizeKm <= 0.0) w.ok = false;
            data.density.assign(static_cast<std::size_t>(data.gridWidth) * data.gridHeight, 0.0f);
        } else if (kind == "density") {
            const int j = w.index(static_cast<std::size_t>(data.gridHeight));
            for (int i = 0; i < data.gridWidth && w.ok; ++i) {
                const float v = w.next<float>();
                if (w.ok) data.density[static_cast<std::size_t>(j) * data.gridWidth + i] = v;
            }
        } else if (kind == "node") {
            if (w.next<int>() != static_cast<int>(data.nodes.size())) w.ok = false;
            NetworkData::Node n;
            n.p.x = w.next<double>();
            n.p.y = w.next<double>();
            const auto k = w.next<std::string>();
            if (k != "junction" && k != "end") w.ok = false;
            n.junction = k == "junction";
            data.nodes.push_back(n);
        } else if (kind == "track") {
            if (w.next<int>() != static_cast<int>(data.tracks.size())) w.ok = false;
            NetworkData::Track t;
            t.nodeA = w.index(data.nodes.size());
            t.nodeB = w.index(data.nodes.size());
            const int count = w.next<int>();
            if (count < 2) w.ok = false;
            for (int k = 0; k < count && w.ok; ++k) {
                NetworkData::Point p;
                p.x = w.next<double>();
                p.y = w.next<double>();
                t.points.push_back(p);
            }
            data.tracks.push_back(std::move(t));
        } else if (kind == "line") {
            if (w.next<int>() != static_cast<int>(data.lines.size())) w.ok = false;
            NetworkData::Line l;
            const auto c = w.next<std::string>();
            if (c != "open" && c != "closed") w.ok = false;
            l.closed = c == "closed";
            l.r = w.next<float>();
            l.g = w.next<float>();
            l.b = w.next<float>();
            const int count = w.next<int>();
            std::vector<int> tracks;
            for (int k = 0; k < count && w.ok; ++k) tracks.push_back(w.next<int>());
            pendingLineTracks.push_back({lineNumber, tracks});
            l.tracks = std::move(tracks);
            data.lines.push_back(std::move(l));
        } else if (kind == "station") {
            if (w.next<int>() != static_cast<int>(data.stations.size())) w.ok = false;
            NetworkData::Station s;
            s.p.x = w.next<double>();
            s.p.y = w.next<double>();
            const auto k = w.next<std::string>();
            if (k == "interchange") {
                s.kind = NetworkData::StationKind::Interchange;
            } else if (k == "terminal") {
                s.kind = NetworkData::StationKind::Terminal;
            } else if (k == "intermediate") {
                s.kind = NetworkData::StationKind::Intermediate;
            } else {
                w.ok = false;
            }
            w.next<int>();     // 頂点（ビューアでは使わない）
            w.next<int>();     // 区間（ビューアでは使わない）
            w.next<double>();  // 区間の始点からの道のり（ビューアでは使わない）
            const int count = w.next<int>();
            for (int n = 0; n < count && w.ok; ++n) s.lines.push_back(w.index(data.lines.size()));
            data.stations.push_back(std::move(s));
        } else {
            error = std::format("{}unknown record '{}'", where, kind);
            return false;
        }
        if (!w.ok || !w.atEnd()) {
            error = std::format("{}invalid '{}' record", where, kind);
            return false;
        }
    }
    if (!sawVersion || data.gridWidth == 0) {
        error = path + ": missing 'version' or 'grid' record";
        return false;
    }

    // 区間 → 路線。どの区間もちょうど 1 本の路線に属するはず。
    data.trackLine.assign(data.tracks.size(), -1);
    for (std::size_t k = 0; k < data.lines.size(); ++k) {
        for (int t : data.lines[k].tracks) {
            if (t < 0 || static_cast<std::size_t>(t) >= data.tracks.size() || data.trackLine[t] != -1) {
                error = std::format("{}:{}: line {} refers to an invalid or already used track {}", path,
                                    pendingLineTracks[k].first, k, t);
                return false;
            }
            data.trackLine[t] = static_cast<int>(k);
        }
    }
    for (std::size_t t = 0; t < data.tracks.size(); ++t) {
        if (data.trackLine[t] == -1) {
            error = std::format("{}: track {} belongs to no line", path, t);
            return false;
        }
    }
    return true;
}
