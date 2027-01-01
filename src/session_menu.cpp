#include "session_menu.hpp"
#include "graph.hpp"
#include "store.hpp"
#include "ui.hpp"

#include <ctime>

using namespace geode::prelude;
using namespace ui;

namespace {

constexpr float kWidth = 420.f, kHeight = 270.f;
constexpr float kGraphX = 38.f, kGraphY = 62.f, kGraphW = 368.f, kGraphH = 100.f;
constexpr float kRowH = 18.f;
constexpr int kFewRuns = 50;  // start positions with fewer runs are grey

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

class SessionMenu : public Popup {
    enum Tab { Now, History, AllTime, Influences };
    int m_tab = Now;
    size_t m_session = 0;
    CCNode* m_content = nullptr;
    CCMenu* m_menu = nullptr;
    CCNode* m_showAll = nullptr;  // only there while zoomed in
    std::string m_graph;  // which graph `m_view` belongs to
    zoom::View m_view;    // stays when the menu is drawn again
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

    void addGraph(std::string const& which, GraphData data, zoom::View whole) {
        if (m_graph == which) whole.show(m_view.from, m_view.span());
        m_graph = which;
        m_view = whole;
        auto graph = Graph::create({kGraphW, kGraphH}, std::move(data), whole, [this](zoom::View const& v) {
            m_view = v;
            if (m_showAll) m_showAll->setVisible(!v.whole());
        });
        graph->setPosition({kGraphX, kGraphY});
        m_content->addChild(graph);
        m_showAll = CCMenuItemExt::createSpriteExtra(ButtonSprite::create("Show all", 56, true, "bigFont.fnt", "GJ_button_04.png", 16.f, 0.4f),
            [graph](auto) { graph->showAll(); });
        m_showAll->setPosition({kWidth - 40.f, 43.f});
        m_showAll->setVisible(!whole.whole());
        m_menu->addChild(m_showAll);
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

        GraphData data;
        data.lines = {{"Accuracy", kGreen, 0.5f, {}}, {"Consistency", kBlue, 0.5f, {}}, {"Performance", kWhite, 1.1f, {}}};
        double played = s.played / 60;
        for (size_t i = 0; i < points.size(); ++i) {
            auto& p = points[i];
            bool joined = i && p.minute - points[i - 1].minute < 1.5;
            for (auto& b : s.breaks) if (i && b.at > points[i - 1].minute - 0.5 && b.at < p.minute - 0.5) joined = false;
            double at = std::min(p.minute, played);  // the last minute isn't over yet
            if (shown("show-accuracy")) data.lines[0].dots.push_back({at, p.sum.accuracy(), joined});
            if (shown("show-consistency") && p.sum.hasConsistency())
                data.lines[1].dots.push_back({at, p.sum.consistency(), joined && points[i - 1].sum.hasConsistency()});
            data.lines[2].dots.push_back({at, p.sum.performance(), joined});
        }
        for (auto& b : s.breaks) data.stripes.push_back(b.at);
        data.normal = 100;
        data.titleOf = [](double at) { return fmt::format("{:.0f} min", at); };
        data.labelsAt = [](zoom::View const& v) {
            std::vector<double> out;
            double step = zoom::minutesApart(v.span(), 8);
            for (double at = std::ceil(v.from / step - 0.001) * step; at <= v.to + 0.001; at += step) out.push_back(at);
            return out;
        };
        data.labelOf = [](double at) { return at == 0 ? std::string("0 min") : fmt::format("{:.0f}", at); };
        addGraph(fmt::format("session {}", m_session), std::move(data), {0, std::max(10.0, played), 5});
        if (points.empty())
            say(current ? "Nothing to show yet. Keep playing, practice mode doesn't count." : "Too few runs for a graph.",
                kGraphX + kGraphW / 2, kGraphY + kGraphH / 2 + 12.f, 0.5f, kGraphW - 20.f, kWhite, 0.6f);

        auto tired = current ? store::tired() : std::nullopt;
        if (tired)
            say(fmt::format("{:.0f}% below your best stretch for {} min. A break could help.", tired->below, tired->minutes),
                kWidth / 2, 43.f, 0.5f, kWidth - 150.f, kOrange, 0.6f);
        else if (s.provisional())
            say("No older runs to compare with, so this is compared with how you began.", kWidth / 2, 43.f, 0.5f, kWidth - 150.f);
        else if (!s.breaks.empty())
            say("Grey stripes are breaks. 100 is how you usually play these parts.", kWidth / 2, 43.f, 0.5f, kWidth - 150.f);
        else
            say("100 is how you usually play these parts.", kWidth / 2, 43.f, 0.5f, kWidth - 150.f);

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
        GraphData data;
        data.lines = {{"Performance", kWhite, 0.8f, {}}};
        std::vector<score::Session const*> used;
        for (auto& s : store::sessions()) {
            // The same number as in the session tab.
            auto sum = score::total(s);
            if (!sum.enough()) continue;
            data.lines[0].dots.push_back({static_cast<double>(used.size()), sum.performance(), !used.empty()});
            used.push_back(&s);
        }
        m_content->addChild(text("Performance of every session", "bigFont.fnt", 0.45f, {kWidth / 2, 190.f}, 0.5f, 300.f));
        std::vector<std::string> dates;
        for (auto s : used) dates.push_back(dateOf(s->start));
        auto dateAt = [dates](double at) {
            auto i = static_cast<size_t>(std::max(0.0, std::round(at)));
            return i < dates.size() ? dates[i] : std::string();
        };
        data.normal = 100;
        data.dots = true;
        data.titleOf = dateAt;
        // The first and the last day in view, when there's room for both.
        data.labelsAt = [count = used.size()](zoom::View const& v) {
            std::vector<double> out;
            double first = std::max(0.0, std::ceil(v.from)), last = std::min(count - 1.0, std::floor(v.to));
            if (count && first <= last) out.push_back(first);
            if (count && first < last) out.push_back(last);
            return out;
        };
        data.labelOf = [dateAt](double at) { return dateAt(at).substr(0, 10); };
        addGraph("history", std::move(data), {-0.5, std::max(1.5, used.size() - 0.5), 1});
        if (used.empty())
            say("No session with enough runs yet.", kWidth / 2, kGraphY + kGraphH / 2, 0.5f, kGraphW, kWhite, 0.6f);
        else
            say(fmt::format("{} session{}, latest {:.0f}{}", used.size(), used.size() == 1 ? "" : "s", score::total(*used.back()).performance(),
                    used.back()->missCount ? ", average miss " + store::amount(used.back()->missSum / used.back()->missCount) : ""),
                kWidth / 2, 40.f, 0.5f, kWidth - 160.f, kWhite, 0.55f);
        say("100 is how you usually played when that session began, so it moves along as you get better.", kWidth / 2, 22.f, 0.5f, kWidth - 30.f);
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
        if (a.attempts <= 0) {
            say("No runs yet. Practice mode doesn't count.", kWidth / 2, kHeight / 2, 0.5f, kWidth - 40.f, kWhite, 0.7f);
            return;
        }
        m_content->addChild(text(fmt::format("{:.1f}", a.percent()), "bigFont.fnt", 1.1f, {82.f, 140.f}, 0.5f, 120.f, a.runs < kFewRuns ? kGrey : kGreen));
        say("Accuracy, all time", 82.f, 112.f, 0.5f, 130.f, kWhite, 0.6f);
        say(fmt::format("{} runs", a.runs), 82.f, 98.f, 0.5f, 130.f);
        if (auto miss = score::averageMiss(level)) say("average miss: " + store::amount(*miss), 82.f, 80.f, 0.5f, 140.f, kWhite, 0.55f);

        std::vector<stats::Start const*> starts;
        for (auto& s : level.starts) if (!s.runs.empty()) starts.push_back(&s);
        std::stable_sort(starts.begin(), starts.end(), [](auto x, auto y) { return x->percent < y->percent; });
        std::vector<Row> rows;
        for (auto s : starts) {
            auto one = score::accuracy(*s);
            if (one.attempts <= 0) continue;
            auto best = score::bestAccuracy(*s);
            rows.push_back({fmt::format("from {:.1f}%  ({} run{})", s->percent, one.runs, one.runs == 1 ? "" : "s"),
                best ? fmt::format("{:.1f}  (best {:.1f})", one.percent(), *best) : fmt::format("{:.1f}", one.percent()),
                one.runs < kFewRuns ? kGrey : kWhite});
        }
        addList(rows, 160.f, 238.f, 46.f, 206.f);
        say("Dying half as often where you've died before is 10 points more. Newer runs count more.", kWidth / 2, 30.f, 0.5f, kWidth - 30.f);
        say(fmt::format("Grey: fewer than {} runs, still settling", kFewRuns), kWidth / 2, 18.f, 0.5f, kWidth - 30.f);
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
        m_showAll = nullptr;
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
                self->change([self] { self->m_session = 0; self->m_graph.clear(); self->m_influences.reset(); });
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
