#include "io/Settings.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <string_view>

namespace {

// 前後の空白を取り除く。
std::string trim(const std::string& s) {
    const char* space = " \t\r\n";
    std::size_t begin = s.find_first_not_of(space);
    if (begin == std::string::npos) return "";
    std::size_t end = s.find_last_not_of(space);
    return s.substr(begin, end - begin + 1);
}

// 文字列全体が 1 つの数値として読めるときだけ true。"3abc" のようなものは読めないとみなす。
bool parseNumber(const std::string& text, double& value) {
    if (text.empty()) return false;
    char* end = nullptr;
    value = std::strtod(text.c_str(), &end);
    return end == text.c_str() + text.size();
}

bool parseInteger(const std::string& text, long long& value) {
    double d = 0.0;
    if (!parseNumber(text, d) || d != static_cast<double>(static_cast<long long>(d))) return false;
    value = static_cast<long long>(d);
    return true;
}

constexpr std::string_view kNetworkSuffix = ".net.cfg";
constexpr std::string_view kPopulationSuffix = ".pop.cfg";

// ファイル名が suffix で終わるか（大文字・小文字は区別しない）。
bool hasSuffix(const std::string& path, std::string_view suffix) {
    std::string name = std::filesystem::path(path).filename().string();
    if (name.size() <= suffix.size()) return false;
    for (std::size_t k = 0; k < suffix.size(); ++k) {
        char c = name[name.size() - suffix.size() + k];
        if (std::tolower(static_cast<unsigned char>(c)) != suffix[k]) return false;
    }
    return true;
}

using Setter = std::function<bool(const std::string&)>;

Setter real(double& target, double min) {
    return [&target, min](const std::string& text) {
        double v = 0.0;
        if (!parseNumber(text, v) || v < min) return false;
        target = v;
        return true;
    };
}

Setter positive(double& target) {
    return [&target](const std::string& text) {
        double v = 0.0;
        if (!parseNumber(text, v) || v <= 0.0) return false;
        target = v;
        return true;
    };
}

// 範囲 [km]: 1 km の整数倍。
Setter wholeKm(double& target) {
    return [&target](const std::string& text) {
        long long v = 0;
        if (!parseInteger(text, v) || v < 1 || v > 1000) return false;
        target = static_cast<double>(v);
        return true;
    };
}

// セルの一辺: メートルで受け取り、1000 m を割り切れる値に限る（区画 1 km にちょうどまとめるため）。km にして入れる。
Setter cellSizeM(double& targetKm) {
    return [&targetKm](const std::string& text) {
        double m = 0.0;
        if (!parseNumber(text, m) || m <= 0.0 || m > 1000.0) return false;
        double perKm = 1000.0 / m;
        if (std::abs(perKm - std::round(perKm)) > 1e-9 * perKm) return false;
        targetKm = m / 1000.0;
        return true;
    };
}

// 「キー = 値」の行を読み、キーごとの処理（setters）で値を書き込む。処理は、値が不正なら false を返す。
bool readKeyValues(const std::string& path, const std::map<std::string, Setter>& setters, std::string& error) {
    std::ifstream in(path);
    if (!in) {
        error = "cannot open " + path;
        return false;
    }
    std::set<std::string> seen;
    std::string line;
    int lineNumber = 0;
    while (std::getline(in, line)) {
        ++lineNumber;
        std::string where = std::format("{}:{}: ", path, lineNumber);
        std::size_t hash = line.find('#');
        if (hash != std::string::npos) line.erase(hash);
        line = trim(line);
        if (line.empty()) continue;

        std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
            error = where + "expected 'key = value'";
            return false;
        }
        std::string key = trim(line.substr(0, eq));
        std::string value = trim(line.substr(eq + 1));
        auto it = setters.find(key);
        if (it == setters.end()) {
            error = std::format("{}unknown key '{}'", where, key);
            return false;
        }
        if (!seen.insert(key).second) {
            error = std::format("{}duplicate key '{}'", where, key);
            return false;
        }
        if (!it->second(value)) {
            error = std::format("{}invalid value for '{}': '{}'", where, key, value);
            return false;
        }
    }
    return true;
}

}  // namespace

