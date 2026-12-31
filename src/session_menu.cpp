#include "session_menu.hpp"
#include "store.hpp"
#include "ui.hpp"

#include <ctime>

using namespace geode::prelude;
using namespace ui;

namespace {

constexpr float kWidth = 420.f, kHeight = 270.f;
constexpr float kGraphX = 38.f, kGraphY = 62.f, kGraphW = 368.f, kGraphH = 100.f;
constexpr float kRowH = 18.f;
constexpr int kFewRuns = 20;  // start positions with fewer runs are grey

constexpr ccColor3B kWhite = {255, 255, 255}, kGreen = {120, 230, 120}, kBlue = {110, 200, 255}, kOrange = {255, 160, 70};

std::tm localTime(long long at) {
    std::time_t t = static_cast<std::time_t>(at);
    std::tm out{};
#ifdef GEODE_IS_WINDOWS
    localtime_s(&out, &t);
#else
    localtime_r(&t, &out);
#endif
    return out;
}

std::string dateOf(long long at) {
    auto t = localTime(at);
    return fmt::format("{:04}-{:02}-{:02} {:02}:{:02}", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min);
}

std::string lengthOf(double minutes) {
    int m = static_cast<int>(std::lround(minutes));
    return m < 60 ? fmt::format("{} min", m) : fmt::format("{} h {} min", m / 60, m % 60);
}

ccColor4F solid(ccColor3B c, float alpha = 1.f) { return {c.r / 255.f * alpha, c.g / 255.f * alpha, c.b / 255.f * alpha, alpha}; }

struct Dot { double x, y; bool joined; };  // joined to the one before?
struct Line { std::vector<Dot> dots; ccColor3B color; float width; };

// Draws lines with a scale that fits them. `normal` is drawn dashed.
struct Graph {
    CCNode* on;
    double from = 0, to = 1, low = 90, high = 110;
    std::optional<double> normal;
    CCDrawNode* draw = CCDrawNode::create();

    float x(double v) const { return kGraphX + static_cast<float>((v - from) / (to - from)) * kGraphW; }
    float y(double v) const { return kGraphY + static_cast<float>((std::clamp(v, low, high) - low) / (high - low)) * kGraphH; }

    void fit(std::vector<Line> const& lines, double least, double most) {
        double lo = normal ? *normal - 10 : 1e9, hi = normal ? *normal + 10 : -1e9;
        for (auto& l : lines) for (auto& d : l.dots) { lo = std::min(lo, d.y); hi = std::max(hi, d.y); }
        double step = hi - lo > 80 ? 20 : 10;
        low = std::max(least, std::floor(lo / step) * step);
        high = std::min(most, std::ceil(hi / step) * step);
        if (high - low < step) { if (high + step <= most) high += step; else low -= step; }
    }

    void background() {
        auto back = CCLayerColor::create({0, 0, 0, 90}, kGraphW, kGraphH);
        back->setPosition({kGraphX, kGraphY});
        on->addChild(back);
        double step = high - low > 80 ? 40 : high - low > 40 ? 20 : 10;
        for (double v = std::ceil(low / step) * step; v <= high + 0.01; v += step) {
            on->addChild(text(fmt::format("{:.0f}", v), "chatFont.fnt", 0.45f, {kGraphX - 4.f, y(v)}, 1.f, 30.f, kGrey));
            if (!normal || v != *normal) draw->drawSegment({kGraphX, y(v)}, {kGraphX + kGraphW, y(v)}, 0.2f, solid(kWhite, 0.15f));
        }
        if (normal)
            for (float at = kGraphX; at < kGraphX + kGraphW - 3.f; at += 8.f)
                draw->drawSegment({at, y(*normal)}, {at + 4.f, y(*normal)}, 0.3f, solid(kWhite, 0.5f));
        on->addChild(draw, 1);
    }

