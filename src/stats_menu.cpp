#include "stats_menu.hpp"
#include "store.hpp"

#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/Scrollbar.hpp>

using namespace geode::prelude;

namespace {

constexpr float kWidth = 420.f, kHeight = 270.f;
constexpr float kListX = 14.f, kListW = 172.f, kDetailX = 194.f, kDetailW = 212.f;
constexpr float kTop = 206.f, kBottom = 46.f;  // of the list and the details
constexpr int kTabs = 6;
constexpr float kRowH = 20.f;
constexpr float kIconW = 31.f, kIconH = 21.f;  // the buttons under the list

constexpr ccColor3B kLate = {255, 160, 70}, kEarly = {110, 200, 255}, kGrey = {170, 170, 170};

ccColor3B colorOf(stats::Trend const& t) { return t.average > 0 ? kLate : kEarly; }

std::string averageOf(stats::Trend const& t) { return store::amount(t.average) + (t.average > 0 ? " late" : " early"); }

int passRateRuns() { return static_cast<int>(Mod::get()->getSettingValue<int64_t>("pass-rate-runs")); }

// Grey out spots with few deaths and put them last? Remembered for every level.
bool fewLast() { return Mod::get()->getSavedValue<bool>("few-deaths-last", true); }

CCLabelBMFont* text(std::string const& s, char const* font, float scale, CCPoint at, float anchorX, float maxW, ccColor3B color = {255, 255, 255}) {
    auto l = CCLabelBMFont::create(s.c_str(), font);
    l->setAnchorPoint({anchorX, 0.5f});
    l->setPosition(at);
    l->setColor(color);
    l->limitLabelWidth(maxW, scale, 0.1f);
    return l;
}

// A scrolling list that knows which row was clicked. (Buttons in it could still be clicked while
// they're scrolled out of sight.)
class SpotList : public ScrollLayer {
    std::function<void(int)> m_clicked;
    CCPoint m_from;
    float m_scrollFrom = 0;

    SpotList(CCRect const& rect, std::function<void(int)> clicked) : ScrollLayer(rect, true, true), m_clicked(std::move(clicked)) {}

    bool inside(CCTouch* touch) {
        auto at = this->convertTouchToNodeSpace(touch);
        return at.x >= 0 && at.y >= 0 && at.x <= this->getContentWidth() && at.y <= this->getContentHeight();
    }
    bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
        if (!inside(touch)) return false;
        m_from = touch->getLocation();
        m_scrollFrom = m_contentLayer->getPositionY();
        return ScrollLayer::ccTouchBegan(touch, event);
    }
    void ccTouchEnded(CCTouch* touch, CCEvent* event) override {
        ScrollLayer::ccTouchEnded(touch, event);
        // Dragging the list isn't clicking.
        if (!inside(touch) || ccpDistance(m_from, touch->getLocation()) > 5.f
            || std::abs(m_contentLayer->getPositionY() - m_scrollFrom) > 5.f) return;
        auto at = m_contentLayer->convertTouchToNodeSpace(touch);
        m_clicked(static_cast<int>((m_contentLayer->getContentHeight() - at.y) / kRowH));
    }

public:
    static SpotList* create(CCRect const& rect, std::function<void(int)> clicked) {
        auto l = new SpotList(rect, std::move(clicked));
        l->autorelease();
        return l;
    }
};

class StatsMenu : public Popup {
    std::vector<size_t> m_starts;  // the ones with spots, by percent
    size_t m_tab = 0;
    int m_tabPage = 0;
    stats::SortBy m_sort = stats::SortBy::Percentage;
    SpotList* m_list = nullptr;
    std::optional<float> m_scroll;  // where the list was scrolled to, nothing = the top
    std::vector<stats::Spot const*> m_spots;  // of the open tab, sorted
    int m_spot = 0;                // the one whose stats are shown
    CCNode* m_content = nullptr;

    stats::Start const* start() const {
        auto& all = store::current().starts;
        return m_tab < m_starts.size() && m_starts[m_tab] < all.size() ? &all[m_starts[m_tab]] : nullptr;
    }

    // Changes something and draws the menu again. Not right away: that would delete the button
    // that's still being clicked.
    template <class F>
    void change(F f) {
        Loader::get()->queueInMainThread([self = Ref(this), f] {
            f();
            self->refresh();
        });
    }

