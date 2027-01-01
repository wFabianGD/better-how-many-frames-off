// A graph you can zoom with the mouse wheel or two fingers and drag left and right. Shows the exact
// values where the mouse is, or where you tap.
#pragma once

#include "ui.hpp"
#include "zoom.hpp"

namespace ui {

struct GraphLine {
    std::string name;
    ccColor3B color;
    float width;
    std::vector<zoom::Dot> dots;
};

struct GraphData {
    std::vector<GraphLine> lines;      // the last one is drawn on top, and has every dot the others have
    std::vector<double> stripes;       // breaks
    std::optional<double> normal;      // a dashed line
    double least = 0, most = 200;      // of the scale
    bool dots = false;                 // draw every dot, not only the lines
    int decimals = 0;
    std::function<std::string(double)> titleOf;                       // what to call a place on the graph
    std::function<std::vector<double>(zoom::View const&)> labelsAt;   // where to write something under it
    std::function<std::string(double)> labelOf;
};

class Graph : public CCLayer {
    GraphData m_data;
    zoom::View m_view;
    zoom::Scale m_scale;
    std::function<void(zoom::View const&)> m_changed;
    std::vector<std::pair<CCTouch*, float>> m_fingers;  // and where they were
    std::optional<float> m_hover;
    CCNode* m_over = nullptr;  // what's shown for the mouse

    bool init(CCSize size, GraphData data, zoom::View view, std::function<void(zoom::View const&)> changed);
    float x(double v) const;
    float y(double v) const;
    double valueAt(float x) const;
    bool inside(CCPoint at) const;
    void viewChanged();
    void redraw();
    void drawHover();
    void hoverAt(std::optional<float> x);

    // Returns whether it was used in Geode 6, and nothing in Geode 5.
    using Wheel = decltype(std::declval<CCMouseDelegate&>().scrollWheel(0.f, 0.f));
    Wheel scrollWheel(float y, float x) override;
    void registerWithTouchDispatcher() override;
    bool ccTouchBegan(CCTouch* touch, CCEvent* event) override;
    void ccTouchMoved(CCTouch* touch, CCEvent* event) override;
    void ccTouchEnded(CCTouch* touch, CCEvent* event) override;
    void ccTouchCancelled(CCTouch* touch, CCEvent* event) override;
    void update(float dt) override;

public:
    // Calls `changed` every time another part is shown.
    static Graph* create(CCSize size, GraphData data, zoom::View view, std::function<void(zoom::View const&)> changed);
    void showAll();
};

}
