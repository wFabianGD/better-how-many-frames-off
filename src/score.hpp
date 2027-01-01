// The numbers behind the accuracy score and the session graph.
//
// Plain C++ like stats.hpp, so it can be tested outside the game (tests/score_test.cpp).
//
// Accuracy (all time) goes from 0 to 100. Everything about a session is compared with what's normal
// for you at the same places instead: 100 = like always, 120 = 20% better.
#pragma once

#include "stats.hpp"

#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace score {

using stats::Click;
using stats::Normal;
using stats::Start;
using stats::Zone;

constexpr double kTPS = 240;
constexpr double kPerHalving = 10;      // points on the accuracy scale for dying half as often
constexpr int kBestFrom = 50;           // no best value from fewer runs
constexpr int kNormalRuns = 20;         // no normal value for a start position from fewer runs
constexpr double kRunHalfLife = 200;    // a run this many runs ago counts half
constexpr int kMinHits = 10;            // no consistency for a click you've made fewer times
constexpr double kMinShare = 0.5;       // or in a smaller part of the runs: that's spam, not timing
constexpr double kMinNormalOff = 0.1;   // in ticks, so a perfect macro doesn't divide by zero
constexpr int kMinClicks = 100;         // no session consistency from fewer clicks
constexpr double kMinFails = 8;         // no point on the graph from fewer expected fails
constexpr int kSmoothMinutes = 5, kMaxSmoothMinutes = 10;
constexpr long long kBreak = 120;       // seconds without playing that count as a break
constexpr long long kNewSession = 600;  // seconds away from the level until it's a new session

struct Input { double tick = 0; bool release = false; int player = 0; };

// ---------- Where you die ----------

inline double lengthOf(int run, int last) { return run == stats::kFinished ? last : std::abs(run); }

// The places you've died at, from every run: deaths close together are one place. Not wider than 30
// ticks, or a busy part would become one huge place.
inline std::vector<Zone> zonesOf(Start const& start) {
    std::vector<int> deaths;
    for (int r : start.runs) if (r > 0 && r != stats::kFinished) deaths.push_back(r);
    std::sort(deaths.begin(), deaths.end());
    std::vector<Zone> out;
    for (int d : deaths) {
        if (!out.empty() && d - out.back().to <= stats::kSameSpot && d - out.back().from <= 30) out.back().to = d;
        else out.push_back({d, d, 0, 0});
        out.back().deaths++;
    }
    return out;
}

// ---------- All-time accuracy ----------

// The scale for the accuracy: 0 = you die every time you get to a place you've died at, and dying half
// as often is always kPerHalving points more. As a plain percentage everything would be between 90
// and 99. The half keeps a few lucky runs from being a perfect score.
inline double stretched(double fails, double attempts) {
    if (attempts <= 0) return 0;
    return std::clamp(-kPerHalving * std::log2((fails + 0.5) / (attempts + 0.5)), 0.0, 100.0);
}

struct Accuracy {
    double fails = 0, attempts = 0;  // newer runs count more, so these aren't whole numbers
    int runs = 0;
    double percent() const { return stretched(fails, attempts); }
};

// How often you die at the places you've died at, after the first `count` runs. Like for the sessions,
// a place you died at only once counts for that death, but not for every time you got past it: or
// every death somewhere new would make the score better.
inline Accuracy accuracyAfter(std::vector<int> const& runs, std::vector<Zone> const& zones, int count) {
    Accuracy out;
    out.runs = count;
    double weight = 1, fade = std::pow(0.5, 1 / kRunHalfLife);
    for (int i = count; i-- > 0; weight *= fade) {
        int r = runs[i];
        for (auto& z : zones) {
            if (std::abs(r) < z.from) break;
            bool past = std::abs(r) > z.to;
            if (past ? z.deaths > 1 : r > 0) out.attempts += weight;
            if (!past && r > 0) out.fails += weight;
        }
    }
    return out;
}

inline Accuracy accuracy(Start const& start) {
    return accuracyAfter(start.runs, zonesOf(start), static_cast<int>(start.runs.size()));
}

inline Accuracy accuracy(stats::Level const& level) {
    Accuracy out;
    for (auto& s : level.starts) {
        auto a = accuracy(s);
        out.fails += a.fails;
        out.attempts += a.attempts;
        out.runs += a.runs;
    }
    return out;
}

