// The buttons in the pause menu: timing stats, the session graph, and moving the popup.

#include "panel.hpp"
#include "session_menu.hpp"
#include "stats_menu.hpp"
#include "store.hpp"

#include <Geode/modify/PauseLayer.hpp>

using namespace geode::prelude;

class $modify(HFPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        store::skipFrame();
        auto play = PlayLayer::get();
        if (!play || play->m_isPlatformer) return;

        auto circle = [](char const* icon, CircleBaseColor color) {
            auto sprite = CCSprite::createWithSpriteFrameName(icon);
            return CircleButtonSprite::create(sprite ? sprite : CCSprite::create(), color, CircleBaseSize::Small);
        };
        std::vector<CCNode*> buttons;
        if (Mod::get()->getSettingValue<bool>("pause-button")) {
            bool hint = Mod::get()->getSettingValue<bool>("delay-hint") && stats::sameEverywhere(store::current());
            auto sprite = hint ? circle("exMark_001.png", CircleBaseColor::Pink) : circle("GJ_timeIcon_001.png", CircleBaseColor::Green);
            auto button = CCMenuItemExt::createSpriteExtra(sprite, [](auto) { openStatsMenu(); });
            button->setID("timing-stats-button"_spr);
            buttons.push_back(button);
        }
        if (Mod::get()->getSettingValue<bool>("session-button")) {
            bool tired = store::tired().has_value();
            auto sprite = circle("GJ_sTrendingIcon_001.png", tired ? CircleBaseColor::Gray : CircleBaseColor::Green);
            if (tired) sprite->setColor({255, 150, 50});  // there is no orange one
            auto button = CCMenuItemExt::createSpriteExtra(sprite, [](auto) { openSessionMenu(); });
            button->setID("performance-button"_spr);
            buttons.push_back(button);
        }
        if (Mod::get()->getSettingValue<bool>("editor-button")) {
            auto button = CCMenuItemExt::createSpriteExtra(circle("edit_freeMoveBtn_001.png", CircleBaseColor::Green),
                [this](auto) { panel::openEditor(this); });
            button->setID("edit-popup-button"_spr);
            buttons.push_back(button);
        }
        if (buttons.empty()) return;

        // The side menu comes from the Node IDs mod. Without it, use a menu of our own.
        if (auto menu = this->getChildByID("right-button-menu")) {
            for (auto b : buttons) menu->addChild(b);
            menu->updateLayout();
        } else {
            auto own = CCMenu::create();
            own->setPosition({CCDirector::get()->getWinSize().width - 30.f, 40.f});
            for (size_t i = 0; i < buttons.size(); ++i) {
                buttons[i]->setPosition({0, 45.f * i});
                own->addChild(buttons[i]);
            }
            this->addChild(own, 10);
        }
    }
};