    void collect() {
        auto& all = store::current().starts;
        m_starts.clear();
        for (size_t i = 0; i < all.size(); ++i) if (!all[i].spots.empty()) m_starts.push_back(i);
        std::stable_sort(m_starts.begin(), m_starts.end(), [&](size_t a, size_t b) { return all[a].percent < all[b].percent; });
        size_t tab = 0;
        for (size_t i = 0; i < m_starts.size(); ++i) if (store::isHere(all[m_starts[i]])) tab = i;
        openTab(tab);
        m_tabPage = static_cast<int>(tab) / kTabs;
    }

    void openTab(size_t tab) {
        m_tab = tab;
        m_spot = 0;
        m_scroll.reset();
        m_spots.clear();
        if (start()) m_spots = stats::sorted(*start(), m_sort, passRateRuns(), fewLast());
    }

    void arrow(CCMenu* menu, CCPoint at, bool next, std::function<void()> f) {
        auto sprite = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
        sprite->setFlipX(next);
        sprite->setScale(0.4f);
        auto button = CCMenuItemExt::createSpriteExtra(sprite, [this, f](auto) { change(f); });
        button->setPosition(at);
        menu->addChild(button);
    }

    void addTabs(CCMenu* menu) {
        auto& all = store::current().starts;
        int count = static_cast<int>(m_starts.size()), pages = (count + kTabs - 1) / kTabs;
        int first = m_tabPage * kTabs, shown = std::min(kTabs, count - first);
        constexpr float kTabW = 60.f;
        float x = kWidth / 2 - kTabW * (shown - 1) / 2.f;
        for (int i = first; i < first + shown; ++i, x += kTabW) {
            bool selected = static_cast<size_t>(i) == m_tab;
            auto sprite = ButtonSprite::create(fmt::format("{:.1f}%", all[m_starts[i]].percent).c_str(), 44, true, "bigFont.fnt",
                selected ? "GJ_button_02.png" : "GJ_button_04.png", 22.f, 0.4f);
            auto button = CCMenuItemExt::createSpriteExtra(sprite, [this, i](auto) { change([this, i] { openTab(i); }); });
            button->setPosition({x, 222.f});
            menu->addChild(button);
        }
        if (m_tabPage > 0) arrow(menu, {18.f, 222.f}, false, [this] { --m_tabPage; });
        if (m_tabPage < pages - 1) arrow(menu, {kWidth - 18.f, 222.f}, true, [this] { ++m_tabPage; });
    }

    // What the list is sorted by, or the number of deaths.
    std::string rowText(stats::Start const& s, stats::Spot const& spot) const {
        switch (m_sort) {
            case stats::SortBy::Early:
            case stats::SortBy::Late: return averageOf(stats::trendOf(spot));
            case stats::SortBy::PassRate: return fmt::format("{:.0f}% passed", stats::passRate(s, spot, passRateRuns()).percent());
            default: return fmt::format("{}, {} death{}", spot.release ? "release" : "click", spot.total, spot.total == 1 ? "" : "s");
        }
    }

    void addList(stats::Start const& s) {
        float view = kTop - kBottom, height = std::max(view, kRowH * m_spots.size());
        m_list = SpotList::create({0, 0, kListW, view}, [this](int row) {
            if (row < 0 || row >= static_cast<int>(m_spots.size()) || row == m_spot) return;
            change([this, row] {
                if (m_list) m_scroll = m_list->m_contentLayer->getPositionY();
                m_spot = row;
            });
        });
        m_list->setPosition({kListX, kBottom});
        auto content = m_list->m_contentLayer;
        content->setContentSize({kListW, height});
        for (int i = 0; i < static_cast<int>(m_spots.size()); ++i) {
            auto& spot = *m_spots[i];
            auto row = CCLayerColor::create(i == m_spot ? ccColor4B{255, 255, 255, 70} : i % 2 ? ccColor4B{0, 0, 0, 90} : ccColor4B{0, 0, 0, 60}, kListW, kRowH);
            row->setPosition({0, height - kRowH * (i + 1)});
            bool few = fewLast() && stats::fewDeaths(spot);
            row->addChild(text(fmt::format("{:.1f}%", spot.percent), "bigFont.fnt", 0.33f, {6.f, kRowH / 2}, 0.f, 44.f,
                few ? kGrey : ccColor3B{255, 255, 255}));
            row->addChild(text(rowText(s, spot), "chatFont.fnt", 0.55f, {kListW - 6.f, kRowH / 2}, 1.f, kListW - 60.f,
                few ? kGrey : colorOf(stats::trendOf(spot))));
            content->addChild(row);
        }
        m_content->addChild(m_list);
        if (m_scroll) content->setPositionY(*m_scroll);
        else m_list->scrollToTop();

        if (height > view) {
            auto bar = Scrollbar::create(m_list);
            bar->setPosition({kListX + kListW + 4.f, (kTop + kBottom) / 2});
            m_content->addChild(bar);
        }
    }