// The best the accuracy has ever been here. Always looks at the places known today, so finding new ones
// doesn't look like getting better.
inline std::optional<double> bestAccuracy(Start const& start) {
    int n = static_cast<int>(start.runs.size());
    if (n < kBestFrom) return std::nullopt;
    auto zones = zonesOf(start);
    double best = accuracyAfter(start.runs, zones, n).percent();
    for (int count = kBestFrom, step = std::max(10, n / 40); count < n; count += step)
        best = std::max(best, accuracyAfter(start.runs, zones, count).percent());
    return best;
}

// How far off your measured misses are on average, in ticks. Only the latest ones of each place are kept.
inline std::optional<double> averageMiss(stats::Level const& level) {
    double sum = 0;
    int count = 0;
    for (auto& start : level.starts)
        for (auto& spot : start.spots)
            for (auto& m : spot.misses) { sum += std::abs(m.off); ++count; }
    if (!count) return std::nullopt;
    return sum / count;
}

// ---------- What's normal for you ----------

inline bool usable(Click const& c) { return c.hits >= kMinHits && c.hits >= c.reached * kMinShare; }

// How far off is normal for this click. The last part makes up for averages of only a few hits, which
// would otherwise make later runs look worse than they are.
inline double normalOff(Click const& c) { return std::max(c.off, kMinNormalOff) * (1 + 0.57 / std::min(c.hits, 50)); }

// Works out how you usually get through here, from the first `count` runs.
inline void normalFrom(Start& to, int count) {
    to.normal = {};
    if (count < kNormalRuns || count > static_cast<int>(to.runs.size())) return;
    Start start;
    start.runs.assign(to.runs.begin(), to.runs.begin() + count);
    auto zones = zonesOf(start);
    int last = 0;
    for (int r : start.runs) if (r != stats::kFinished) last = std::max(last, std::abs(r));
    struct Sum { double fails = 0, reached = 0; };
    std::vector<Sum> sums(zones.size());
    double ticks = 0, other = 0, weight = 1, fade = std::pow(0.5, 1 / kRunHalfLife);
    for (size_t i = start.runs.size(); i-- > 0; weight *= fade) {
        int r = start.runs[i];
        ticks += weight * lengthOf(r, last);
        for (size_t k = 0; k < zones.size() && std::abs(r) >= zones[k].from; ++k) {
            if (std::abs(r) > zones[k].to) sums[k].reached += weight;
            else if (r > 0) { sums[k].reached += weight; sums[k].fails += weight; }
        }
    }
    for (size_t k = 0; k < zones.size(); ++k) {
        // A place you died at once says little about that place, but something about how often you
        // die where you never did before.
        if (zones[k].deaths < 2) { other += sums[k].fails; continue; }
        auto z = zones[k];
        z.fail = sums[k].reached > 0 ? sums[k].fails / sums[k].reached : 0;
        to.normal.zones.push_back(z);
    }
    to.normal.other = ticks > 0 ? other / ticks : 0;
    to.normal.known = true;
    to.normal.runs = count;
}

// Remembers how you usually do here, to compare a new session with.
inline void setNormal(Start& start) {
    for (auto& c : start.clicks) c.normal = usable(c) ? normalOff(c) : 0;
    normalFrom(start, static_cast<int>(start.runs.size()));
}

// What wasn't known when the session began is compared with the first runs of the session instead.
// Call after every run.
inline void fillNormal(Start& start) {
    if (!start.normal.known) {
        normalFrom(start, static_cast<int>(start.runs.size()));
        start.normal.fresh = true;
    }
    for (auto& c : start.clicks) if (c.normal == 0 && usable(c)) c.normal = normalOff(c);
}

// ---------- One run ----------

struct RunScore {
    int fails = 0;
    double expected = 0;  // how many fails would have been normal for getting this far
    int attempts = 0;     // places you've died at that you got to
    int clicks = 0;
    double off = 0;       // sum over the clicks: how far off your usual moment, 1 = as far as normal
};

