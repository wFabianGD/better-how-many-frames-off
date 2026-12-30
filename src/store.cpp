#include "store.hpp"

#include <Geode/utils/file.hpp>

#if GEODE_COMP_GD_VERSION >= 22091
#include <asp/fs/fs.hpp>
#endif

using namespace geode::prelude;

namespace store {

namespace {

constexpr int kFormat = 1;
constexpr int kSaveEvery = 20;  // changes between saves while you play, in case GD crashes

stats::Level g_level;

// Geode 6 (Geometry Dash 2.2091) has its own type for paths.
using Path = decltype(Mod::get()->getSaveDir());

bool fileExists(Path const& path) {
#if GEODE_COMP_GD_VERSION >= 22091
    return asp::fs::exists(path);
#else
    std::error_code ec;
    return std::filesystem::exists(path, ec);
#endif
}

void moveFile(Path const& from, Path const& to) {
#if GEODE_COMP_GD_VERSION >= 22091
    (void)asp::fs::rename(from, to);
#else
    std::error_code ec;
    std::filesystem::rename(from, to, ec);
#endif
}

Path g_path;
int g_unsaved = 0;
float g_hereX = 0, g_hereY = 0;

// Online levels go by ID, so stats survive a level update. Your own have no ID, only a name.
std::string fileName(GJGameLevel* level) {
    int id = level->m_levelID.value();
    if (id > 0) return fmt::format("{}-{}.json", level->m_levelType == GJLevelType::Main ? "main" : "online", id);
    uint64_t hash = 14695981039346656037ull;  // FNV-1a: names can have characters files can't
    for (unsigned char c : std::string(level->m_levelName)) hash = (hash ^ c) * 1099511628211ull;
    return fmt::format("own-{:016x}.json", hash);
}

double num(matjson::Value const& v) { return v.asDouble().unwrapOr(0); }

double num(matjson::Value const& v, std::string_view key) {
    auto x = v.get(key);
    return x.isOk() ? num(x.unwrap()) : 0;
}

template <class F>
void each(matjson::Value const& v, std::string_view key, F&& f) {
    auto list = v.get(key);
    if (list.isErr() || !list.unwrap().isArray()) return;
    for (auto const& x : list.unwrap()) f(x);
}

stats::Level fromJson(matjson::Value const& json) {
    stats::Level level;
    each(json, "starts", [&](matjson::Value const& s) {
        stats::Start start;
        start.x = static_cast<float>(num(s, "x"));
        start.y = static_cast<float>(num(s, "y"));
        start.percent = static_cast<float>(num(s, "percent"));
        each(s, "runs", [&](matjson::Value const& r) { start.runs.push_back(static_cast<int>(num(r))); });
        each(s, "spots", [&](matjson::Value const& p) {
            stats::Spot spot;
            auto release = p.get("release");
            spot.release = release.isOk() && release.unwrap().asBool().unwrapOr(false);
            spot.percent = static_cast<float>(num(p, "percent"));
            spot.total = static_cast<int>(num(p, "total"));
            spot.window = num(p, "window");
            auto open = p.get("windowOpen");
            spot.windowOpen = open.isOk() && open.unwrap().asBool().unwrapOr(false);
            each(p, "misses", [&](matjson::Value const& m) {
                spot.misses.push_back({num(m, "tick"), num(m, "off"), static_cast<int>(num(m, "death"))});
            });
            if (!spot.misses.empty()) start.spots.push_back(std::move(spot));
        });
        level.starts.push_back(std::move(start));
    });
    stats::mergeStarts(level);
    return level;
}

matjson::Value toJson(stats::Level const& level) {
    auto starts = matjson::Value::array();
    for (auto& s : level.starts) {
        auto runs = matjson::Value::array(), spots = matjson::Value::array();
        for (int r : s.runs) runs.push(r);
        for (auto& p : s.spots) {
            auto misses = matjson::Value::array();
            for (auto& m : p.misses) misses.push(matjson::makeObject({{"tick", m.tick}, {"off", m.off}, {"death", m.death}}));
            spots.push(matjson::makeObject({{"release", p.release}, {"percent", p.percent}, {"total", p.total}, {"window", p.window}, {"windowOpen", p.windowOpen}, {"misses", misses}}));
        }
        starts.push(matjson::makeObject({{"x", s.x}, {"y", s.y}, {"percent", s.percent}, {"runs", runs}, {"spots", spots}}));
    }
    return matjson::makeObject({{"format", kFormat}, {"starts", starts}});
}

}

stats::Level& current() { return g_level; }

void open(GJGameLevel* level) {
    save();
    g_level = {};
    g_unsaved = 0;
    g_path = Path{};
    if (!level) return;
    auto dir = Mod::get()->getSaveDir() / "stats";
    if (auto res = file::createDirectoryAll(dir); !res) log::warn("stats: can't make the folder: {}", res.unwrapErr());
    g_path = dir / fileName(level);

    if (!fileExists(g_path)) return;
    auto json = file::readJson(g_path);
    if (json.isOk() && json.unwrap().contains("starts")) {
        g_level = fromJson(json.unwrap());
        return;
    }
    // Never write over a file that can't be read.
    moveFile(g_path, dir / (fileName(level) + ".broken"));
    log::warn("stats: couldn't read this level's file, moved it aside and started over");
}

void save() {
    if (g_unsaved == 0 || g_path.empty()) return;
    if (auto res = file::writeStringSafe(g_path, toJson(g_level).dump(matjson::NO_INDENTATION)); !res)
        return log::warn("stats: couldn't save: {}", res.unwrapErr());
    g_unsaved = 0;
}

void changed() {
    if (++g_unsaved >= kSaveEvery) save();
}

void reset() {
    g_level = {};
    ++g_unsaved;
    save();
}

void setHere(float x, float y) { g_hereX = x; g_hereY = y; }
bool isHere(stats::Start const& s) { return stats::sameStart(s, g_hereX, g_hereY); }

std::string describe(double ticks, bool release, bool missed, bool unsure) {
    auto size = (unsure ? "~" : "") + amount(ticks);
    // You never made this input, so there is nothing to call early or late.
    if (missed) return release ? fmt::format("held {} too long", size) : fmt::format("missed click by {}", size);
    return fmt::format("{}{} {}", release ? "release " : "", size, ticks > 0 ? "late" : "early");
}

std::string amount(double ticks) {
    ticks = std::abs(ticks);
    if (Mod::get()->getSettingValue<bool>("milliseconds")) return fmt::format("{:.1f} ms", ticks * 1000.0 / 240);
    auto fps = std::max<int64_t>(1, Mod::get()->getSettingValue<int64_t>("frame-rate"));
    return fmt::format("{:.2f} frames", ticks * static_cast<double>(fps) / 240);
}

}
