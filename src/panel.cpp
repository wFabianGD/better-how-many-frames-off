#include "panel.hpp"
#include "store.hpp"

#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace panel {

namespace {

constexpr float kMargin = 4.f;  // the popup stays this far from the edges
bool g_quiet = false;           // the editor is saving: no preview

template <class T>
T setting(char const* key) { return Mod::get()->getSettingValue<T>(key); }

void fadeChildren(CCNode* node, float fadeIn, float hold, float fadeOut) {
    for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
        if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(child)) {
            GLubyte target = rgba->getOpacity();
            rgba->setOpacity(0);
            child->runAction(CCSequence::create(
                CCFadeTo::create(fadeIn, target),
                CCDelayTime::create(hold),
                CCFadeTo::create(fadeOut, 0),
                nullptr
            ));
        }
    }
}

// An example popup with everything you have turned on.
Content example() {
    Content c{store::describe(1.8, false, false, false), "", {255, 160, 70}, -2, 0, {}};
    if (setting<bool>("show-window")) {
        c.meterEnd = -3;
        c.extra.push_back("window: " + store::amount(1.35));
    }
    std::string trend;
    if (setting<bool>("show-trend")) trend = fmt::format("7 of last 10 late here, average {} late", store::amount(1.6));
    if (setting<bool>("show-spread")) trend += fmt::format("{}spread {}", trend.empty() ? "" : ", ", store::amount(0.5));
    if (!trend.empty()) c.extra.push_back(trend);
    if (setting<bool>("show-pass-rate")) c.extra.push_back("pass rate 23% (14 of 61)");
    return c;
}

}

Layout Layout::load() {
    return {static_cast<float>(setting<double>("popup-x")), static_cast<float>(setting<double>("popup-y")),
            static_cast<float>(setting<double>("popup-scale"))};
}

void Layout::save() const {
    auto put = [](char const* key, float value) {
        Mod::get()->setSettingValue<double>(key, std::round(value * 100.0) / 100.0);
    };
    g_quiet = true;
    put("popup-x", x);
    put("popup-y", y);
    put("popup-scale", scale);
    g_quiet = false;
}

CCPoint Layout::center(CCSize const& size) const {
    auto place = [](float percent, float screen, float length) {
        float room = screen - length - 2 * kMargin;
        return room <= 0 ? screen / 2 : kMargin + length / 2 + room * std::clamp(percent, 0.f, 100.f) / 100.f;
    };
    auto win = CCDirector::get()->getWinSize();
    return {place(x, win.width, size.width * scale), place(y, win.height, size.height * scale)};
}

void Layout::moveTo(CCPoint center, CCSize const& size) {
    auto percent = [](float at, float screen, float length, float old) {
        float room = screen - length - 2 * kMargin;
        return room <= 0 ? old : std::clamp((at - kMargin - length / 2) / room * 100.f, 0.f, 100.f);
    };
    auto win = CCDirector::get()->getWinSize();
    x = percent(center.x, win.width, size.width * scale, x);
    y = percent(center.y, win.height, size.height * scale, y);
}