    void label(double at, std::string const& s) {
        on->addChild(text(s, "chatFont.fnt", 0.45f, {x(at), kGraphY - 7.f}, 0.5f, 60.f, kGrey));
    }

    void stripe(double at) {
        auto s = CCLayerColor::create({170, 170, 170, 90}, 4.f, kGraphH);
        s->setPosition({x(at) - 2.f, kGraphY});
        on->addChild(s);
    }

    void line(Line const& l, bool dots) {
        for (size_t i = 0; i < l.dots.size(); ++i) {
            CCPoint at = {x(l.dots[i].x), y(l.dots[i].y)};
            if (i && l.dots[i].joined) draw->drawSegment({x(l.dots[i - 1].x), y(l.dots[i - 1].y)}, at, l.width, solid(l.color));
            bool alone = !l.dots[i].joined && (i + 1 == l.dots.size() || !l.dots[i + 1].joined);
            if (dots || alone) draw->drawDot(at, l.width + 1.f, solid(l.color));
        }
    }
};

class SessionMenu : public Popup {
    enum Tab { Now, History, AllTime, Influences };
    int m_tab = Now;
    size_t m_session = 0;
    CCNode* m_content = nullptr;
    CCMenu* m_menu = nullptr;
    std::optional<std::vector<score::Influence>> m_influences;  // reads every level, so only once

    // Not right away: that would delete the button that's still being clicked.
    template <class F>
    void change(F f) {
        Loader::get()->queueInMainThread([self = Ref(this), f] {
            f();
            self->refresh();
        });
    }

    static bool shown(char const* line) { return Mod::get()->getSavedValue<bool>(line, true); }

    void say(std::string const& s, float x, float y, float anchor, float maxW, ccColor3B color = kGrey, float scale = 0.5f) {
        m_content->addChild(text(s, "chatFont.fnt", scale, {x, y}, anchor, maxW, color));
    }

    void button(CCNode* sprite, CCPoint at, std::function<void()> f) {
        auto b = CCMenuItemExt::createSpriteExtra(sprite, [this, f](auto) { change(f); });
        b->setPosition(at);
        m_menu->addChild(b);
    }

    void addTabs() {
        char const* names[] = {"Session", "History", "All-time", "Influences"};
        for (int i = 0; i < 4; ++i)
            button(ButtonSprite::create(names[i], 72, true, "bigFont.fnt", i == m_tab ? "GJ_button_02.png" : "GJ_button_04.png", 22.f, 0.4f),
                {kWidth / 2 + 92.f * (i - 1.5f), 222.f}, [this, i] { m_tab = i; });
    }

    // A small number that also turns its line on and off.
    void toggle(char const* name, char const* key, std::string const& value, float x, ccColor3B color) {
        bool on = shown(key);
        auto node = CCNode::create();
        node->setContentSize({100.f, 32.f});
        node->setAnchorPoint({0.5f, 0.5f});
        auto back = CCLayerColor::create({0, 0, 0, static_cast<GLubyte>(on ? 90 : 40)}, 100.f, 32.f);
        node->addChild(back);
        node->addChild(text(value, "bigFont.fnt", 0.45f, {50.f, 21.f}, 0.5f, 90.f, on ? color : kGrey));
        node->addChild(text(on ? std::string(name) : fmt::format("{} (hidden)", name), "chatFont.fnt", 0.45f, {50.f, 7.f}, 0.5f, 94.f, on ? color : kGrey));
        button(node, {x, 189.f}, [key, on] { Mod::get()->setSavedValue(key, !on); });
    }