// `length` is how many ticks the run took, for runs that beat the level.
inline RunScore scoreRun(Start const& start, int end, int length) {
    RunScore out;
    if (!start.normal.known) return out;
    out.fails = end > 0 && end != stats::kFinished;
    bool known = false;
    for (auto& z : start.normal.zones) {
        if (std::abs(end) < z.from) break;
        if (std::abs(end) <= z.to && end < 0) break;
        out.expected += z.fail;
        ++out.attempts;
        known = known || std::abs(end) <= z.to;
    }
    if (out.fails && !known) ++out.attempts;  // died somewhere new
    out.expected += start.normal.other * length;
    return out;
}

// Files the clicks of a run under the ones you usually make, and learns from them. Adds how far off
// your usual moments they were to `into`.
inline void learnClicks(Start& start, std::vector<Input> const& inputs, int length, RunScore& into) {
    // The last inputs before the end are left out: some never happened because you were already dead.
    double until = length - stats::kSameSpot;
    size_t known = start.clicks.size();
    struct Pair { double gap; size_t input, click; };
    std::vector<Pair> pairs;
    for (size_t i = 0; i < inputs.size(); ++i) {
        if (inputs[i].tick < 0 || inputs[i].tick > length) continue;
        for (size_t c = 0; c < known; ++c) {
            auto& click = start.clicks[c];
            double gap = std::abs(click.tick - inputs[i].tick);
            if (gap <= stats::kSameSpot && click.tick <= until && click.release == inputs[i].release && click.player == inputs[i].player)
                pairs.push_back({gap, i, c});
        }
    }
    std::sort(pairs.begin(), pairs.end(), [](Pair const& a, Pair const& b) { return a.gap < b.gap; });
    std::vector<char> usedInput(inputs.size()), usedClick(known);
    for (auto& c : start.clicks) if (c.tick <= until) ++c.reached;
    for (auto& p : pairs) {
        if (usedInput[p.input] || usedClick[p.click]) continue;
        usedInput[p.input] = usedClick[p.click] = 1;
        auto& c = start.clicks[p.click];
        if (c.normal > 0) { ++into.clicks; into.off += p.gap / c.normal; }
        // An average that slowly forgets, so it follows you when you change how you play.
        ++c.hits;
        double share = std::max(1.0 / c.hits, 0.02);
        c.off += (p.gap - c.off) * (c.hits == 2 ? 1 : share);  // the first time there was nothing to be off from
        c.tick += (inputs[p.input].tick - c.tick) * share;
    }
    for (size_t i = 0; i < inputs.size(); ++i)
        if (!usedInput[i] && inputs[i].tick >= 0 && inputs[i].tick <= until)
            start.clicks.push_back({inputs[i].release, inputs[i].player, inputs[i].tick, 0, 1, 1, 0});
    // Forget one-offs, or spam would fill the list.
    std::erase_if(start.clicks, [](Click const& c) { return c.reached >= 20 && c.hits < c.reached * 0.2; });
}

// ---------- Sessions ----------

struct Minute {
    int at = 0;  // minutes played before this one
    int runs = 0, fails = 0;
    double expected = 0;
    int clicks = 0;
    double off = 0;
    double seconds = 0;  // played in this minute, for the FPS
    int frames = 0, stutters = 0;
};

struct Pause { double at = 0; double minutes = 0; };  // after how many minutes of playing, how long

struct Session {
    long long start = 0, last = 0;  // Unix time
    double played = 0;              // seconds
    double fresh = 0;               // expected fails that are only known from this session
    int attempts = 0, fails = 0;    // for the accuracy from 0 to 100
    double missSum = 0;             // how far off the measured misses were together, in ticks
    int missCount = 0;
    std::vector<Minute> minutes;
    std::vector<Pause> breaks;

    // Mostly compared with its own beginning, because there was nothing from before?
    bool provisional() const {
        double all = 0;
        for (auto& m : minutes) all += m.expected;
        return fresh > all / 2;
    }
    // On the same scale as the all-time accuracy, but only for this session.
    double accuracy() const { return stretched(fails, attempts); }
};

inline Minute& minuteNow(Session& s) {
    int at = static_cast<int>(s.played / 60);
    if (s.minutes.empty() || s.minutes.back().at != at) {
        s.minutes.push_back({});
        s.minutes.back().at = at;
    }
    return s.minutes.back();
}

inline bool resumes(Session const& s, long long now) { return now >= s.last && now - s.last <= kNewSession; }

