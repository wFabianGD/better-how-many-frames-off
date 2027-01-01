// Keeps the stats and sessions of the level you're playing and saves them to the mod's save folder.
#pragma once

#include "score.hpp"
#include "stats.hpp"

#include <Geode/Geode.hpp>

#include <string>

namespace store {

void open(GJGameLevel* level);  // loads this level's stats
void save();                    // writes them, if anything changed
void changed();                 // call after changing current()
void reset();                   // forgets the spots, runs and clicks of this level, but not the sessions
void leave();                   // saves and notes when you left, call when quitting the level
stats::Level& current();

// Ends a run: files it and its clicks, and adds it to the session. `end` as in stats::Start::runs,
// `length` in ticks.
void addRun(stats::Start& start, int end, int length, std::vector<score::Input> const& inputs);
void nearMiss(double off);  // the last death could be measured, in ticks

// Call on every frame, for the time played and the FPS. After something that takes long but isn't the
// game being slow, call skipFrame.
void frame();
void skipFrame();

// The sessions on this level, oldest first. The last one is the one you're playing.
std::vector<score::Session> const& sessions();
std::vector<score::Session> allSessions();  // on every level. Reads them all, so don't call this often.
void resetSessions();
std::optional<score::Tired> tired();        // would a break help? Follows the settings.

// The start position you're playing from.
void setHere(float x, float y);
bool isHere(stats::Start const& start);

// "1.60 frames late", "release 1.60 frames early", "missed click by 1.60 frames (6.7 ms)"...
std::string describe(double ticks, bool release, bool missed, bool unsure);

// "1.60 frames" or "6.7 ms", whichever the settings ask for (frames for both, to keep it short). Ignores the sign.
std::string amount(double ticks);

}
