// Tests for src/zoom.hpp. Doesn't need GD or Geode:
//   cl /std:c++20 /EHsc tests\zoom_test.cpp && zoom_test
#include "../src/zoom.hpp"

#include <cstdio>
#include <random>

using namespace zoom;

static int failed = 0;
#define CHECK(x) do { if (!(x)) { ++failed; std::printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static bool near(double a, double b) { return std::abs(a - b) < 1e-6; }

int main() {
    {   // Zooming keeps the place under the mouse, moving stops at the ends
        View v(0, 60, 5);
        CHECK(v.whole());
        v.zoom(30, 0.5);
        CHECK(near(v.from, 15) && near(v.to, 45) && !v.whole());
        v.zoom(20, 0.5);
        CHECK(near((20 - v.from) / v.span(), 5 / 30.0));
        v.move(1000);
        CHECK(near(v.to, 60) && near(v.span(), 15));
        v.move(-1000);
        CHECK(near(v.from, 0) && near(v.span(), 15));
        v.zoom(3, 0.0001);
        CHECK(near(v.span(), 5));
        v.zoom(3, 1000);
        CHECK(v.whole() && near(v.from, 0) && near(v.to, 60));
        // The history with only 3 sessions: can still be zoomed in to a single one.
        View history(-0.5, 2.5, 1);
        for (int i = 0; i < 20; ++i) history.zoom(2, 0.8);
        CHECK(!history.whole() && near(history.span(), 1) && history.from <= 2 && history.to >= 2);
        View small(0, 3, 5);
        small.zoom(1, 0.1);
        CHECK(small.whole());
    }
    {   // Lines are cut at the edges, dots alone stay dots, gaps stay gaps
        std::vector<Dot> d = {{0, 0, false}, {10, 100, true}, {20, 0, true}, {30, 50, false}, {40, 70, false}, {50, 80, true}};
        View v(0, 60, 1);
        CHECK(cut(d, v).size() == 4);
        v.show(5, 10);
        auto p = cut(d, v);
        CHECK(p.size() == 2 && near(p[0].x1, 5) && near(p[0].y1, 50) && near(p[1].x2, 15) && near(p[1].y2, 50));
        v.show(2, 5);
        CHECK(cut(d, v).size() == 1 && near(cut(d, v)[0].y2, 70));
        v.show(22, 6);
        CHECK(cut(d, v).empty());
        v.show(25, 10);
        CHECK(cut(d, v).size() == 1 && near(cut(d, v)[0].x1, 30) && near(cut(d, v)[0].x2, 30));
        CHECK(cut({}, v).empty());
    }
    {   // Scale
        auto s = fit({{0, 93, 1, 104}}, std::nullopt, 0, 200);
        CHECK(near(s.low, 90) && near(s.high, 105) && near(s.step, 5));
        s = fit({{0, 130, 1, 130}}, 100, 0, 200);
        CHECK(s.low <= 90 && s.high >= 130);
        s = fit({{0, 100, 1, 100}}, std::nullopt, 0, 100);
        CHECK(near(s.high, 100) && near(s.low, 90));
        s = fit({}, std::nullopt, 0, 100);
        CHECK(near(s.low, 0) && near(s.high, 100));
        s = fit({}, 100, 0, 200);
        CHECK(near(s.low, 90) && near(s.high, 110));
    }
    {   // Whatever you do, nothing ends up outside
        std::mt19937 rng(3);
        auto random = [&](double a, double b) { return std::uniform_real_distribution<>(a, b)(rng); };
        for (int t = 0; t < 20000; ++t) {
            double last = random(10, 300);
            std::vector<Dot> d;
            for (double at = random(0, 5); at < last; at += random(0.01, 3)) d.push_back({at, random(-20, 260), random(0, 1) < 0.8});
            View v(0, last, 5);
            for (int i = 0; i < 6; ++i) { if (i % 2) v.move(random(-100, 100)); else v.zoom(random(v.from, v.to), random(0.2, 2)); }
            auto p = cut(d, v);
            auto s = fit(p, std::nullopt, 0, 200);
            bool good = v.from >= -1e-9 && v.to <= last + 1e-9 && v.span() >= 5 - 1e-9 && s.low >= 0 && s.high <= 200 && s.high > s.low;
            for (auto& q : p) good = good && q.x1 >= v.from - 1e-9 && q.x2 <= v.to + 1e-9 && q.x1 <= q.x2;
            if (!good) { CHECK(good); break; }
        }
    }
    CHECK(minutesApart(54, 8) == 10 && minutesApart(5, 8) == 1 && minutesApart(5000, 8) >= 600);
    if (failed) std::printf("%d checks failed\n", failed);
    else std::printf("all zoom checks passed\n");
    return failed != 0;
}