bool isNetworkConfig(const std::string& path) { return hasSuffix(path, kNetworkSuffix); }
bool isPopulationConfig(const std::string& path) { return hasSuffix(path, kPopulationSuffix); }

bool loadNetworkSettings(const std::string& path, NetworkSettings& settings, std::string& error) {
    if (!isNetworkConfig(path)) {
        error = path + ": expected a network config file (name ending in .net.cfg)";
        return false;
    }
    const std::map<std::string, Setter> setters = {
        {"population", [&](const std::string& text) {
             if (text.empty()) return false;
             settings.populationPath = text;
             return true;
         }},
        {"distance_km", positive(settings.demand.distanceScaleKm)},
        {"gamma", real(settings.flow.gamma, 0.0)},
        {"kappa", real(settings.flow.kappa, 0.0)},
        {"theta", positive(settings.track.theta)},
        {"sigma", positive(settings.stations.sigma)},
    };
    if (!readKeyValues(path, setters, error)) return false;

    if (settings.populationPath.empty()) {
        error = path + ": missing 'population' (path to a population config .pop.cfg or a population grid .asc)";
        return false;
    }
    if (settings.flow.gamma >= 1.0) {
        error = path + ": gamma must be less than 1";
        return false;
    }
    return true;
}

bool loadPopulationSettings(const std::string& path, PopulationSettings& settings, std::string& error) {
    if (!isPopulationConfig(path)) {
        error = path + ": expected a population config file (name ending in .pop.cfg)";
        return false;
    }
    AnalyticParams& pop = settings.population;
    const std::map<std::string, Setter> setters = {
        {"seed", [&](const std::string& text) {
             long long v = 0;
             if (!parseInteger(text, v) || v < 0 || v > 0xFFFFFFFFLL) return false;
             settings.seed = static_cast<std::uint32_t>(v);
             return true;
         }},
        {"width_km", wholeKm(pop.widthKm)},
        {"height_km", wholeKm(pop.heightKm)},
        {"cell_size_m", cellSizeM(pop.cellSizeKm)},
        {"total_population", positive(pop.totalPopulation)},
        {"main_decay_km", positive(pop.mainDecayKm)},
        {"subcenter_count", [&](const std::string& text) {
             long long v = 0;
             if (!parseInteger(text, v) || v < 0 || v > 100) return false;
             pop.subcenterCount = static_cast<int>(v);
             return true;
         }},
        {"sub_distance_min_km", real(pop.subDistanceMinKm, 0.0)},
        {"sub_distance_max_km", real(pop.subDistanceMaxKm, 0.0)},
        {"sub_weight_min", real(pop.subWeightMin, 0.0)},
        {"sub_weight_max", real(pop.subWeightMax, 0.0)},
        {"sub_decay_min_km", positive(pop.subDecayMinKm)},
        {"sub_decay_max_km", positive(pop.subDecayMaxKm)},
        {"noise_amplitude", real(pop.noiseAmplitude, 0.0)},
        {"noise_wavelength_km", positive(pop.noiseWavelengthKm)},
    };
    if (!readKeyValues(path, setters, error)) return false;

    // 範囲として組になる値は、最小 <= 最大 でなければならない。
    if (pop.subDistanceMinKm > pop.subDistanceMaxKm || pop.subWeightMin > pop.subWeightMax ||
        pop.subDecayMinKm > pop.subDecayMaxKm) {
        error = path + ": a *_min value is larger than its *_max value";
        return false;
    }
    return true;
}

std::string outputFolderFor(const std::string& configPath) {
    // 名前.net.cfg なら「名前」、それ以外なら拡張子を 1 つ除いた名前をフォルダ名にする。
    std::string name = std::filesystem::path(configPath).stem().string();
    if (isNetworkConfig(configPath)) {
        name = std::filesystem::path(configPath).filename().string();
        name.resize(name.size() - kNetworkSuffix.size());
    }
    return (std::filesystem::path("out") / name).string();
}