// Call before counting anything new, with the current time.
inline void noteTime(Session& s, long long now) {
    if (!s.start) s.start = s.last = now;
    // The clock can be set back: that's not a break.
    if (now - s.last >= kBreak && s.played > 0) {
        double minutes = (now - s.last) / 60.0;
        // Pausing, leaving and coming back is one break.
        if (!s.breaks.empty() && s.breaks.back().at == s.played / 60) s.breaks.back().minutes += minutes;
        else s.breaks.push_back({s.played / 60, minutes});
    }
    s.last = now;
}

inline void addFrame(Session& s, double seconds, bool stutter) {
    auto& m = minuteNow(s);
    s.played += seconds;
    m.seconds += seconds;
    ++m.frames;
    m.stutters += stutter;
}

inline void addRun(Session& s, RunScore const& r, bool fresh = false) {
    if (fresh) s.fresh += r.expected;
    s.attempts += r.attempts;
    s.fails += r.fails;
    auto& m = minuteNow(s);
    ++m.runs;
    m.fails += r.fails;
    m.expected += r.expected;
    m.clicks += r.clicks;
    m.off += r.off;
}

// A few minutes put together.
struct Sum {
    double expected = 0, off = 0;
    int fails = 0, clicks = 0;

    void add(Minute const& m) {
        expected += m.expected;
        off += m.off;
        fails += m.fails;
        clicks += m.clicks;
    }
    bool enough() const { return expected >= kMinFails; }
    bool hasConsistency() const { return clicks >= kMinClicks; }
    // The 2 keeps a lucky or unlucky moment from looking like a huge change.
    double accuracy() const { return 100 * (expected + 2) / (fails + 2); }
    double consistency() const { return off > 0 ? 100 * clicks / off : 100; }
    double performance() const { return hasConsistency() ? std::sqrt(accuracy() * consistency()) : accuracy(); }
    // How much the logarithm of the performance varies by chance alone.
    double noise() const {
        double a = 1 / (fails + 2.0);
        if (!hasConsistency()) return std::sqrt(a);
        return 0.5 * std::sqrt(a + 2.0 / clicks);
    }
};

inline Sum total(Session const& s) {
    Sum out;
    for (auto& m : s.minutes) out.add(m);
    return out;
}

struct Point { double minute = 0; Sum sum; };

// The graph: for every minute, the last few put together. Goes further back if that's not enough to
// say anything, but never past a break. Minutes without enough are left out.
inline std::vector<Point> smooth(Session const& s) {
    std::vector<Point> out;
    for (size_t i = 0; i < s.minutes.size(); ++i) {
        double end = s.minutes[i].at + 1;
        double from = 0;
        for (auto& b : s.breaks) if (b.at < end - 0.5) from = std::max(from, b.at);
        Sum sum;
        for (size_t k = i + 1; k-- > 0;) {
            auto& m = s.minutes[k];
            double age = end - m.at;
            if (m.at + 0.5 < from || age > kMaxSmoothMinutes || (age > kSmoothMinutes && sum.enough())) break;
            sum.add(m);
        }
        if (sum.enough()) out.push_back({end, sum});
    }
    return out;
}

enum class Sensitivity { Low, Medium, High };

struct Tired { double below = 0; int minutes = 0; };  // percent below your best stretch, for how long

