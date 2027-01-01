#include "store.hpp"

#include <Geode/utils/file.hpp>

#include <atomic>
#include <chrono>
#include <ctime>
#include <thread>

#if GEODE_COMP_GD_VERSION >= 22091
#include <asp/fs/fs.hpp>
#endif

using namespace geode::prelude;

namespace store {

namespace {

constexpr int kFormat = 1;
constexpr int kSaveEvery = 20;  // changes between saves while you play, in case GD crashes

stats::Level g_level;
std::vector<score::Session> g_sessions;

using Clock = std::chrono::steady_clock;
std::optional<Clock::time_point> g_lastFrame;
double g_usualFrame = 0;  // seconds
double g_sinceNote = 0;   // seconds played since the session last heard the time
bool g_noteNow = true;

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

Path g_path, g_sessionPath;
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

std::vector<double> numbers(matjson::Value const& list) {
    std::vector<double> out;
    if (list.isArray()) for (auto const& x : list) out.push_back(num(x));
    return out;
}

// Three decimals are plenty, and keep the files small.
double shortened(double x) { return std::round(x * 1000) / 1000; }

matjson::Value listOf(std::initializer_list<double> xs) {
    auto out = matjson::Value::array();
    for (double x : xs) {
        x = shortened(x);
        if (x == std::floor(x)) out.push(static_cast<int64_t>(x));
        else out.push(x);
    }
    return out;
}

std::vector<score::Session> sessionsFromJson(matjson::Value const& json) {
    std::vector<score::Session> out;
    each(json, "sessions", [&](matjson::Value const& v) {
        score::Session s;
        s.start = static_cast<long long>(num(v, "start"));
        s.last = static_cast<long long>(num(v, "last"));
        s.played = num(v, "played");
        s.fresh = num(v, "fresh");
        s.attempts = static_cast<int>(num(v, "attempts"));
        s.fails = static_cast<int>(num(v, "fails"));
        s.missCount = static_cast<int>(num(v, "nearCount"));
        // Before v1.9.0 this was saved as points, half a point minus an eighth per tick.
        s.missSum = v.contains("missSum") ? num(v, "missSum") : std::max(0.0, 4 * s.missCount - 8 * num(v, "nearPoints"));
        each(v, "minutes", [&](matjson::Value const& x) {
            auto m = numbers(x);
            if (m.size() < 9) return;
            auto whole = [&](int i) { return static_cast<int>(m[i]); };
            s.minutes.push_back({whole(0), whole(1), whole(2), m[3], whole(4), m[5], m[6], whole(7), whole(8)});
        });
        each(v, "breaks", [&](matjson::Value const& x) {
            auto b = numbers(x);
            if (b.size() >= 2) s.breaks.push_back({b[0], b[1]});
        });
        if (!s.minutes.empty()) out.push_back(std::move(s));
    });
    return out;
}

matjson::Value sessionsToJson(std::vector<score::Session> const& sessions) {
    auto list = matjson::Value::array();
    for (auto& s : sessions) {
        // Only looking at a level isn't a session.
        if (std::none_of(s.minutes.begin(), s.minutes.end(), [](auto& m) { return m.runs > 0; })) continue;
        auto minutes = matjson::Value::array(), breaks = matjson::Value::array();
        for (auto& m : s.minutes)
            minutes.push(listOf({double(m.at), double(m.runs), double(m.fails), m.expected, double(m.clicks), m.off, m.seconds, double(m.frames), double(m.stutters)}));
        for (auto& b : s.breaks) breaks.push(listOf({b.at, b.minutes}));
        list.push(matjson::makeObject({{"start", static_cast<int64_t>(s.start)}, {"last", static_cast<int64_t>(s.last)}, {"played", shortened(s.played)},
            {"fresh", shortened(s.fresh)}, {"attempts", s.attempts}, {"fails", s.fails}, {"missSum", shortened(s.missSum)},
            {"nearCount", s.missCount}, {"minutes", minutes}, {"breaks", breaks}}));
    }
    return matjson::makeObject({{"format", kFormat}, {"sessions", list}});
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
        each(s, "clicks", [&](matjson::Value const& v) {
            auto c = numbers(v);
            if (c.size() >= 7)
                start.clicks.push_back({c[0] != 0, static_cast<int>(c[1]), c[2], c[3], static_cast<int>(c[4]), static_cast<int>(c[5]), c[6]});
        });
        start.normal.runs = static_cast<int>(num(s, "normalRuns"));
        start.normal.fresh = num(s, "normalFresh") != 0;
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
        auto clicks = matjson::Value::array();
        for (auto& c : s.clicks) clicks.push(listOf({double(c.release), double(c.player), c.tick, c.off, double(c.hits), double(c.reached), c.normal}));
        starts.push(matjson::makeObject({{"x", s.x}, {"y", s.y}, {"percent", s.percent}, {"runs", runs}, {"spots", spots}, {"clicks", clicks},
            {"normalRuns", s.normal.runs}, {"normalFresh", s.normal.fresh ? 1 : 0}}));
    }
    return matjson::makeObject({{"format", kFormat}, {"starts", starts}});
}

// Reads a file of ours. One that can't be read is moved aside, never written over.
std::optional<matjson::Value> readFile(Path const& dir, std::string const& name, char const* key) {
    auto path = dir / name;
    if (!fileExists(path)) return std::nullopt;
    auto json = file::readJson(path);
    if (json.isOk() && json.unwrap().contains(key)) return json.unwrap();
    moveFile(path, dir / (name + ".broken"));
    log::warn("stats: couldn't read {}, moved it aside and started over", name);
    return std::nullopt;
}

bool writeFiles(Path const& path, stats::Level const& level, Path const& sessionPath, std::vector<score::Session> const& sessions) {
    auto write = [](Path const& to, matjson::Value const& json) {
        auto res = file::writeStringSafe(to, json.dump(matjson::NO_INDENTATION));
        if (!res) log::warn("stats: couldn't save: {}", res.unwrapErr());
        return res.isOk();
    };
    bool stats = write(path, toJson(level));
    return write(sessionPath, sessionsToJson(sessions)) && stats;
}

// Saves while you play, one at a time.
struct Writer {
    std::thread thread;
    std::atomic<bool> busy = false, failed = false;
    void wait() { if (thread.joinable()) thread.join(); }
    ~Writer() { wait(); }
} g_writer;

long long now() { return static_cast<long long>(std::time(nullptr)); }

// Goes on with the last session, or starts a new one.
void beginSession() {
    g_noteNow = true;
    if (!g_sessions.empty() && score::resumes(g_sessions.back(), now())) {
        for (auto& s : g_level.starts) {
            bool fresh = s.normal.fresh;
            score::normalFrom(s, s.normal.runs);
            s.normal.fresh = fresh && s.normal.known;
        }
        return;
    }
    g_sessions.emplace_back();
    for (auto& s : g_level.starts) score::setNormal(s);
}

}