    void addSession() {
        auto& all = store::sessions();
        if (all.empty()) return;
        m_session = std::min(m_session, all.size() - 1);
        auto& s = all[m_session];
        bool current = m_session + 1 == all.size();
        auto sum = score::total(s);
        auto points = score::smooth(s);

        m_content->addChild(text(sum.enough() ? fmt::format("{:.0f}", sum.performance()) : "-", "bigFont.fnt", 0.8f, {kGraphX, 191.f}, 0.f, 70.f));
        say("Performance", kGraphX + 70.f, 197.f, 0.f, 90.f, kWhite, 0.55f);
        say(points.empty() ? "100 = your normal" : fmt::format("last 5 min: {:.0f}", points.back().sum.performance()), kGraphX + 70.f, 184.f, 0.f, 90.f);
        toggle("Accuracy", "show-accuracy", sum.enough() ? fmt::format("{:.0f}", sum.accuracy()) : "-", 250.f, kGreen);
        toggle("Consistency", "show-consistency", sum.hasConsistency() ? fmt::format("{:.0f}", sum.consistency()) : "learning", 355.f, kBlue);

        std::vector<Line> lines = {{{}, kGreen, 0.5f}, {{}, kBlue, 0.5f}, {{}, kWhite, 1.1f}};
        for (size_t i = 0; i < points.size(); ++i) {
            auto& p = points[i];
            bool joined = i && p.minute - points[i - 1].minute < 1.5;
            for (auto& b : s.breaks) if (i && b.at > points[i - 1].minute - 0.5 && b.at < p.minute - 0.5) joined = false;
            if (shown("show-accuracy")) lines[0].dots.push_back({p.minute, p.sum.accuracy(), joined});
            if (shown("show-consistency") && p.sum.hasConsistency())
                lines[1].dots.push_back({p.minute, p.sum.consistency(), joined && points[i - 1].sum.hasConsistency()});
            lines[2].dots.push_back({p.minute, p.sum.performance(), joined});
        }
        Graph g{m_content};
        g.to = std::max(10.0, s.played / 60);
        g.normal = 100;
        g.fit(lines, 0, 200);
        g.background();
        for (auto& b : s.breaks) g.stripe(b.at);
        for (auto& l : lines) g.line(l, false);
        double step = g.to <= 20 ? 5 : g.to <= 60 ? 10 : g.to <= 180 ? 30 : 60;
        for (double at = 0; at <= g.to; at += step) g.label(at, at == 0 ? "0 min" : fmt::format("{:.0f}", at));
        if (points.empty())
            say(current ? "Nothing to show yet. Keep playing, practice mode doesn't count." : "Too few runs for a graph.",
                kGraphX + kGraphW / 2, kGraphY + kGraphH / 2 + 12.f, 0.5f, kGraphW - 20.f, kWhite, 0.6f);

        auto tired = current ? store::tired() : std::nullopt;
        if (tired)
            say(fmt::format("{:.0f}% below your best stretch for {} min. A break could help.", tired->below, tired->minutes),
                kWidth / 2, 43.f, 0.5f, kWidth - 40.f, kOrange, 0.6f);
        else if (s.provisional())
            say("No older runs to compare with, so this is compared with how you began.", kWidth / 2, 43.f, 0.5f, kWidth - 40.f);
        else if (!s.breaks.empty())
            say("Grey stripes are breaks. 100 is how you usually play these parts.", kWidth / 2, 43.f, 0.5f, kWidth - 40.f);
        else
            say("100 is how you usually play these parts.", kWidth / 2, 43.f, 0.5f, kWidth - 40.f);

        int runs = 0;
        for (auto& m : s.minutes) runs += m.runs;
        auto when = !s.start ? std::string("This session") : current ? "This session, since " + dateOf(s.start).substr(11) : dateOf(s.start);
        say(fmt::format("{}  |  {}  |  {} run{}", when, lengthOf(s.played / 60), runs, runs == 1 ? "" : "s"), kWidth / 2, 22.f, 0.5f, 250.f, kWhite, 0.55f);
        auto arrow = [&](float x, bool next) {
            auto sprite = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
            sprite->setFlipX(next);
            sprite->setScale(0.4f);
            button(sprite, {x, 22.f}, [this, next] { m_session += next ? 1 : -1; });
        };
        if (m_session > 0) arrow(70.f, false);
        if (!current) arrow(kWidth - 70.f, true);
        auto reset = CCMenuItemExt::createSpriteExtra(ButtonSprite::create("Reset", 40, true, "bigFont.fnt", "GJ_button_06.png", 20.f, 0.4f),
            [this](auto) { askReset(); });
        reset->setPosition({kWidth - 34.f, 22.f});
        m_menu->addChild(reset);
    }

