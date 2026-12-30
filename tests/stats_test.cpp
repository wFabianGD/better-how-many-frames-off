// Tests for src/stats.hpp. Doesn't need GD or Geode:
//   cl /std:c++20 /EHsc tests\stats_test.cpp && stats_test
#include "../src/stats.hpp"

#include <cstdio>

using namespace stats;

static int failed = 0;
#define CHECK(x) do { if (!(x)) { ++failed; std::printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static bool near(double a, double b) { return std::abs(a - b) < 1e-6; }

int main() {
    {   // Trend and spread
        Start s;
        for (double off : {1.0, 2.0, 3.0, -2.0}) addMiss(s, false, {100, off, 120}, 10);
        CHECK(s.spots.size() == 1);
        auto t = trendOf(s.spots[0]);
        CHECK(t.count == 4 && t.late == 3 && t.early == 1);
        CHECK(near(t.average, 1.0));
        CHECK(near(t.spread, std::sqrt(14.0 / 3)));
        CHECK(near(trendOf(Spot{}).average, 0));
    }
    {   // Only the latest 20 count
        Start s;
        for (int i = 0; i < 30; ++i) addMiss(s, false, {100, i < 10 ? -5.0 : 1.0, 120}, 10);
        CHECK(s.spots[0].misses.size() == 20 && s.spots[0].total == 30);
        CHECK(trendOf(s.spots[0]).early == 0);
    }
    {   // Different clicks, and clicks and releases, are kept apart. The closest spot wins.
        Start s;
        addMiss(s, false, {100, 1, 120}, 10);
        addMiss(s, true, {100, 1, 120}, 10);
        addMiss(s, false, {115, 1, 130}, 10);
        CHECK(s.spots.size() == 3);
        CHECK(near(addMiss(s, false, {109, 1, 130}, 10).misses.front().tick, 115));
        CHECK(s.spots.size() == 3);
    }
    {   // Pass rate
        Start s;
        auto& spot = addMiss(s, false, {100, 1, 120}, 10);
        addMiss(s, false, {100, 1, 126}, 10);
        s.runs = {50, 119, 120, 123, 126, 127, kFinished, -60, -122, -300};
        auto r = passRate(s, spot, 0);
        CHECK(r.reached == 6 && r.passed == 3);
        CHECK(near(r.percent(), 50));
        r = passRate(s, spot, 3);  // the latest three that got there: -300, finished, 127
        CHECK(r.reached == 3 && r.passed == 3);
        CHECK(passRate(s, Spot{}, 0).reached == 0);
    }
    {   // Start positions are separate
        Level l;
        l.startAt(0, 105, 0).runs.push_back(5);
        l.startAt(3000, 105, 20).runs.push_back(6);
        l.startAt(3004, 100, 20).runs.push_back(7);
        CHECK(l.starts.size() == 2 && l.starts[1].runs.size() == 2);
    }
    {   // The same start position at two heights becomes one
        Level l;
        l.starts.push_back({100, 1056, 5, {7}, {}});
        l.starts.push_back({100.9f, 300, 5, {8, 9}, {}});
        l.starts.push_back({110, 300, 5, {1}, {}});
        l.starts.push_back({400, 300, 20, {2}, {}});
        addMiss(l.starts[0], false, {50, 1, 60}, 5);
        addMiss(l.starts[1], false, {52, 2, 60}, 5);
        addMiss(l.starts[1], true, {52, 2, 60}, 5);
        mergeStarts(l);
        CHECK(l.starts.size() == 2);
        CHECK((l.starts[0].runs == std::vector<int>{1, 7, 8, 9}));
        CHECK(l.starts[0].spots.size() == 2 && l.starts[0].spots[0].total == 2 && l.starts[0].spots[0].misses.size() == 2);
        CHECK(l.starts[0].y == 300);
    }
    {   // Sorting
        Start s;
        auto add = [&](double tick, double off, float percent, int n) {
            for (int i = 0; i < n; ++i) { addMiss(s, false, {tick, off, static_cast<int>(tick) + 5}, percent); s.runs.push_back(static_cast<int>(tick) + 5); }
        };
        add(300, -3, 30, 5); add(100, 2, 10, 6); add(200, 9, 20, 1); add(400, -1, 40, 5);
        auto order = [&](SortBy by, bool fewLast = true) {
            std::vector<int> out;
            for (auto p : sorted(s, by, 0, fewLast)) out.push_back(static_cast<int>(p->percent));
            return out;
        };
        CHECK((order(SortBy::Percentage) == std::vector<int>{10, 30, 40, 20}));
        CHECK((order(SortBy::Percentage, false) == std::vector<int>{10, 20, 30, 40}));
        CHECK((order(SortBy::Late, false) == std::vector<int>{20, 10, 40, 30}));
        CHECK((order(SortBy::Early) == std::vector<int>{30, 40, 10, 20}));
        CHECK((order(SortBy::Late) == std::vector<int>{10, 40, 30, 20}));  // 20 has one death: last
        CHECK((order(SortBy::PassRate) == std::vector<int>{40, 30, 10, 20}));
    }
    {   // Off by the same everywhere
        auto make = [](std::vector<double> offs, int deaths) {
            Level l;
            auto& s = l.startAt(0, 0, 0);
            for (size_t i = 0; i < offs.size(); ++i)
                for (int n = 0; n < deaths; ++n) addMiss(s, false, {100.0 * (i + 1), offs[i], 0}, 0);
            return sameEverywhere(l);
        };
        auto d = make({1.5, 1.7, 1.4, 1.8}, 5);
        CHECK(d && near(d->average, 1.6) && d->spots == 4);
        CHECK(make({-2, -2.2, -1.9, -2}, 5)->average < 0);
        CHECK(!make({1.5, 1.7, 1.4}, 5));         // too few spots
        CHECK(!make({1.5, 1.7, 1.4, 1.8}, 4));    // too few deaths
        CHECK(!make({1.5, 1.7, 1.4, -1.8}, 5));   // not all the same way
        CHECK(!make({0.5, 6, 1, 3}, 5));          // all late, but by very different amounts
        CHECK(!make({0.1, 0.2, 0.1, 0.2}, 5));    // too small to matter
    }
    std::printf(failed ? "%d checks failed\n" : "all stats checks passed\n", failed);
    return failed != 0;
}