stats::Level& current() { return g_level; }

void open(GJGameLevel* level) {
    save();
    g_writer.failed = false;  // that was about the level before
    g_level = {};
    g_sessions.clear();
    g_unsaved = 0;
    g_path = Path{};
    g_sessionPath = Path{};
    skipFrame();
    if (!level) return;
    auto name = fileName(level);
    auto folder = [](char const* called) {
        auto dir = Mod::get()->getSaveDir() / called;
        if (auto res = file::createDirectoryAll(dir); !res) log::warn("stats: can't make the folder: {}", res.unwrapErr());
        return dir;
    };
    auto stats = folder("stats"), sessions = folder("sessions");
    g_path = stats / name;
    g_sessionPath = sessions / name;
    if (auto json = readFile(stats, name, "starts")) g_level = fromJson(*json);
    if (auto json = readFile(sessions, name, "sessions")) g_sessions = sessionsFromJson(*json);
    beginSession();
}

void save() {
    g_writer.wait();
    if ((g_unsaved == 0 && !g_writer.failed) || g_path.empty()) return;
    g_writer.failed = !writeFiles(g_path, g_level, g_sessionPath, g_sessions);
    if (!g_writer.failed) g_unsaved = 0;
}

void changed() {
    if (++g_unsaved < kSaveEvery || g_writer.busy || g_path.empty()) return;
    // You're playing, so only the copy is made here and the rest happens on the side.
    g_writer.wait();
    g_writer.busy = true;
    g_writer.failed = false;
    g_unsaved = 0;
    g_writer.thread = std::thread([path = g_path, level = g_level, sessionPath = g_sessionPath, sessions = g_sessions] {
        g_writer.failed = !writeFiles(path, level, sessionPath, sessions);
        g_writer.busy = false;
    });
}

void leave() {
    if (!g_sessions.empty() && g_sessions.back().start) {
        score::noteTime(g_sessions.back(), now());
        ++g_unsaved;
    }
    save();
}

