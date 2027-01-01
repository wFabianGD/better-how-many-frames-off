#include "graph.hpp"

namespace ui {

namespace {

constexpr float kPad = 3.f;  // between the lines and the edge, so thick ones don't stick out

ccColor4F solid(ccColor3B c, float alpha = 1.f) { return {c.r / 255.f * alpha, c.g / 255.f * alpha, c.b / 255.f * alpha, alpha}; }

}

Graph* Graph::create(CCSize size, GraphData data, zoom::View view, std::function<void(zoom::View const&)> changed) {
    auto g = new Graph();
    if (g->init(size, std::move(data), view, std::move(changed))) { g->autorelease(); return g; }
    delete g;
    return nullptr;
}

bool Graph::init(CCSize size, GraphData data, zoom::View view, std::function<void(zoom::View const&)> changed) {
    if (!CCLayer::init()) return false;
    this->setContentSize(size);
    m_data = std::move(data);
    m_view = view;
    m_changed = std::move(changed);
    this->setTouchEnabled(true);
    this->setMouseEnabled(true);
    this->scheduleUpdate();
    redraw();
    return true;
}

float Graph::x(double v) const {
    return kPad + static_cast<float>((v - m_view.from) / m_view.span()) * (this->getContentWidth() - 2 * kPad);
}
float Graph::y(double v) const {
    return kPad + static_cast<float>((std::clamp(v, m_scale.low, m_scale.high) - m_scale.low) / (m_scale.high - m_scale.low)) * (this->getContentHeight() - 2 * kPad);
}
double Graph::valueAt(float x) const {
    return m_view.from + (x - kPad) / (this->getContentWidth() - 2 * kPad) * m_view.span();
}
bool Graph::inside(CCPoint at) const {
    return at.x >= 0 && at.y >= 0 && at.x <= this->getContentWidth() && at.y <= this->getContentHeight();
}

void Graph::viewChanged() {
    redraw();
    if (m_changed) m_changed(m_view);
}

void Graph::showAll() {
    m_view = zoom::View(m_view.first, m_view.last, m_view.least);
    viewChanged();
}

void Graph::redraw() {
    this->removeAllChildren();
    m_over = nullptr;
    float w = this->getContentWidth(), h = this->getContentHeight();
    this->addChild(CCLayerColor::create({0, 0, 0, 90}, w, h));

    std::vector<std::vector<zoom::Piece>> pieces;
    std::vector<zoom::Piece> all;
    for (auto& l : m_data.lines) {
        pieces.push_back(zoom::cut(l.dots, m_view));
        all.insert(all.end(), pieces.back().begin(), pieces.back().end());
    }
    // Zoomed in, the height only follows what's in view.
    m_scale = zoom::fit(all, m_view.whole() || all.empty() ? m_data.normal : std::nullopt, m_data.least, m_data.most);

    auto draw = CCDrawNode::create();
    for (double v = std::ceil(m_scale.low / m_scale.step) * m_scale.step; v <= m_scale.high + 0.01; v += m_scale.step) {
        this->addChild(text(fmt::format("{:.0f}", v), "chatFont.fnt", 0.45f, {-4.f, y(v)}, 1.f, 30.f, kGrey));
        if (!m_data.normal || std::abs(v - *m_data.normal) > 0.01) draw->drawSegment({0.5f, y(v)}, {w - 0.5f, y(v)}, 0.2f, solid({255, 255, 255}, 0.15f));
    }
    if (m_data.normal && *m_data.normal >= m_scale.low && *m_data.normal <= m_scale.high)
        for (float at = 1.f; at + 4.f < w; at += 8.f)
            draw->drawSegment({at, y(*m_data.normal)}, {at + 4.f, y(*m_data.normal)}, 0.3f, solid({255, 255, 255}, 0.5f));
    for (double at : m_data.stripes) {
        if (at < m_view.from || at > m_view.to) continue;
        auto s = CCLayerColor::create({170, 170, 170, 90}, 4.f, h);
        s->setPosition({x(at) - 2.f, 0});
        this->addChild(s);
    }
    for (size_t i = 0; i < pieces.size(); ++i) {
        auto& l = m_data.lines[i];
        for (auto& p : pieces[i]) {
            if (p.x1 == p.x2) draw->drawDot({x(p.x1), y(p.y1)}, l.width + 1.f, solid(l.color));
            else draw->drawSegment({x(p.x1), y(p.y1)}, {x(p.x2), y(p.y2)}, l.width, solid(l.color));
        }
        if (m_data.dots)
            for (auto& d : l.dots)
                if (d.x >= m_view.from && d.x <= m_view.to) draw->drawDot({x(d.x), y(d.y)}, l.width + 1.f, solid(l.color));
    }
    this->addChild(draw, 1);
    for (double at : m_data.labelsAt(m_view))
        this->addChild(text(m_data.labelOf(at), "chatFont.fnt", 0.45f, {x(at), -7.f}, 0.5f, 60.f, kGrey));
    drawHover();
}

// A line where the mouse is, and a box with the values there.
void Graph::drawHover() {
    if (m_over) m_over->removeFromParent();
    m_over = nullptr;
    if (!m_hover || m_data.lines.empty()) return;
    float w = this->getContentWidth(), h = this->getContentHeight();
    double place = std::clamp(valueAt(*m_hover), m_view.from, m_view.to);

    zoom::Dot const* nearest = nullptr;
    for (auto& d : m_data.lines.back().dots)
        if (d.x >= m_view.from && d.x <= m_view.to && (!nearest || std::abs(d.x - place) < std::abs(nearest->x - place))) nearest = &d;
    if (nearest && std::abs(nearest->x - place) > 0.75 && std::abs(x(nearest->x) - x(place)) > 6.f) nearest = nullptr;
    if (nearest) place = nearest->x;

    m_over = CCNode::create();
    this->addChild(m_over, 2);
    auto draw = CCDrawNode::create();
    draw->drawSegment({x(place), 0.5f}, {x(place), h - 0.5f}, 0.3f, solid({255, 255, 255}, 0.6f));
    m_over->addChild(draw);

    std::vector<std::pair<std::string, ccColor3B>> rows = {{m_data.titleOf(place), {255, 255, 255}}};
    if (nearest) {
        for (size_t i = m_data.lines.size(); i-- > 0;) {
            auto& l = m_data.lines[i];
            auto d = std::find_if(l.dots.begin(), l.dots.end(), [&](auto& d) { return d.x == place; });
            if (d == l.dots.end()) continue;
            draw->drawDot({x(d->x), y(d->y)}, l.width + 1.2f, solid(l.color));
            rows.push_back({fmt::format("{}: {:.{}f}", l.name, d->y, m_data.decimals), l.color});
        }
    } else {
        rows.push_back({"not enough runs here", kGrey});
    }
    constexpr float kRow = 10.f, kBoxW = 88.f;
    float boxH = kRow * rows.size() + 4.f;
    auto box = CCLayerColor::create({0, 0, 0, 200}, kBoxW, boxH);
    // On the side with more room.
    box->setPosition({x(place) > w / 2 ? x(place) - kBoxW - 5.f : x(place) + 5.f, h - boxH - 3.f});
    for (size_t i = 0; i < rows.size(); ++i)
        box->addChild(text(rows[i].first, "chatFont.fnt", 0.5f, {5.f, boxH - 2.f - kRow * (i + 0.5f)}, 0.f, kBoxW - 10.f, rows[i].second));
    m_over->addChild(box);
}

void Graph::hoverAt(std::optional<float> x) {
    if (x == m_hover) return;
    m_hover = x;
    drawHover();
}

void Graph::update(float) {
#ifdef GEODE_IS_DESKTOP
    auto at = this->convertToNodeSpace(cocos::getMousePos());
    hoverAt(inside(at) ? std::optional(at.x) : std::nullopt);
#endif
}

Graph::Wheel Graph::scrollWheel(float y, float) {
    auto at = this->convertToNodeSpace(cocos::getMousePos());
    bool used = inside(at) && m_fingers.empty();
    // One notch is 12. Towards you (positive) zooms out.
    if (used) {
        m_view.zoom(valueAt(at.x), std::pow(1.25, std::clamp(y / 12.f, -3.f, 3.f)));
        viewChanged();
    }
    return Wheel(used);
}

void Graph::registerWithTouchDispatcher() {
    CCTouchDispatcher::get()->addTargetedDelegate(this, kCCMenuHandlerPriority, true);
}

bool Graph::ccTouchBegan(CCTouch* touch, CCEvent*) {
    auto at = this->convertTouchToNodeSpace(touch);
    if (!inside(at) || m_fingers.size() >= 2) return false;
    m_fingers.push_back({touch, at.x});
    hoverAt(m_fingers.size() == 1 ? std::optional(at.x) : std::nullopt);
    return true;
}

void Graph::ccTouchMoved(CCTouch* touch, CCEvent*) {
    auto f = std::find_if(m_fingers.begin(), m_fingers.end(), [&](auto& f) { return f.first == touch; });
    if (f == m_fingers.end()) return;
    float now = this->convertTouchToNodeSpace(touch).x, before = f->second;
    if (now == before) return;
    f->second = now;
    if (m_fingers.size() == 2) {
        // The other finger stays on its place, and the graph stretches between them.
        float other = m_fingers[f == m_fingers.begin() ? 1 : 0].second;
        m_view.zoom(valueAt(other), std::max(std::abs(before - other), 10.f) / std::max(std::abs(now - other), 10.f));
    } else {
        m_view.move(valueAt(before) - valueAt(now));
        m_hover = std::clamp(now, 0.f, this->getContentWidth());
    }
    viewChanged();
}

void Graph::ccTouchEnded(CCTouch* touch, CCEvent*) {
    std::erase_if(m_fingers, [&](auto& f) { return f.first == touch; });
}
void Graph::ccTouchCancelled(CCTouch* touch, CCEvent* event) { ccTouchEnded(touch, event); }

}