    static CCSprite* icon(CCNode* on, char const* name, CCPoint at, float scale) {
        auto s = CCSprite::createWithSpriteFrameName(name);
        s->setPosition(at);
        s->setScale(scale);
        on->addChild(s);
        return s;
    }

    // A clock with an arrow back for early, or ahead for late, in the colors the popup uses.
    static void clockIcon(CCNode* on, bool late) {
        float mid = kIconW / 2, y = kIconH / 2;
        icon(on, "GJ_timeIcon_001.png", {mid + (late ? -4.5f : 4.5f), y}, 0.6f);
        auto arrow = icon(on, "navArrowBtn_001.png", {mid + (late ? 8.f : -8.f), y}, 0.2f);
        arrow->setScaleX(0.32f);
        arrow->setFlipX(!late);
        arrow->setColor(late ? kLate : kEarly);
    }

    void iconButton(CCMenu* menu, float x, bool on, std::function<void(CCNode*)> draw, std::function<void()> clicked) {
        auto node = CCNode::create();
        node->setContentSize({kIconW, kIconH});
        node->setAnchorPoint({0.5f, 0.5f});
        auto back = CCScale9Sprite::create(on ? "GJ_button_02.png" : "GJ_button_04.png");
        back->setContentSize({kIconW * 2, kIconH * 2});
        back->setScale(0.5f);
        back->setPosition({kIconW / 2, kIconH / 2});
        node->addChild(back);
        draw(node);
        auto button = CCMenuItemExt::createSpriteExtra(node, [this, clicked](auto) { change(clicked); });
        button->setPosition({x, 31.f});
        menu->addChild(button);
    }

    // Four icons for the order, one for what happens to spots with few deaths, and what's on in words.
    void addSorting(CCMenu* menu) {
        using stats::SortBy;
        CCPoint mid = {kIconW / 2, kIconH / 2};
        float x = kListX + kIconW / 2;
        auto sortButton = [&](SortBy by, std::function<void(CCNode*)> draw) {
            iconButton(menu, x, by == m_sort, draw, [this, by] {
                m_sort = by;
                openTab(m_tab);
            });
            x += kIconW + 2.f;
        };
        sortButton(SortBy::Percentage, [=](CCNode* n) { icon(n, "GJ_sortIcon_001.png", mid, 0.6f); });
        sortButton(SortBy::Early, [](CCNode* n) { clockIcon(n, false); });
        sortButton(SortBy::Late, [](CCNode* n) { clockIcon(n, true); });
        sortButton(SortBy::PassRate, [=](CCNode* n) { icon(n, "GJ_completesIcon_001.png", mid, 0.6f); });
        iconButton(menu, kListX + kListW - kIconW / 2, fewLast(), [=](CCNode* n) { icon(n, "miniSkull_001.png", mid, 0.55f); }, [this] {
            Mod::get()->setSavedValue("few-deaths-last", !fewLast());
            openTab(m_tab);
        });

        std::string order = m_sort == SortBy::Early ? "most early first" : m_sort == SortBy::Late ? "most late first"
            : m_sort == SortBy::PassRate ? "worst pass rate first" : "by percentage";
        if (fewLast()) order += fmt::format(", under {} deaths last", stats::kMinDeaths);
        m_content->addChild(text(order, "chatFont.fnt", 0.5f, {kListX + kListW / 2, 14.f}, 0.5f, kListW, kGrey));
    }