CCNode* build(Content const& content) {
    auto root = CCNode::create();
    int threshold = static_cast<int>(setting<int64_t>("threshold"));

    auto label = CCLabelBMFont::create(content.title.c_str(), "bigFont.fnt");
    label->setScale(0.6f);
    label->setColor(content.accent);

    auto sub = CCLabelBMFont::create(content.subtitle.c_str(), "chatFont.fnt");
    sub->setScale(0.55f);
    sub->setColor({200, 200, 200});

    bool meter = content.meterPos && setting<bool>("show-meter");
    float cell = 8.f, gap = 3.f;
    int cells = threshold * 2 + 1;
    float meterW = cells * cell + (cells - 1) * gap;

    constexpr float kLine = 12.f;
    std::vector<CCLabelBMFont*> lines;
    float linesW = 0.f, linesH = kLine * content.extra.size();
    for (auto& text : content.extra) {
        auto line = CCLabelBMFont::create(text.c_str(), "chatFont.fnt");
        line->setScale(0.55f);
        line->setColor({200, 200, 200});
        linesW = std::max(linesW, line->getScaledContentSize().width);
        lines.push_back(line);
    }

    float width = std::max({label->getScaledContentSize().width, sub->getScaledContentSize().width, linesW,
                            meter ? meterW : 0.f}) + 28.f;
    // The first line sits a bit lower when there is no subtitle between it and the title.
    float textH = content.subtitle.empty() ? (lines.empty() ? 0.f : 3.f) : 15.f;
    float height = (meter ? 51.f : 35.f) + textH + linesH;

    auto bg = CCScale9Sprite::create("square02_001.png", {0, 0, 80, 80});
    bg->setContentSize({width, height});
    bg->setColor({0, 0, 0});
    bg->setOpacity(140);
    root->addChild(bg);

    float top = height / 2;
    label->setPosition({0, top - 16.f});
    root->addChild(label);
    sub->setPosition({0, top - 31.f});
    root->addChild(sub);

    for (size_t i = 0; i < lines.size(); ++i) {
        lines[i]->setPosition({0, top - 16.f - textH - kLine * (i + 1)});
        root->addChild(lines[i]);
    }

    if (meter) {
        // Middle box: where you clicked. Colored boxes: the clicks that would have worked, the
        // closest one bigger.
        int end = std::clamp(content.meterEnd, -threshold, threshold) + threshold;
        int hit = std::clamp(*content.meterPos, -threshold, threshold) + threshold;
        float startX = -meterW / 2 + cell / 2;
        float y = top - 35.f - textH - linesH;
        for (int i = 0; i < cells; ++i) {
            ccColor4B col = {255, 255, 255, 45};
            if (i == threshold) col = {255, 255, 255, 170};
            if (content.meterEnd != 0 && i >= std::min(hit, end) && i <= std::max(hit, end)) col = {content.accent.r, content.accent.g, content.accent.b, 170};
            if (i == hit) col = {content.accent.r, content.accent.g, content.accent.b, 255};
            float size = (i == hit) ? cell + 2.f : cell;
            auto box = CCLayerColor::create(col, size, size);
            box->ignoreAnchorPointForPosition(false);
            box->setAnchorPoint({0.5f, 0.5f});
            box->setPosition({startX + i * (cell + gap), y});
            root->addChild(box);
        }
    }

    root->setContentSize({width, height});
    return root;
}

// Puts the popup on the screen, and takes it away again after the time from the settings.
static void present(CCNode* parent, CCNode* root) {
    parent->removeChildByTag(kPopupTag);
    root->setTag(kPopupTag);
    root->setID("frames-off-popup"_spr);

    auto layout = Layout::load();
    root->setPosition(layout.center(root->getContentSize()));
    // The preview has to go on top of the settings popup.
    auto scene = typeinfo_cast<CCScene*>(parent);
    root->setZOrder(scene ? std::max(1000, scene->getHighestChildZ() + 1) : 1000);
    parent->addChild(root);

    float hold = static_cast<float>(setting<double>("hold-time"));
    fadeChildren(root, 0.12f, hold, 0.3f);
    root->setScale(0.85f * layout.scale);
    root->runAction(CCSequence::create(
        CCEaseBackOut::create(CCScaleTo::create(0.2f, layout.scale)),
        CCDelayTime::create(hold + 0.25f),
        CCRemoveSelf::create(),
        nullptr
    ));
}

void show(CCNode* parent, Content const& content) { present(parent, build(content)); }

bool showPicture(CCNode* parent, char const* name) {
    constexpr float kHeight = 110.f;
    auto sprite = CCSprite::create(name);
    if (!sprite || sprite->getContentHeight() <= 0) return false;
    sprite->setScale(kHeight / sprite->getContentHeight());
    auto root = CCNode::create();
    root->setContentSize(sprite->getScaledContentSize());
    root->addChild(sprite);
    present(parent, root);
    return true;
}

$on_mod(Loaded) {
    for (auto key : {"popup-x", "popup-y", "popup-scale"}) {
        listenForSettingChanges<double>(key, [](double) {
            auto scene = CCDirector::get()->getRunningScene();
            if (!g_quiet && scene) show(scene, example());
        });
    }
}

// ---------- Editor ----------

