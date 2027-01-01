// Which part of a graph is shown, and how its lines are cut to fit.
//
// Plain C++ like score.hpp, so it can be tested outside the game (tests/zoom_test.cpp).
#pragma once

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace zoom {

// `from` to `to` is shown, out of `first` to `last`.
struct View {
    double first = 0, last = 1, least = 1;  // never shows less than `least`, unless there isn't more
    double from = 0, to = 1;

    View() = default;
    View(double first, double last, double least)
        : first(first), last(last), least(std::min(least, last - first)), from(first), to(last) {}

    double span() const { return to - from; }
    bool whole() const { return span() >= (last - first) * 0.999; }

    void show(double start, double width) {
        width = std::clamp(width, least, last - first);
        from = std::clamp(start, first, last - width);
        to = from + width;
    }
    void move(double by) { show(from + by, span()); }
    // A factor under 1 zooms in. `at` stays where it is on the screen.
    void zoom(double at, double factor) {
        double width = std::clamp(span() * factor, least, last - first);
        show(at - (at - from) * width / span(), width);
    }
};

struct Dot { double x = 0, y = 0; bool joined = false; };  // joined to the one before?
struct Piece { double x1, y1, x2, y2; };                   // both ends the same = a single dot

// The parts of a line that are in view, cut off exactly at the edges.
inline std::vector<Piece> cut(std::vector<Dot> const& dots, View const& v) {
    std::vector<Piece> out;
    for (size_t i = 0; i < dots.size(); ++i) {
        auto& b = dots[i];
        if (i && b.joined) {
            auto& a = dots[i - 1];
            if (b.x < v.from || a.x > v.to || b.x <= a.x) continue;
            auto at = [&](double x) { return a.y + (b.y - a.y) * (x - a.x) / (b.x - a.x); };
            double x1 = std::max(a.x, v.from), x2 = std::min(b.x, v.to);
            out.push_back({x1, at(x1), x2, at(x2)});
        } else if ((i + 1 == dots.size() || !dots[i + 1].joined) && b.x >= v.from && b.x <= v.to) {
            out.push_back({b.x, b.y, b.x, b.y});
        }
    }
    return out;
}

// Bottom and top of the scale, and how far its lines are apart.
struct Scale { double low = 0, high = 100, step = 10; };

// Fits the pieces, and `keep` with some room around it if there is one. Stays between `least` and `most`.
inline Scale fit(std::vector<Piece> const& pieces, std::optional<double> keep, double least, double most) {
    double lo = 1e9, hi = -1e9;
    for (auto& p : pieces) { lo = std::min({lo, p.y1, p.y2}); hi = std::max({hi, p.y1, p.y2}); }
    if (pieces.empty() && !keep) return {least, most, (most - least) / 4};
    if (keep) { lo = std::min(lo, *keep - 10); hi = std::max(hi, *keep + 10); }
    lo = std::clamp(lo, least, most);
    hi = std::clamp(hi, least, most);
    double range = hi - lo, step = range <= 20 ? 5 : range <= 50 ? 10 : range <= 100 ? 20 : 40;
    Scale s{std::max(least, std::floor(lo / step) * step), std::min(most, std::ceil(hi / step) * step), step};
    // A flat line still needs a scale.
    while (s.high - s.low < 2 * step) {
        if (s.high + step <= most) s.high += step;
        else if (s.low - step >= least) s.low -= step;
        else break;
    }
    return s;
}

// How many minutes apart the labels go, for at most `count` of them.
inline double minutesApart(double span, int count) {
    for (double step : {1, 2, 5, 10, 15, 30, 60, 120, 240}) if (span / step <= count) return step;
    return std::ceil(span / count / 60) * 60;
}

}
