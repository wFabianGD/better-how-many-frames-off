// Tests for src/score.hpp. Doesn't need GD or Geode:
//   cl /std:c++20 /EHsc tests\score_test.cpp && score_test
#include "../src/score.hpp"

#include <cstdio>
#include <random>

using namespace score;

static int failed = 0;
#define CHECK(x) do { if (!(x)) { ++failed; std::printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static bool near(double a, double b, double by = 1e-6) { return std::abs(a - b) < by; }

// `minutes` minutes that each have `fails` fails where 10 would be normal.
static void play(Session& s, int minutes, int fails) {
    for (int i = 0; i < minutes; ++i) {
        for (int k = 0; k < fails; ++k) addRun(s, {1, 10.0 / fails, 2, 0, 0});
        addFrame(s, 60, false);
        noteTime(s, s.last + 60);
    }
}

int main() {
    {   // The scale: half as many fails are always 10 points more
        CHECK(near(stretched(0, 0), 0) && near(stretched(7, 7), 0) && near(stretched(0, 1e9), 100));
        for (double share : {0.5, 0.2, 0.05, 0.01})
            CHECK(near(stretched(1e6 * share / 2, 1e6) - stretched(1e6 * share, 1e6), 10, 0.01));
        CHECK(stretched(0, 10) < 50);
    }
    {   // Accuracy: 2 of 4 got past
        Start s;
        s.runs = {-500, 100, 101, stats::kFinished};
        auto a = accuracy(s);
        double f = std::pow(0.5, 1 / kRunHalfLife);
        CHECK(a.runs == 4 && near(a.attempts, 1 + f + f * f + f * f * f) && near(a.fails, f + f * f));
        CHECK(accuracy(Start{}).attempts == 0 && !bestAccuracy(s));
        // How far off a miss was doesn't change the score, it's a number of its own.
        stats::addMiss(s, false, {95, 2.0, 100}, 10);
        stats::addMiss(s, false, {95, -1.0, 101}, 10);
        CHECK(near(accuracy(s).percent(), a.percent()));
        stats::Level level;
        CHECK(!averageMiss(level));
        level.starts = {s, s};
        CHECK(near(*averageMiss(level), 1.5));
        CHECK(near(accuracy(level).attempts, 2 * a.attempts) && accuracy(level).runs == 8);
        // Quitting before or at the place says nothing about it.
        Start quit = s;
        quit.runs.insert(quit.runs.begin(), {-100, -50});
        CHECK(near(accuracy(quit).attempts, a.attempts));
        // One death somewhere new is a fail, not a whole new place you always got past.
        Start once = s;
        once.runs.insert(once.runs.begin(), 300);
        CHECK(accuracy(once).percent() < a.percent() + 5 && accuracy(once).attempts < a.attempts + 2.01);
    }
    {   // Someone who starts dying half as often gains about 10 points, and the best value remembers it
        std::mt19937 random(3);
        auto play = [&](Start& s, int runs, double fail) {
            std::uniform_real_distribution<double> chance(0, 1);
            for (int i = 0; i < runs; ++i) {
                int end = stats::kFinished;
                for (int place = 1; place <= 15 && end == stats::kFinished; ++place) if (chance(random) < fail) end = place * 50;
                s.runs.push_back(end);
            }
        };
        Start s;
        play(s, 1500, 0.12);
        double before = accuracy(s).percent();
        CHECK(near(before, 30.6, 2));
        play(s, 1500, 0.06);
        double after = accuracy(s).percent();
        CHECK(near(after - before, 10, 2.5));
        play(s, 1500, 0.2);
        CHECK(accuracy(s).percent() < after - 12 && *bestAccuracy(s) >= after - 1 && *bestAccuracy(s) < after + 4);
    }
    {   // Zones: close deaths are one place, but not an endless one
        Start s;
        s.runs = {100, 105, 112, 300, stats::kFinished, -200};
        auto z = zonesOf(s);
        CHECK(z.size() == 2 && z[0].from == 100 && z[0].to == 112 && z[0].deaths == 3);
        s.runs.clear();
        for (int i = 0; i < 20; ++i) s.runs.push_back(100 + 8 * i);
        CHECK(zonesOf(s).size() > 3);
    }
    {   // Normal value: needs enough runs, doesn't change with later ones, playing the same is 100
        Start s;
        for (int i = 0; i < kNormalRuns - 1; ++i) s.runs.push_back(i % 2 ? 100 : 400);
        setNormal(s);
        CHECK(!s.normal.known && scoreRun(s, 100, 100).expected == 0);
        for (int i = 0; i < 401; ++i) s.runs.push_back(i % 2 ? 400 : 100);
        setNormal(s);
        CHECK(s.normal.known && s.normal.zones.size() == 2);
        CHECK(near(s.normal.zones[0].fail, 0.5, 0.02) && near(s.normal.zones[1].fail, 1));
        auto before = s.normal.zones[0].fail;
        s.runs.insert(s.runs.end(), 50, 100);
        fillNormal(s);
        CHECK(s.normal.zones[0].fail == before);
        double expected = 0;
        int fails = 0;
        for (int i = 0; i < 100; ++i) {
            auto r = scoreRun(s, i % 2 ? 400 : 100, 200);
            expected += r.expected;
            fails += r.fails;
        }
        CHECK(near(expected / fails, 1, 0.03));
        // Quitting isn't failing.
        CHECK(scoreRun(s, -200, 200).fails == 0 && scoreRun(s, stats::kFinished, 500).fails == 0);
        CHECK(near(scoreRun(s, -100, 100).expected, 0));
        CHECK(scoreRun(s, 100, 100).attempts == 1 && scoreRun(s, 400, 400).attempts == 2 && scoreRun(s, 250, 250).attempts == 2);
        // Coming back to a session: the same normal value from the same number of runs.
        int count = s.normal.runs;
        normalFrom(s, count);
        CHECK(near(s.normal.zones[0].fail, before) && !s.normal.fresh);
        Start fresh;
        for (int i = 0; i < kNormalRuns; ++i) { fresh.runs.push_back(100); fillNormal(fresh); }
        CHECK(fresh.normal.known && fresh.normal.fresh);
    }
    {   // Clicks: the same ones are found again, spam isn't, twice the spread is half the consistency
        std::mt19937 rng(1);
        std::normal_distribution<double> gauss;
        Start s;
        auto run = [&](double spread, bool spam) {
            std::vector<Input> in;
            for (int c = 0; c < 10; ++c) {
                in.push_back({100.0 + 60 * c + spread * gauss(rng), false, 0});
                in.push_back({120.0 + 60 * c + spread * gauss(rng), true, 0});
            }
            if (spam) in.push_back({30.0 + rng() % 60, false, 0});
            RunScore r;
            learnClicks(s, in, 720, r);
            fillNormal(s);
            return r;
        };
        for (int i = 0; i < 100; ++i) run(1.5, i % 4 == 0);
        int used = 0;
        for (auto& c : s.clicks) used += usable(c);
        CHECK(used == 20);
        CHECK(s.clicks.size() < 30);
        setNormal(s);
        Sum same, wide;
        for (int i = 0; i < 200; ++i) { auto r = run(1.5, false); same.clicks += r.clicks; same.off += r.off; }
        CHECK(near(same.consistency(), 100, 5));
        setNormal(s);
        for (int i = 0; i < 40; ++i) { auto r = run(3.0, false); wide.clicks += r.clicks; wide.off += r.off; }
        CHECK(near(wide.consistency(), 50, 6));
        // The other player, or a release, is another click. So is anything right before the end.
        Start other;
        RunScore r;
        learnClicks(other, {{100, false, 0}, {101, true, 0}, {102, false, 1}, {395, false, 0}}, 400, r);
        CHECK(other.clicks.size() == 3 && r.clicks == 0);
        learnClicks(other, {{104, false, 0}}, 105, r);
        CHECK(other.clicks[0].hits == 1 && other.clicks[0].reached == 1);
        // One press can't count as two clicks.
        Start two;
        learnClicks(two, {{100, false, 0}, {106, false, 0}}, 400, r);
        learnClicks(two, {{103, false, 0}}, 400, r);
        CHECK(two.clicks.size() == 2 && two.clicks[0].hits + two.clicks[1].hits == 3);
    }
    {   // Sessions: continued within 10 minutes, breaks from 2 minutes on
        Session s;
        noteTime(s, 1000);
        CHECK(s.start == 1000 && s.breaks.empty());
        CHECK(resumes(s, 1000 + kNewSession) && !resumes(s, 1001 + kNewSession) && !resumes(s, 900));
        addFrame(s, 90, true);
        noteTime(s, 1000 + kBreak - 1);
        CHECK(s.breaks.empty());
        noteTime(s, s.last + 300);
        CHECK(s.breaks.size() == 1 && near(s.breaks[0].at, 1.5) && near(s.breaks[0].minutes, 5));
        noteTime(s, 5);
        CHECK(s.breaks.size() == 1);
        addRun(s, {1, 0.5, 1, 0, 0});
        CHECK(near(s.accuracy(), 0) && !s.provisional());
        Session good = s;
        good.attempts = 100;
        good.fails = 10;
        CHECK(near(good.accuracy(), stretched(10, 100)));
        noteTime(s, s.last + 200);
        noteTime(s, s.last + 200);
        CHECK(s.breaks.size() == 1 && near(s.breaks[0].minutes, 5 + 400 / 60.0));
        CHECK(s.minutes.size() == 2 && s.minutes[0].stutters == 1 && s.minutes[1].at == 1 && s.minutes[1].fails == 1);
    }
    {   // The graph: normal is 100, more fails is lower, nothing without data or across a break
        Session s;
        noteTime(s, 1000);
        play(s, 10, 10);
        CHECK(near(total(s).performance(), 100));
        noteTime(s, s.last + 600);
        play(s, 5, 20);
        auto p = smooth(s);
        CHECK(p.size() == 15);
        CHECK(near(p[9].sum.performance(), 100));
        CHECK(near(p[10].sum.accuracy(), 100 * 12 / 22.0));
        Session empty;
        noteTime(empty, 1000);
        for (int i = 0; i < 5; ++i) { addRun(empty, {0, 0.1, 0, 0, 0}); addFrame(empty, 60, false); }
        CHECK(smooth(empty).empty());
    }
    {   // The break hint: only after a clear drop, and not again right after a break
        Session s;
        noteTime(s, 1000);
        play(s, 30, 10);
        CHECK(!needsBreak(s, Sensitivity::High));
        play(s, 15, 20);
        auto t = needsBreak(s, Sensitivity::Low);
        CHECK(t && t->below > 40 && t->minutes >= 10);
        noteTime(s, s.last + 600);
        play(s, 15, 20);
        CHECK(!needsBreak(s, Sensitivity::High));
    }
    {   // Influences: worse after half an hour, and only with enough sessions
        std::vector<Session> all;
        for (int i = 0; i < 6; ++i) {
            Session s;
            noteTime(s, 1000);
            play(s, 30, 10);
            play(s, 20, 20);
            all.push_back(s);
        }
        all.push_back(all[0]);
        all.back().fresh = 1e9;
        auto in = influences(all, [](long long) { return 13; });
        CHECK(in[0].groups[0].enough() && in[0].groups[0].sessions == 6);
        CHECK(near(in[0].groups[1].sum.accuracy(), 100, 1) && near(in[0].groups[2].sum.accuracy(), 50, 1));
        CHECK(!in[0].groups[3].enough());
        CHECK(in[2].groups[2].sessions == 6 && in[2].groups[0].sessions == 0);
        all.resize(4);
        CHECK(!influences(all, [](long long) { return 13; })[0].groups[0].enough());
    }
    if (failed) std::printf("%d checks failed\n", failed);
    else std::printf("all score checks passed\n");
    return failed != 0;
}
