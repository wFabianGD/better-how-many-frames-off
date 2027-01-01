# v1.12.0

- The mod is called **Framed** now, and has a new logo. It was "Better How Many Frames Off?" before. Your stats and settings stay, and it updates itself like always.

# v1.11.0

- The popup can show frames and milliseconds together, like "1.80 frames (7.5 ms) late". Choose Frames, Milliseconds or Both in the settings.

# v1.10.0

- Waltuh mode, an easter egg in the settings for when you're not even close. Off by default.

# v1.9.1

- The history shows the performance of every session instead of the accuracy.
- The history can be zoomed and scrolled like the session graph, also with only a few sessions.

# v1.9.0

- New scale for the all-time accuracy: dying half as often is always 10 points more. Before, almost everything was between 90 and 99. **Your numbers are lower than before because of that, you didn't get worse.**
- Newer runs count more for the all-time accuracy, and every start position shows its best value so far.
- Near misses don't give points any more. How far off you are is its own number now: the average miss.

# v1.8.0

- No more freeze after a death: the calculation is spread over many frames instead of one. The results are the same, and the popup shows up a moment later. New setting: Balanced or Smooth.
- Saving the stats no longer makes the game stutter.
- Automatic updates are back, now for this version: it checks FabianGD's GitHub from the main menu, and a newer version loads the next time you start GD. You can turn this off in the settings.

# v1.7.1

- The graphs can be zoomed with the mouse wheel (or two fingers) and dragged left and right. The height follows what's in view, and "Show all" goes back.
- Hover over a graph, or tap it, to see the exact values there.
- Fixed the lines going over the edge of the graph.

# v1.7.0

- New Performance menu in the pause menu, with a graph of how well you're playing this session: performance, accuracy and consistency, compared with how you usually play the same parts. Breaks are marked, and older sessions stay.
- All-time accuracy from 0 to 100 for the level and every start position. It uses the runs you already have.
- Consistency: how much the timing of the same click changes from run to run, also for clicks that worked. Starts learning with this version.
- Break hint: the button turns orange when you're playing clearly worse than earlier in the session. Can be turned off or made more or less sensitive.
- Influences: how you play depending on the time played, breaks, the time of day, FPS and stutters.

# v1.6.0

- Now also for Geometry Dash 2.2091, on Windows, Android and macOS. The 2.2081 version for Windows continues next to it, with the same features.

# v1.5.0

- The sorting buttons in Timing Stats have icons now, with the current order written under them.
- New button with a skull: choose if spots with fewer than 5 deaths are grey and go last, or are sorted like the rest. It remembers your choice, and also works when sorting by percentage.
- New experimental setting: show the popup for deaths that noclip saved you from. Off by default, and never counted in the stats.

# v1.4.1

- The description now says what this version changes and who made the original.
- New mod ID: fabiangd.better-how-many-frames-off.

# v1.4.0

- The spots in Timing Stats are now a scrolling list, and can be sorted by percentage, most early, most late and pass rate. Spots with fewer than 5 deaths are grey and go last, except by percentage.
- Less work while you play and after a death, with the same results.
- Fixed the same start position sometimes showing up as two tabs.

# v1.3.0

- New Timing Stats menu: a tab for every start position with the spots you die at. Click a spot to see its stats.
- The popup no longer says "closest click that would have saved it".
- When the mod is turned off, it doesn't record anything while you play anymore. Takes effect on the next attempt.

# v1.2.0

- New button in the pause menu: drag the popup where you want it and resize it by its corners. It snaps to the middle of the screen.

# v1.1.0

- New settings: move the popup anywhere on the screen. Applying a new position or size shows a preview.
- The popup size now goes from 0.25 to 3.

# v1.0.0 (Better How Many Frames Off?)

- Based on How Many Frames Off? v1.3.2, changed to run on GD 2.2081.
- New: click window, trend, spread and pass rate in the popup.
- New: Timing Stats in the pause menu, with an input delay hint and a reset button.
- Removed the automatic updates, which would have replaced this version with the original.

The changes below are from the original mod.

# v1.3.2

- Fixed the game crashing when you die as a ship with a custom ship fire.
- More accurate on spider and near the floor or ceiling of flying sections: the replay used where they were after you died, not when you clicked.
- Less lag when you die on levels with lots of moving objects.

# v1.3.1

- The mod now updates itself: it checks GitHub from the main menu, installs a newer version, and it loads the next time you start GD. You can turn this off in the settings.
- If you released or clicked too early or late just before dying, the popup now blames that instead of a click or release you never made, when both are about equally close.
- If you didn't click, it says "missed click by 0.16 frames" instead of "late". If you never let go, it says "held 0.16 frames too long".
- More accurate around moving, invisible and area-triggered objects: the replay could miss or hit them where they weren't.
- More accurate around orbs: the replay could fire an orb you were already inside a second time.
- If a closer click couldn't be checked, the number now starts with "~", or the popup says "probably far off".

# v1.3.0

- New setting: show milliseconds instead of frames.
- Fixed portal circles, pulses, flashes and other effects going off when you die.
- The camera can't jump or zoom after a death because of the mod anymore.

# v1.2.0

- New setting: only show the popup for runs of at least a certain length, like 20%. Works from start positions too.

# v1.1.1

- Fixed the cube and robot (or other modes) showing on top of each other after a death
- Works properly with noclip

# v1.1.0

- Your wave trail stays on screen when you die
- More accurate replays: speed portals, orbs, pads, dashes, moving objects and Click Between Frames clicks
- Tight wave and ship sections no longer count as "very far off" just because the next wall comes up quickly
- Works in duals
- CPS counters no longer jump when you die
- New settings: only show past a percent, hide "very far off", and popup size
- One file for Windows, macOS and Android. The Android and macOS versions are new and haven't been tested much, so please report problems.

To install, put the `.geode` file in your `geode/mods` folder and restart the game.