void reset() {
    g_level = {};
    ++g_unsaved;
    save();
}

void addRun(stats::Start& start, int end, int length, std::vector<score::Input> const& inputs) {
    auto run = score::scoreRun(start, end, length);
    start.runs.push_back(end);
    score::learnClicks(start, inputs, length, run);
    if (!g_sessions.empty()) {
        if (!g_sessions.back().start) score::noteTime(g_sessions.back(), now());
        score::addRun(g_sessions.back(), run, start.normal.fresh);
    }
    score::fillNormal(start);
    changed();
}

void nearMiss(double off) {
    if (g_sessions.empty()) return;
    g_sessions.back().missSum += std::abs(off);
    ++g_sessions.back().missCount;
}

void frame() {
    if (g_sessions.empty()) return;
    auto at = Clock::now();
    double seconds = g_lastFrame ? std::chrono::duration<double>(at - *g_lastFrame).count() : 0;
    g_lastFrame = at;
    if (seconds <= 0 || seconds > 1) return;
    auto& session = g_sessions.back();
    // Has to happen before counting the time, so a break ends up where it was.
    if (g_noteNow || g_sinceNote > 1) {
        score::noteTime(session, now());
        g_noteNow = false;
        g_sinceNote = 0;
    }
    g_sinceNote += seconds;
    bool stutter = g_usualFrame > 0 && seconds > 0.025 && seconds > 3 * g_usualFrame;
    g_usualFrame += (seconds - g_usualFrame) * (g_usualFrame > 0 ? 0.02 : 1);
    score::addFrame(session, seconds, stutter);
}

void skipFrame() {
    g_lastFrame.reset();
    g_noteNow = true;
}

std::vector<score::Session> const& sessions() { return g_sessions; }

std::vector<score::Session> allSessions() {
    std::vector<score::Session> out;
    save();
    auto files = file::readDirectory(Mod::get()->getSaveDir() / "sessions");
    if (files.isErr()) return out;
    for (auto const& path : files.unwrap()) {
        auto json = file::readJson(path);
        if (json.isErr()) continue;
        for (auto& s : sessionsFromJson(json.unwrap())) out.push_back(std::move(s));
    }
    return out;
}

void resetSessions() {
    g_sessions.clear();
    g_sessions.emplace_back();
    for (auto& s : g_level.starts) score::setNormal(s);
    g_noteNow = true;
    ++g_unsaved;
    save();
}

std::optional<score::Tired> tired() {
    if (g_sessions.empty() || !Mod::get()->getSettingValue<bool>("break-hint")) return std::nullopt;
    auto how = Mod::get()->getSettingValue<std::string>("break-sensitivity");
    return score::needsBreak(g_sessions.back(), how == "Low" ? score::Sensitivity::Low
        : how == "High" ? score::Sensitivity::High : score::Sensitivity::Medium);
}

void setHere(float x, float y) { g_hereX = x; g_hereY = y; }
bool isHere(stats::Start const& s) { return stats::sameStart(s, g_hereX, g_hereY); }

static std::string units() { return Mod::get()->getSettingValue<std::string>("units"); }
static std::string inMs(double ticks) { return fmt::format("{:.1f} ms", std::abs(ticks) * 1000.0 / 240); }

std::string describe(double ticks, bool release, bool missed, bool unsure) {
    auto size = (unsure ? "~" : "") + amount(ticks);
    if (units() == "Both") size += fmt::format(" ({})", inMs(ticks));
    // You never made this input, so there is nothing to call early or late.
    if (missed) return release ? fmt::format("held {} too long", size) : fmt::format("missed click by {}", size);
    return fmt::format("{}{} {}", release ? "release " : "", size, ticks > 0 ? "late" : "early");
}

std::string amount(double ticks) {
    ticks = std::abs(ticks);
    if (units() == "Milliseconds") return inMs(ticks);
    auto fps = std::max<int64_t>(1, Mod::get()->getSettingValue<int64_t>("frame-rate"));
    return fmt::format("{:.2f} frames", ticks * static_cast<double>(fps) / 240);
}

// Before v1.11.0 there was only a switch for milliseconds.
$on_mod(Loaded) {
    auto mod = Mod::get();
    if (mod->setSavedValue("units-moved", true)) return;
    if (auto old = mod->getSavedSettingsData().get("milliseconds"); old.isOk() && old.unwrap().asBool().unwrapOr(false))
        mod->setSettingValue<std::string>("units", "Milliseconds");
}

}