    void addHistory() {
        std::vector<Line> lines = {{{}, kGreen, 0.8f}};
        std::vector<score::Session const*> used;
        for (auto& s : store::sessions()) {
            if (s.attempts < 50) continue;
            lines[0].dots.push_back({static_cast<double>(used.size()), s.accuracy(), !used.empty()});
            used.push_back(&s);
        }
        m_content->addChild(text("Accuracy of every session", "bigFont.fnt", 0.45f, {kWidth / 2, 190.f}, 0.5f, 300.f));
        Graph g{m_content};
        g.from = -0.5;
        g.to = std::max(1.5, used.size() - 0.5);
        if (used.empty()) { g.low = 50; g.high = 100; }
        else g.fit(lines, 0, 100);
        g.background();
        g.line(lines[0], used.size() < 60);
        if (used.empty()) {
            say("No session with enough runs yet.", kWidth / 2, kGraphY + kGraphH / 2, 0.5f, kGraphW, kWhite, 0.6f);
        } else {
            g.label(0, dateOf(used.front()->start).substr(0, 10));
            if (used.size() > 1) g.label(used.size() - 1.0, dateOf(used.back()->start).substr(0, 10));
            say(fmt::format("{} session{}, latest {:.1f}", used.size(), used.size() == 1 ? "" : "s", used.back()->accuracy()),
                kWidth / 2, 40.f, 0.5f, kWidth - 40.f, kWhite, 0.55f);
        }
        say("0 to 100, like the all-time accuracy. Sessions on other start positions can't be compared as well.", kWidth / 2, 22.f, 0.5f, kWidth - 30.f);
    }

    // A list where every row has something on the left and something on the right.
    struct Row { std::string left, right; ccColor3B color; bool title = false; };
    void addList(std::vector<Row> const& rows, float x, float w, float bottom, float top) {
        float view = top - bottom, height = std::max(view, kRowH * rows.size());
        auto list = RowList::create({0, 0, w, view}, kRowH, nullptr);
        list->setPosition({x, bottom});
        auto content = list->m_contentLayer;
        content->setContentSize({w, height});
        for (size_t i = 0; i < rows.size(); ++i) {
            auto& r = rows[i];
            auto row = CCLayerColor::create(r.title ? ccColor4B{255, 255, 255, 40} : i % 2 ? ccColor4B{0, 0, 0, 90} : ccColor4B{0, 0, 0, 60}, w, kRowH);
            row->setPosition({0, height - kRowH * (i + 1)});
            row->addChild(text(r.left, "chatFont.fnt", 0.6f, {r.title ? 6.f : 12.f, kRowH / 2}, 0.f, w * 0.5f, r.title ? kWhite : r.color));
            row->addChild(text(r.right, "chatFont.fnt", 0.6f, {w - 8.f, kRowH / 2}, 1.f, w * 0.48f, r.color));
            content->addChild(row);
        }
        m_content->addChild(list);
        list->scrollToTop();
        if (height > view) {
            auto bar = Scrollbar::create(list);
            bar->setPosition({x + w + 5.f, (top + bottom) / 2});
            m_content->addChild(bar);
        }
    }

