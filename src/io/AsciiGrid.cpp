#include "io/AsciiGrid.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <format>
#include <fstream>
#include <map>
#include <print>

namespace {

std::string lower(std::string s) {
    std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// 文字列全体が 1 つの数値として読めるときだけ true。
bool parseNumber(const std::string& text, double& value) {
    const char* end = text.data() + text.size();
    auto [ptr, ec] = std::from_chars(text.data(), end, value);
    return ec == std::errc() && ptr == end && std::isfinite(value);
}

bool startsLikeNumber(const std::string& token) {
    char c = token.front();
    return std::isdigit(static_cast<unsigned char>(c)) || c == '-' || c == '+' || c == '.';
}

}  // namespace

bool readAsciiGrid(const std::string& path, PopulationGrid& grid, std::string& error) {
    std::ifstream in(path);
    if (!in) {
        error = "cannot open " + path;
        return false;
    }
    auto fail = [&](const std::string& message) {
        error = std::format("{}: {}", path, message);
        return false;
    };

    // ヘッダー: 数値で始まる語が来るまで「キー 値」を読む。
    std::map<std::string, double> header;
    std::string token;
    while (in >> token && !startsLikeNumber(token)) {
        std::string key = lower(token);
        std::string text;
        double value = 0.0;
        if (!(in >> text) || !parseNumber(text, value)) return fail(std::format("invalid value for '{}'", token));
        if (!header.emplace(key, value).second) return fail(std::format("duplicate key '{}'", token));
    }
    for (const auto& [key, value] : header) {
        static const char* known[] = {"ncols", "nrows", "xllcorner", "yllcorner", "xllcenter", "yllcenter",
                                      "cellsize", "nodata_value"};
        if (std::ranges::find(known, key) == std::end(known)) {
            return fail(std::format("unknown key '{}' (cells must be square: use cellsize, not dx/dy)", key));
        }
    }
    for (const char* key : {"ncols", "nrows", "cellsize"}) {
        if (!header.contains(key)) return fail(std::format("missing '{}'", key));
    }
    if (header.contains("xllcorner") == header.contains("xllcenter") ||
        header.contains("yllcorner") == header.contains("yllcenter")) {
        return fail("give exactly one of xllcorner / xllcenter and one of yllcorner / yllcenter");
    }

    const double ncols = header["ncols"];
    const double nrows = header["nrows"];
    if (ncols < 1 || nrows < 1 || ncols != std::floor(ncols) || nrows != std::floor(nrows)) {
        return fail("ncols and nrows must be positive integers");
    }
    // セルの大きさは 1000 m を割り切れる値に限る（区画 1 km にちょうどまとめられるように）。
    const double cellM = header["cellsize"];
    const double perKm = cellM > 0.0 ? 1000.0 / cellM : 0.0;
    if (cellM <= 0.0 || cellM > 1000.0 || std::abs(perKm - std::round(perKm)) > 1e-9 * perKm) {
        return fail(std::format("cellsize must divide 1000 m (e.g. 100, 250, 500, 1000), got {}", cellM));
    }
    const double noData = header.contains("nodata_value") ? header["nodata_value"] : -9999.0;

    const int width = static_cast<int>(ncols);
    const int height = static_cast<int>(nrows);
    grid = PopulationGrid(width, height, cellM / 1000.0);
    const double areaKm2 = grid.cellAreaKm2();

    // 値: 1 行目が一番北。PopulationGrid は j = 0 が一番南なので、上下を反転して入れる。
    // ヘッダーの最後で読んだ語が、最初の値になっている。
    bool haveToken = static_cast<bool>(in);
    for (int row = 0; row < height; ++row) {
        const int j = height - 1 - row;
        for (int i = 0; i < width; ++i) {
            if (!haveToken && !(in >> token)) {
                return fail(std::format("expected {} x {} values, file ended at row {}", width, height, row + 1));
            }
            haveToken = false;
            double count = 0.0;
            if (!parseNumber(token, count)) return fail(std::format("invalid value '{}' at row {}", token, row + 1));
            if (count == noData) {
                count = 0.0;
            } else if (count < 0.0) {
                return fail(std::format("negative population {} at row {}", count, row + 1));
            }
            grid.at(i, j) = static_cast<float>(count / areaKm2);
        }
    }
    if (in >> token) return fail(std::format("more than {} x {} values", width, height));
    return true;
}

bool writeAsciiGrid(const std::string& path, const PopulationGrid& grid) {
    std::ofstream out(path);
    if (!out) return false;
    const double areaKm2 = grid.cellAreaKm2();
    // 0.1 km × 1000 が 100.00000000000001 のように書かれないよう、メートルを丸めてから書く。
    const double cellM = std::round(grid.cellSizeKm * 1000.0 * 1e6) / 1e6;
    std::println(out, "ncols        {}", grid.width);
    std::println(out, "nrows        {}", grid.height);
    std::println(out, "xllcorner    0");
    std::println(out, "yllcorner    0");
    std::println(out, "cellsize     {}", cellM);
    std::println(out, "NODATA_value -9999");
    for (int j = grid.height - 1; j >= 0; --j) {
        for (int i = 0; i < grid.width; ++i) {
            // セルの人口。double の最短の表記で書く。読み直して面積で割ると、元の密度（float）にちょうど戻る。
            // float の表記にするとファイルは約半分になるが、戻した密度がわずかにずれて結果が変わることがある。
            const double count = grid.at(i, j) * areaKm2;
            if (i > 0) std::print(out, " ");
            std::print(out, "{}", count);
        }
        std::println(out);
    }
    return static_cast<bool>(out);
}