namespace {

constexpr int kTouchPriority = -500;  // before everything behind the editor
constexpr float kGrab = 13.f;         // how close to a corner still grabs it
constexpr float kSnap = 5.f;          // how close to the middle of the screen it snaps

class Editor : public CCLayerColor {
    Ref<CCNode> m_behind;
    CCNode* m_popup = nullptr;
    CCLayerColor* m_edges[4] = {};
    CCLayerColor* m_corners[4] = {};  // bottom left, bottom right, top left, top right
    CCLayerColor* m_guideX = nullptr;
    CCLayerColor* m_guideY = nullptr;
    CCLabelBMFont* m_info = nullptr;
    CCNode* m_bar = nullptr;          // the text and buttons
    Layout m_layout;
    int m_corner = -1;     // the corner being dragged
    bool m_moving = false;
    CCPoint m_grab;        // moving: from the finger to the popup's center. Resizing: from it to the corner
    CCPoint m_fixed;       // resizing: the opposite corner, which stays where it is

    static CCPoint sideOf(int corner) { return {corner % 2 ? 1.f : -1.f, corner / 2 ? 1.f : -1.f}; }
    CCSize size() const { return m_popup->getContentSize(); }
    CCPoint cornerAt(CCPoint side) const {
        auto c = m_layout.center(size());
        return {c.x + side.x * size().width * m_layout.scale / 2, c.y + side.y * size().height * m_layout.scale / 2};
    }

    CCLayerColor* strip(ccColor4B color) {
        auto s = CCLayerColor::create(color, 1, 1);
        this->addChild(s, 2);
        return s;
    }

    void refresh() {
        auto c = m_layout.center(size());
        float w = size().width * m_layout.scale, h = size().height * m_layout.scale;
        m_popup->setPosition(c);
        m_popup->setScale(m_layout.scale);

        auto put = [](CCLayerColor* s, float x, float y, float width, float height) {
            s->setPosition({x, y});
            s->setContentSize({width, height});
        };
        put(m_edges[0], c.x - w / 2, c.y - h / 2, w, 1);
        put(m_edges[1], c.x - w / 2, c.y + h / 2 - 1, w, 1);
        put(m_edges[2], c.x - w / 2, c.y - h / 2, 1, h);
        put(m_edges[3], c.x + w / 2 - 1, c.y - h / 2, 1, h);
        for (int i = 0; i < 4; ++i) {
            auto at = cornerAt(sideOf(i));
            put(m_corners[i], at.x - 3.5f, at.y - 3.5f, 7, 7);
        }

        auto win = CCDirector::get()->getWinSize();
        bool dragging = m_moving || m_corner >= 0;
        m_guideX->setVisible(dragging && std::abs(c.x - win.width / 2) < 0.1f);
        m_guideY->setVisible(dragging && std::abs(c.y - win.height / 2) < 0.1f);
        m_info->setString(fmt::format("Drag to move, drag a corner to resize ({:.2f}x)", m_layout.scale).c_str());
        // Keep the buttons out of the popup's way.
        if (!dragging) m_bar->setPosition({win.width / 2, c.y < win.height / 2 ? win.height - 40.f : 40.f});
    }

    void close() {
        if (m_behind) m_behind->setVisible(true);
        this->removeFromParent();
    }

    bool init(CCNode* behind) {
        if (!CCLayerColor::initWithColor({0, 0, 0, 110})) return false;
        m_behind = behind;
        m_layout = Layout::load();
        auto win = CCDirector::get()->getWinSize();

        m_guideX = strip({255, 90, 200, 200});
        m_guideX->setPosition({win.width / 2 - 0.5f, 0});
        m_guideX->setContentSize({1, win.height});
        m_guideY = strip({255, 90, 200, 200});
        m_guideY->setPosition({0, win.height / 2 - 0.5f});
        m_guideY->setContentSize({win.width, 1});

        m_popup = build(example());
        this->addChild(m_popup, 1);
        for (auto& e : m_edges) e = strip({255, 255, 255, 170});
        for (auto& c : m_corners) c = strip({255, 255, 255, 255});

        m_bar = CCNode::create();
        this->addChild(m_bar, 3);
        m_info = CCLabelBMFont::create("", "chatFont.fnt");
        m_info->setScale(0.6f);
        m_info->setPosition({0, 24});
        m_bar->addChild(m_info);

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        menu->setTouchPriority(kTouchPriority - 1);
        auto add = [&](char const* text, char const* background, float x, auto callback) {
            auto sprite = ButtonSprite::create(text, "goldFont.fnt", background, 0.8f);
            sprite->setScale(0.7f);
            auto button = CCMenuItemExt::createSpriteExtra(sprite, callback);
            button->setPosition({x, 0});
            menu->addChild(button);
        };
        add("Cancel", "GJ_button_06.png", -85.f, [this](auto) { close(); });
        add("Reset", "GJ_button_04.png", 0.f, [this](auto) { m_layout = {}; refresh(); });
        add("Save", "GJ_button_01.png", 85.f, [this](auto) { m_layout.save(); close(); });
        m_bar->addChild(menu);

        this->setTouchEnabled(true);
        this->setKeypadEnabled(true);
        this->setKeyboardEnabled(true);
        refresh();
        if (m_behind) m_behind->setVisible(false);
        return true;
    }

