// The popup: how it's built, where it goes, and the editor for moving and resizing it.
#pragma once

#include <Geode/Geode.hpp>

#include <optional>
#include <string>
#include <vector>

namespace panel {

constexpr int kPopupTag = 0xF7A3E;
constexpr float kMinScale = 0.25f, kMaxScale = 3.f;  // same as the popup-scale setting in mod.json

struct Content {
    std::string title, subtitle;
    cocos2d::ccColor3B accent;
    std::optional<int> meterPos;     // the box that would have worked, counted from the middle one
    int meterEnd = 0;                // the last box that would have worked, 0 = only that one
    std::vector<std::string> extra;  // more lines under the subtitle
};

// Where the popup is: 0 to 100 goes from edge to edge, however big it is.
struct Layout {
    float x = 50.f, y = 93.f, scale = 1.f;

    static Layout load();
    void save() const;  // without showing the preview
    cocos2d::CCPoint center(cocos2d::CCSize const& size) const;                 // `size` is the unscaled popup
    void moveTo(cocos2d::CCPoint center, cocos2d::CCSize const& size);  // stays on the screen
};

// The popup itself, centered on its own position. Its content size is how big it is at scale 1.
cocos2d::CCNode* build(Content const& content);

void show(cocos2d::CCNode* parent, Content const& content);

// Shows a picture instead, where the popup would be. Returns false if it couldn't be loaded.
bool showPicture(cocos2d::CCNode* parent, char const* sprite);

// Lets you drag and resize the popup. Hides `behind` while it's open.
void openEditor(cocos2d::CCNode* behind);

}