    void addDetails(stats::Start const& s) {
        auto back = CCLayerColor::create({0, 0, 0, 75}, kDetailW, kTop - kBottom);
        back->setPosition({kDetailX, kBottom});
        m_content->addChild(back);
        if (m_spot < 0 || m_spot >= static_cast<int>(m_spots.size())) return;
        auto& spot = *m_spots[m_spot];
        auto t = stats::trendOf(spot);
        auto p = stats::passRate(s, spot, passRateRuns());

        float y = kTop - 15.f;
        m_content->addChild(text(fmt::format("{} at {:.1f}%", spot.release ? "Release" : "Click", spot.percent), "bigFont.fnt", 0.45f,
            {kDetailX + 8.f, y}, 0.f, kDetailW - 16.f));
        y -= 22.f;
        auto line = [&](char const* name, std::string const& value, ccColor3B color = {255, 255, 255}) {
            m_content->addChild(text(name, "chatFont.fnt", 0.65f, {kDetailX + 8.f, y}, 0.f, 90.f, {190, 190, 190}));
            m_content->addChild(text(value, "chatFont.fnt", 0.65f, {kDetailX + kDetailW - 8.f, y}, 1.f, kDetailW - 100.f, color));
            y -= 17.f;
        };
        line("Deaths", fmt::format("{}", spot.total));
        line("Pass rate", fmt::format("{:.0f}% ({} of {})", p.percent(), p.passed, p.reached));
        line("Average", averageOf(t), colorOf(t));
        line("Late / early", fmt::format("{} / {}", t.late, t.early));
        if (t.count > 1) line("Spread", store::amount(t.spread));
        if (spot.window > 0) line("Window", (spot.windowOpen ? "at least " : "") + store::amount(spot.window));
        if (spot.total > t.count) {
            m_content->addChild(text(fmt::format("Average, late / early and spread: last {} deaths", t.count), "chatFont.fnt", 0.45f,
                {kDetailX + 8.f, kBottom + 10.f}, 0.f, kDetailW - 16.f, kGrey));
        } else if (t.count < stats::kMinDeaths) {
            m_content->addChild(text("Only a few deaths, so this can change a lot", "chatFont.fnt", 0.45f,
                {kDetailX + 8.f, kBottom + 10.f}, 0.f, kDetailW - 16.f, kGrey));
        }
    }

    void refresh() {
        m_list = nullptr;
        if (m_content) m_content->removeFromParent();
        m_content = CCNode::create();
        m_mainLayer->addChild(m_content);
        auto s = start();
        if (!s) {
            m_content->addChild(text("No spots yet. Practice mode doesn't count.", "bigFont.fnt", 0.4f, {kWidth / 2, kHeight / 2}, 0.5f, kWidth - 40.f));
            return;
        }

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        m_content->addChild(menu);
        addTabs(menu);
        addList(*s);
        addSorting(menu);
        addDetails(*s);

        if (Mod::get()->getSettingValue<bool>("delay-hint")) {
            if (auto d = stats::sameEverywhere(store::current())) {
                auto who = fmt::format("About {} {} everywhere:", store::amount(d->average), d->average > 0 ? "late" : "early");
                m_content->addChild(text(who, "chatFont.fnt", 0.5f, {kDetailX, 33.f}, 0.f, 150.f, kLate));
                m_content->addChild(text("that can be input delay", "chatFont.fnt", 0.5f, {kDetailX, 21.f}, 0.f, 150.f, kLate));
            }
        }
        auto reset = CCMenuItemExt::createSpriteExtra(ButtonSprite::create("Reset", 40, true, "bigFont.fnt", "GJ_button_06.png", 20.f, 0.4f),
            [this](auto) { askReset(); });
        reset->setPosition({kWidth - 40.f, 27.f});
        menu->addChild(reset);
    }

    void askReset() {
        createQuickPopup("Reset Stats", "Delete <cr>all</c> timing stats for this level, from every start position? This can't be undone.",
            "Cancel", "Delete", [self = Ref(this)](auto, bool sure) {
                if (!sure) return;
                store::reset();
                self->change([self] { self->collect(); });
            });
    }

    bool init() {
        if (!Popup::init(kWidth, kHeight)) return false;
        this->setTitle("Timing Stats");
        collect();
        refresh();
        return true;
    }

public:
    static StatsMenu* create() {
        auto m = new StatsMenu();
        if (m->init()) { m->autorelease(); return m; }
        delete m;
        return nullptr;
    }
};

}

void openStatsMenu() {
    if (auto menu = StatsMenu::create()) menu->show();
}
