#include "io/Settings.h"

#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <map>
#include <set>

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

}  // namespace

bool loadSettings(const std::string& path, Settings& settings, std::string& error) {
    std::ifstream in(path);
    if (!in) {
        error = "cannot open " + path;
        return false;
    }

    // キーごとに、値を読んで書き込む処理を用意する。処理は、値が不正なら false を返す。
    using Setter = std::function<bool(const std::string&)>;
    auto real = [](double& target, double min) -> Setter {
        return [&target, min](const std::string& text) {
            double v = 0.0;
            if (!parseNumber(text, v) || v < min) return false;
            target = v;
            return true;
        };
    };
    auto positive = [](double& target) -> Setter {
        return [&target](const std::string& text) {
            double v = 0.0;
            if (!parseNumber(text, v) || v <= 0.0) return false;
            target = v;
            return true;
        };
    };
    AnalyticParams& pop = settings.population;
    const std::map<std::string, Setter> setters = {
        // 人口
        {"seed", [&](const std::string& text) {
             long long v = 0;
             if (!parseInteger(text, v) || v < 0 || v > 0xFFFFFFFFLL) return false;
             settings.seed = static_cast<std::uint32_t>(v);
             return true;
         }},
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
        // 鉄道網
        {"distance_km", positive(settings.demand.distanceScaleKm)},
        {"gamma", real(settings.flow.gamma, 0.0)},
        {"kappa", real(settings.flow.kappa, 0.0)},
        {"theta", positive(settings.track.theta)},
    };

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

    // 範囲として組になる値は、最小 <= 最大 でなければならない。
    if (pop.subDistanceMinKm > pop.subDistanceMaxKm || pop.subWeightMin > pop.subWeightMax ||
        pop.subDecayMinKm > pop.subDecayMaxKm) {
        error = path + ": a *_min value is larger than its *_max value";
        return false;
    }
    if (settings.track.theta > 1.0) {
        error = path + ": theta must be at most 1 (it is a fraction of the largest flow)";
        return false;
    }
    if (settings.flow.gamma >= 1.0) {
        error = path + ": gamma must be less than 1";
        return false;
    }
    return true;
}

std::string outputFolderFor(const std::string& configPath) {
    return (std::filesystem::path("out") / std::filesystem::path(configPath).stem()).string();
}
