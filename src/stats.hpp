// The numbers behind the trend, spread, pass rate and input delay hint.
//
// Plain C++ without any Geode or GD types, so it can be tested outside the game (tests/stats_test.cpp).
//
// Everything is kept per start position. Places are told apart by how many physics ticks into the run
// they are: from the same start, a level always gets to the same place on the same tick.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <vector>

namespace stats {

constexpr double kSameSpot = 10.0;       // clicks needed within this many ticks (42 ms) are the same click
constexpr size_t kKeepDeaths = 20;       // the trend looks at this many of the latest deaths
constexpr int kMinDeaths = 5;            // no trend or pass rate from fewer than this
constexpr double kSameStart = 15.0;      // start positions this close (half a block) are the same one
constexpr int kFinished = 1'000'000'000; // "death tick" of a run that beat the level

struct Miss {
    double tick = 0;   // when the input that would have saved you was needed
    double off = 0;    // in ticks: > 0 late, < 0 early
    int death = 0;     // the tick you died on
};

// One click or release you keep missing.
struct Spot {
    bool release = false;
    float percent = 0;         // where you last died to it
    std::vector<Miss> misses;  // oldest first, at most kKeepDeaths
    int total = 0;             // every miss ever counted here
    double window = 0;         // how big the gap was the last time it was measured, in ticks. 0 = never
    bool windowOpen = false;   // at least that big

    double tick() const {
        double sum = 0;
        for (auto& m : misses) sum += m.tick;
        return misses.empty() ? 0 : sum / static_cast<double>(misses.size());
    }
};

// An input you make on most runs, whether it works out or not (see score.hpp).
struct Click {
    bool release = false;
    int player = 0;
    double tick = 0;             // when you usually make it
    double off = 0;              // how far from that you usually are, in ticks
    int hits = 0, reached = 0;   // how many runs had it, out of the ones that got there
    double normal = 0;           // `off` when the session began, 0 = not known well enough
};

// A place you've died at, and how likely it was to die there when the session began.
struct Zone { int from = 0, to = 0; double fail = 0; int deaths = 0; };
struct Normal {
    bool known = false;
    bool fresh = false;          // from the first runs of this session, for want of older ones
    int runs = 0;                // how many runs it's from
    std::vector<Zone> zones;
    double other = 0;            // deaths per tick anywhere else
};

struct Start {
    float x = 0, y = 0;
    float percent = 0;
    // How each run ended, oldest first: the tick you died on, or minus the tick you quit or
    // restarted on without dying.
    std::vector<int> runs;
    std::vector<Spot> spots;
    std::vector<Click> clicks;
    Normal normal;
};

// The first attempt after switching start positions can begin at another height, so the same x is
// enough.
inline bool sameStart(Start const& s, float x, float y) {
    float dx = std::abs(s.x - x);
    return dx < 2 || (dx < kSameStart && std::abs(s.y - y) < kSameStart);
}

struct Level {
    std::vector<Start> starts;

