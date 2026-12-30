// Keeps the stats of the level you're playing and saves them to the mod's save folder.
#pragma once

#include "stats.hpp"

#include <Geode/Geode.hpp>

#include <string>

namespace store {

void open(GJGameLevel* level);  // loads this level's stats
void save();                    // writes them, if anything changed
void changed();                 // call after changing current()
void reset();                   // forgets everything about this level
stats::Level& current();

// The start position you're playing from.
void setHere(float x, float y);
bool isHere(stats::Start const& start);

// "1.60 frames late", "release 1.60 frames early", "missed click by 1.60 frames"...
std::string describe(double ticks, bool release, bool missed, bool unsure);

// "1.60 frames" or "6.7 ms", whichever the settings ask for. Ignores the sign.
std::string amount(double ticks);

}
