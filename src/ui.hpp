// What the two menus in the pause menu have in common.
#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/Scrollbar.hpp>

namespace ui {

using namespace geode::prelude;

constexpr ccColor3B kGrey = {170, 170, 170};

inline CCLabelBMFont* text(std::string const& s, char const* font, float scale, CCPoint at, float anchorX, float maxW, ccColor3B color = {255, 255, 255}) {
    auto l = CCLabelBMFont::create(s.c_str(), font);
    l->setAnchorPoint({anchorX, 0.5f});
    l->setPosition(at);
    l->setColor(color);
    l->limitLabelWidth(maxW, scale, 0.1f);
    return l;
}

// A scrolling list that knows which row was clicked. (Buttons in it could still be clicked while
// they're scrolled out of sight.)
class RowList : public ScrollLayer {
    std::function<void(int)> m_clicked;
    float m_rowH;
    CCPoint m_from;
    float m_scrollFrom = 0;

    RowList(CCRect const& rect, float rowH, std::function<void(int)> clicked)
        : ScrollLayer(rect, true, true), m_clicked(std::move(clicked)), m_rowH(rowH) {}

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
        if (m_clicked) m_clicked(static_cast<int>((m_contentLayer->getContentHeight() - at.y) / m_rowH));
    }

public:
    static RowList* create(CCRect const& rect, float rowH, std::function<void(int)> clicked) {
        auto l = new RowList(rect, rowH, std::move(clicked));
        l->autorelease();
        return l;
    }
};

}