    void registerWithTouchDispatcher() override {
        CCTouchDispatcher::get()->addTargetedDelegate(this, kTouchPriority, true);
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        auto at = touch->getLocation();
        m_corner = -1;
        m_moving = false;
        float nearest = kGrab;
        for (int i = 0; i < 4; ++i) {
            float d = ccpDistance(at, cornerAt(sideOf(i)));
            if (d < nearest) { nearest = d; m_corner = i; }
        }
        auto c = m_layout.center(size());
        if (m_corner >= 0) {
            auto side = sideOf(m_corner);
            m_grab = ccpSub(cornerAt(side), at);
            m_fixed = cornerAt({-side.x, -side.y});
        } else if (std::abs(at.x - c.x) <= size().width * m_layout.scale / 2
                && std::abs(at.y - c.y) <= size().height * m_layout.scale / 2) {
            m_moving = true;
            m_grab = ccpSub(c, at);
        }
        refresh();
        return true;  // nothing behind the editor gets clicked
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_moving && m_corner < 0) return;
        auto at = ccpAdd(touch->getLocation(), m_grab);
        auto win = CCDirector::get()->getWinSize();
        if (m_moving) {
            if (std::abs(at.x - win.width / 2) < kSnap) at.x = win.width / 2;
            if (std::abs(at.y - win.height / 2) < kSnap) at.y = win.height / 2;
            m_layout.moveTo(at, size());
        } else {
            // The size whose corner is closest to the finger, with the popup keeping its shape.
            auto side = sideOf(m_corner);
            float w = size().width, h = size().height;
            float scale = ((at.x - m_fixed.x) * side.x * w + (at.y - m_fixed.y) * side.y * h) / (w * w + h * h);
            // No further than the edge of the screen.
            float roomX = side.x > 0 ? win.width - kMargin - m_fixed.x : m_fixed.x - kMargin;
            float roomY = side.y > 0 ? win.height - kMargin - m_fixed.y : m_fixed.y - kMargin;
            scale = std::min({scale, roomX / w, roomY / h, kMaxScale});
            m_layout.scale = std::max(scale, kMinScale);
            m_layout.moveTo({m_fixed.x + side.x * w * m_layout.scale / 2, m_fixed.y + side.y * h * m_layout.scale / 2}, size());
        }
        refresh();
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        m_moving = false;
        m_corner = -1;
        refresh();
    }
    void ccTouchCancelled(CCTouch* touch, CCEvent* event) override { ccTouchEnded(touch, event); }

    void keyBackClicked() override { close(); }
    // Keeps the pause menu's own keys (space resumes the level) from working behind the editor.
    void keyDown(enumKeyCodes key, double) override {
        if (key == enumKeyCodes::KEY_Escape) close();
    }

public:
    static Editor* create(CCNode* behind) {
        auto e = new Editor();
        if (e->init(behind)) { e->autorelease(); return e; }
        delete e;
        return nullptr;
    }
};

}

void openEditor(CCNode* behind) {
    auto scene = CCDirector::get()->getRunningScene();
    if (!scene) return;
    if (auto editor = Editor::create(behind)) scene->addChild(editor, scene->getHighestChildZ() + 1);
}

}