// Are you clearly worse than earlier in this session? Compares the last minutes with the best stretch
// since the last break, and only counts what luck can't explain. Has to stay that way for a bit.
inline std::optional<Tired> needsBreak(Session const& s, Sensitivity how) {
    constexpr int kStretch = 10, kRecent = 8, kHold = 3;
    double limit = how == Sensitivity::Low ? 4.0 : how == Sensitivity::Medium ? 3.3 : 2.9;
    double drop = how == Sensitivity::Low ? 0.20 : how == Sensitivity::Medium ? 0.15 : 0.10;
    double from = s.breaks.empty() ? 0 : s.breaks.back().at;
    std::vector<Minute const*> m;
    for (auto& x : s.minutes) if (x.at + 0.5 >= from) m.push_back(&x);
    int n = static_cast<int>(m.size());

    auto check = [&](int end) -> std::optional<Tired> {
        if (end < kStretch + kRecent) return std::nullopt;
        Sum recent;
        for (int i = end - kRecent; i < end; ++i) recent.add(*m[i]);
        if (!recent.enough()) return std::nullopt;
        std::optional<Tired> worst;
        double score = limit;
        for (int i = 0; i + kStretch <= end - kRecent; ++i) {
            Sum best;
            for (int k = i; k < i + kStretch; ++k) best.add(*m[k]);
            if (!best.enough()) continue;
            bool both = best.hasConsistency() && recent.hasConsistency();
            double was = both ? best.performance() : best.accuracy(), now = both ? recent.performance() : recent.accuracy();
            double less = 1 - now / was;
            double noise = both ? std::hypot(best.noise(), recent.noise()) : std::sqrt(1 / (best.fails + 2.0) + 1 / (recent.fails + 2.0));
            double z = std::log(was / now) / noise;
            if (less >= drop && z >= score) { score = z; worst = Tired{100 * less, kRecent}; }
        }
        return worst;
    };
    auto now = check(n);
    if (!now) return std::nullopt;
    int held = 1;
    while (held < n && check(n - held)) ++held;
    if (held < kHold) return std::nullopt;
    now->minutes += held - 1;
    return now;
}

// ---------- What it depends on ----------

// The same thing under different conditions, over many sessions.
struct Group {
    std::string name;
    int sessions = 0;
    Sum sum;
    bool enough() const { return sessions >= 5 && sum.expected >= 30; }
};

struct Influence { std::string name; std::vector<Group> groups; };

// `hourOf` turns a Unix time into the local hour. Only sessions with a real normal value count.
template <class F>
std::vector<Influence> influences(std::vector<Session> const& sessions, F&& hourOf) {
    std::vector<Influence> out = {
        {"Time played", {{"0-15 min"}, {"15-30 min"}, {"30-60 min"}, {"60-90 min"}, {"over 90 min"}}},
        {"Around breaks", {{"10 min before"}, {"10 min after"}}},
        {"Time of day", {{"night (0-6)"}, {"morning (6-12)"}, {"afternoon (12-18)"}, {"evening (18-24)"}}},
        {"FPS", {{"like usual"}, {"over 10% lower"}}},
        {"Stutters", {{"none"}, {"at least one a minute"}}},
    };
    for (auto& s : sessions) {
        if (s.provisional()) continue;
        std::vector<std::vector<Sum>> mine;
        for (auto& i : out) mine.emplace_back(i.groups.size());
        std::vector<double> fps;
        for (auto& m : s.minutes) if (m.seconds > 10) fps.push_back(m.frames / m.seconds);
        double usual = 0;
        if (!fps.empty()) {
            std::nth_element(fps.begin(), fps.begin() + fps.size() / 2, fps.end());
            usual = fps[fps.size() / 2];
        }
        for (auto& m : s.minutes) {
            mine[0][m.at < 15 ? 0 : m.at < 30 ? 1 : m.at < 60 ? 2 : m.at < 90 ? 3 : 4].add(m);
            double away = 0;
            for (auto& b : s.breaks) {
                double gap = m.at + 0.5 - b.at;
                if (gap < 0) { if (gap > -10) mine[1][0].add(m); break; }
                away += b.minutes;
            }
            for (size_t b = s.breaks.size(); b-- > 0;) {
                double gap = m.at + 0.5 - s.breaks[b].at;
                if (gap < 0) continue;
                if (gap < 10) mine[1][1].add(m);
                break;
            }
            int hour = hourOf(s.start + static_cast<long long>((m.at + away) * 60));
            mine[2][std::clamp(hour / 6, 0, 3)].add(m);
            if (m.seconds > 10 && usual > 0) {
                mine[3][m.frames / m.seconds < usual * 0.9 ? 1 : 0].add(m);
                mine[4][m.stutters > 0 ? 1 : 0].add(m);
            }
        }
        for (size_t i = 0; i < out.size(); ++i)
            for (size_t k = 0; k < out[i].groups.size(); ++k) {
                auto& to = out[i].groups[k];
                auto& x = mine[i][k];
                if (x.expected <= 0) continue;
                ++to.sessions;
                to.sum.expected += x.expected;
                to.sum.fails += x.fails;
                to.sum.clicks += x.clicks;
                to.sum.off += x.off;
            }
    }
    return out;
}

}