    void addAllTime() {
        auto& level = store::current();
        auto a = score::accuracy(level);
        if (!a.attempts) {
            say("No runs yet. Practice mode doesn't count.", kWidth / 2, kHeight / 2, 0.5f, kWidth - 40.f, kWhite, 0.7f);
            return;
        }
        m_content->addChild(text(fmt::format("{:.1f}", a.percent()), "bigFont.fnt", 1.1f, {82.f, 140.f}, 0.5f, 120.f, a.runs < kFewRuns ? kGrey : kGreen));
        say("Accuracy, all time", 82.f, 112.f, 0.5f, 130.f, kWhite, 0.6f);
        say(fmt::format("{} runs", a.runs), 82.f, 98.f, 0.5f, 130.f);

        std::vector<stats::Start const*> starts;
        for (auto& s : level.starts) if (!s.runs.empty()) starts.push_back(&s);
        std::stable_sort(starts.begin(), starts.end(), [](auto x, auto y) { return x->percent < y->percent; });
        std::vector<Row> rows;
        for (auto s : starts) {
            auto one = score::accuracy(*s);
            if (!one.attempts) continue;
            rows.push_back({fmt::format("from {:.1f}%  ({} run{})", s->percent, one.runs, one.runs == 1 ? "" : "s"),
                fmt::format("{:.1f}", one.percent()), one.runs < kFewRuns ? kGrey : kWhite});
        }
        addList(rows, 160.f, 238.f, 46.f, 206.f);
        say("How often you get past the places you've died at. A near miss counts for a part.", kWidth / 2, 30.f, 0.5f, kWidth - 30.f);
        say(fmt::format("Grey: fewer than {} runs", kFewRuns), kWidth / 2, 18.f, 0.5f, kWidth - 30.f);
    }

    void addInfluences() {
        if (!m_influences) m_influences = score::influences(store::allSessions(), [](long long at) { return localTime(at).tm_hour; });
        std::vector<Row> rows;
        for (auto& i : *m_influences) {
            rows.push_back({i.name, "", kWhite, true});
            for (auto& g : i.groups) {
                if (!g.enough()) { rows.push_back({g.name, "not enough data yet", kGrey}); continue; }
                double p = g.sum.performance();
                rows.push_back({g.name, fmt::format("{:.0f}  ({} sessions)", p, g.sessions), p < 95 ? kOrange : p > 105 ? kGreen : kWhite});
            }
        }
        addList(rows, 24.f, 366.f, 46.f, 206.f);
        say("Performance on all levels together, 100 is your normal. Needs 5 sessions for each.", kWidth / 2, 30.f, 0.5f, kWidth - 30.f);
        say("This shows what goes together, not what causes it.", kWidth / 2, 18.f, 0.5f, kWidth - 30.f);
    }

    void refresh() {
        if (m_content) m_content->removeFromParent();
        m_content = CCNode::create();
        m_mainLayer->addChild(m_content);
        m_menu = CCMenu::create();
        m_menu->setPosition({0, 0});
        m_content->addChild(m_menu, 2);
        addTabs();
        if (m_tab == Now) addSession();
        else if (m_tab == History) addHistory();
        else if (m_tab == AllTime) addAllTime();
        else addInfluences();
    }

    void askReset() {
        createQuickPopup("Reset Sessions", "Delete <cr>all</c> sessions of this level? The timing stats and the all-time accuracy stay. This can't be undone.",
            "Cancel", "Delete", [self = Ref(this)](auto, bool sure) {
                if (!sure) return;
                store::resetSessions();
                self->change([self] { self->m_session = 0; self->m_influences.reset(); });
            });
    }

    bool init() {
        if (!Popup::init(kWidth, kHeight)) return false;
        this->setTitle("Performance");
        if (!store::sessions().empty()) m_session = store::sessions().size() - 1;
        refresh();
        return true;
    }

public:
    static SessionMenu* create() {
        auto m = new SessionMenu();
        if (m->init()) { m->autorelease(); return m; }
        delete m;
        return nullptr;
    }
};

}

void openSessionMenu() {
    if (auto menu = SessionMenu::create()) menu->show();
}