    Start& startAt(float x, float y, float percent) {
        for (auto& s : starts)
            if (sameStart(s, x, y)) return s;
        starts.push_back({x, y, percent, {}, {}, {}, {}});
        return starts.back();
    }
};

struct Trend {
    int count = 0, late = 0, early = 0;
    double average = 0;  // in ticks, > 0 late
    double spread = 0;   // standard deviation, in ticks
};

inline Trend trendOf(Spot const& spot) {
    Trend t;
    t.count = static_cast<int>(spot.misses.size());
    if (!t.count) return t;
    for (auto& m : spot.misses) {
        (m.off > 0 ? t.late : t.early)++;
        t.average += m.off;
    }
    t.average /= t.count;
    if (t.count > 1) {
        double sum = 0;
        for (auto& m : spot.misses) sum += (m.off - t.average) * (m.off - t.average);
        t.spread = std::sqrt(sum / (t.count - 1));
    }
    return t;
}

// Files a miss under the closest known spot, or a new one.
inline Spot& addMiss(Start& start, bool release, Miss const& miss, float percent) {
    Spot* best = nullptr;
    double bestGap = kSameSpot;
    for (auto& s : start.spots) {
        double gap = std::abs(s.tick() - miss.tick);
        if (s.release == release && gap <= bestGap) { best = &s; bestGap = gap; }
    }
    if (!best) {
        start.spots.push_back({release, percent, {}, 0, 0, false});
        best = &start.spots.back();
    }
    best->percent = percent;
    best->total++;
    best->misses.push_back(miss);
    if (best->misses.size() > kKeepDeaths) best->misses.erase(best->misses.begin());
    return *best;
}

// Puts start positions that turn out to be the same one together.
inline void mergeStarts(Level& level) {
    std::vector<Start> out;
    for (auto& s : level.starts) {
        auto into = std::find_if(out.begin(), out.end(), [&](Start const& o) { return sameStart(o, s.x, s.y); });
        if (into == out.end()) { out.push_back(std::move(s)); continue; }
        if (s.runs.size() > into->runs.size()) std::swap(*into, s);
        // The smaller one goes first, as if it was older: which one really was isn't known.
        into->runs.insert(into->runs.begin(), s.runs.begin(), s.runs.end());
        for (auto& c : s.clicks) {
            bool known = std::any_of(into->clicks.begin(), into->clicks.end(), [&](Click const& o) {
                return o.release == c.release && o.player == c.player && std::abs(o.tick - c.tick) <= kSameSpot;
            });
            if (!known) into->clicks.push_back(c);
        }
        for (auto& spot : s.spots) {
            auto same = std::find_if(into->spots.begin(), into->spots.end(), [&](Spot const& o) {
                return o.release == spot.release && std::abs(o.tick() - spot.tick()) <= kSameSpot;
            });
            if (same == into->spots.end()) { into->spots.push_back(std::move(spot)); continue; }
            same->total += spot.total;
            same->misses.insert(same->misses.begin(), spot.misses.begin(), spot.misses.end());
            if (same->misses.size() > kKeepDeaths) same->misses.erase(same->misses.begin(), same->misses.end() - kKeepDeaths);
        }
    }
    level.starts = std::move(out);
}

struct PassRate {
    int passed = 0, reached = 0;
    double percent() const { return reached ? 100.0 * passed / reached : 0; }
};

// Of the runs that got to this spot, how many got past it. The spot is the stretch where missing the
// click has killed you: dying in it counts as a fail, whatever killed you.
// `latest` only looks at the last runs that got there, 0 means all of them.
inline PassRate passRate(Start const& start, Spot const& spot, int latest) {
    PassRate r;
    if (spot.misses.empty()) return r;
    int from = spot.misses.front().death, to = from;
    for (auto& m : spot.misses) { from = std::min(from, m.death); to = std::max(to, m.death); }
    for (size_t i = start.runs.size(); i-- > 0;) {
        if (latest > 0 && r.reached >= latest) break;
        int end = start.runs[i];
        if (std::abs(end) < from) continue;
        if (std::abs(end) > to) { ++r.reached; ++r.passed; }
        else if (end > 0) ++r.reached;  // quitting right here says nothing either way
    }
    return r;
}

enum class SortBy { Percentage, Early, Late, PassRate };

inline bool fewDeaths(Spot const& spot) { return static_cast<int>(spot.misses.size()) < kMinDeaths; }

// The spots of a start position in order: by place in the level, earliest or latest first, or the
// worst pass rate first. With `fewLast`, spots with too few deaths to say much go to the end.
inline std::vector<Spot const*> sorted(Start const& start, SortBy by, int latest, bool fewLast) {
    struct Row { Spot const* spot; bool last; double key; };
    std::vector<Row> rows;
    for (auto& s : start.spots) {
        double key = by == SortBy::Percentage ? s.percent : by == SortBy::Early ? trendOf(s).average
            : by == SortBy::Late ? -trendOf(s).average : passRate(start, s, latest).percent();
        rows.push_back({&s, fewLast && fewDeaths(s), key});
    }
    std::stable_sort(rows.begin(), rows.end(), [](Row const& a, Row const& b) {
        return a.last != b.last ? b.last : a.key < b.key;
    });
    std::vector<Spot const*> out;
    for (auto& r : rows) out.push_back(r.spot);
    return out;
}

// If you're off by about the same amount at every spot, it's probably not your timing at any one of
// them. Returns that amount in ticks (> 0 late).
struct Delay { double average = 0; int spots = 0; };
inline std::optional<Delay> sameEverywhere(Level const& level) {
    std::vector<double> averages;
    for (auto& start : level.starts) {
        for (auto& spot : start.spots) {
            auto t = trendOf(spot);
            if (t.count >= kMinDeaths) averages.push_back(t.average);
        }
    }
    int n = static_cast<int>(averages.size());
    if (n < 4) return std::nullopt;
    double mean = 0;
    for (double a : averages) mean += a;
    mean /= n;
    if (std::abs(mean) < 0.5) return std::nullopt;
    double sum = 0;
    for (double a : averages) {
        if ((a > 0) != (mean > 0)) return std::nullopt;
        sum += (a - mean) * (a - mean);
    }
    if (std::sqrt(sum / (n - 1)) > std::max(0.5, std::abs(mean) * 0.4)) return std::nullopt;
    return Delay{mean, n};
}

}
