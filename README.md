# Framed (Geode mod for Geometry Dash 2.2091 and 2.2081)

*Called "Better How Many Frames Off?" before v1.12.0. The mod ID and this address are still the old ones, so your stats and the updates keep working.*

A modified version by FabianGD of [How Many Frames Off?](https://github.com/Grief618/how-many-frames-off), built for practicing hard levels. **I am not the creator of the original mod: that is taiagoglazer, and all credit for it goes to them.** Please don't report problems with this version there.

When you die, it finds the closest frame where a click would have saved you and tells you how many frames early or late you were. On top of the original it shows:

- **Click window:** how big the gap was that you had to hit, like `window: 1.35 frames`.
- **Trend:** if you're usually late or early at this click, from your last 20 deaths to it.
- **Spread:** if you're off the same way every time, or inconsistent.
- **Pass rate:** how often you get past the spot when you reach it.
- **Timing Stats** in the pause menu: the spots you die at, with a tab for each start position. Sort them by place, most early, most late or pass rate, and click one for its stats. Also gives a hint when you're off by the same amount everywhere, which can mean input delay.
- **Performance** in the pause menu: a graph of how well you're playing this session, your older sessions, the all-time accuracy of the level, and what goes along with playing better or worse. The button turns orange when a break could help.
- **Edit popup** in the pause menu: drag the popup where you want it and resize it by its corners.

Each one has its own setting.

## Which file do I need?

Every release has two files with the same features. Your Geometry Dash version decides which one you need:

| File ends in | Geometry Dash | Geode | Platforms |
| --- | --- | --- | --- |
| `-gd2.2091.geode` | 2.2091 | 6.2.0 or newer | Windows, Android, macOS |
| `-gd2.2081.geode` | 2.2081 | 5.11.2 | Windows |

Install only one of them, and delete the older file if you copy it into the `mods` folder by hand.

## Updates

The mod checks the [releases of this version](https://github.com/wFabianGD/better-how-many-frames-off/releases) when you open the main menu, at most every 30 minutes. It installs a newer one for your Geometry Dash version, and it loads the next time you start GD. Turn off "Update automatically" in the settings if you don't want that. Versions before 1.8.0 can't do this yet, so update those by hand once.

## How it works

1. On every physics tick (240 per second) it saves a snapshot of your player. It's the same data practice-mode checkpoints use. It also records the player physics calls GD made that tick, and every click with its exact position inside the tick. That's how mid-tick clicks from Click Between Frames are handled.
2. When you die, it rewinds your player a little and replays those calls with your real clicks. A tick gets split wherever a click landed inside it. The mod first checks that the replay dies on the same tick you really did. If it doesn't, the replay can't be trusted and nothing is shown.
3. It tries three kinds of fixes: moving your whole last tap (cube, ball, orbs), moving only your last release (wave, ship, UFO holds), and moving only your last press. Each one moves one tick at a time until a replay survives, then narrows down to the exact fraction of a tick. The closest fix wins. That's where decimals like `7.21 frames late` or `release 1.40 frames early` come from.
4. If you didn't click near the death, it tries adding a tap or a hold. If you were still holding when you died, it tries adding a release. If one of your real inputs from the last 250 ms is about as close (within half a tick) as an added click or release, the real one wins. The popup says which one it found: `missed click by 0.16 frames` means you didn't click, and `held 0.16 frames too long` means you didn't let go. A `~` before the number means a closer input couldn't be checked, so it may not be exact.

A result only shows if the replay with your real inputs dies on exactly the same tick you did.

The replays take a few ms of every frame until they're done. If you respawn before that, the rest is done at once. If the level changes too much in the meantime to match your real death, the result gets a `~`, and after the third time in a level it measures in one go there again.

The replay runs after you're already dead, so it can't change your attempt. Only the experimental noclip setting replays while you're still playing.

## How the stats work

- Every start position has its own stats. Practice mode, platformer levels and runs where noclip saved you don't count.
- **Noclip deaths** (experimental, off by default): also shows the popup when noclip saves you. The game can stutter for a moment at every hit.
- Two deaths are the same spot if the click that would have saved you was needed within 10 ticks (42 ms) of the same moment. Clicks and releases are kept apart.
- The trend only uses close calls inside your frame window. "Very far off", "can't measure" and `~` results are left out. It shows up after 5 deaths.
- The pass rate counts every run. The spot is the stretch where missing the click has killed you, so dying there counts as a fail whatever killed you.
- Deaths hidden by "Only show past %" or "Only show for runs of at least %" count for the pass rate, but aren't measured, so not for the trend.
- `window: at least ...` means the end of the gap wasn't found: it's bigger than 100 ms, measuring took too long, or the click can't be moved any further.
- Stats are saved per level ID, so they survive a level update. If the update moved things, reset them in the pause menu. Your own levels go by name.

## How the scores work

**All-time accuracy** goes from 0 to 100. Every time you get to a place you've died at counts as one attempt, and it's about how often you die there: `-10 * log2(deaths / attempts)`. So 0 means you die every time, and **dying half as often is always 10 points more**. A plain percentage would be between 90 and 99 almost all the time and hardly move.

- Newer runs count more: one from 200 runs ago counts half. So it shows how you play now, and next to it is the best it has been for each start position, with at least 50 runs.
- It only counts whether you got past. How far off your misses are is its own number, the average miss.
- A place you've died at only once counts for that death, but not for the times you got past it.
- With fewer than about 200 runs it still goes up a bit by itself, as it gets to know the places you die at. Below 50 runs it's grey.

The numbers of a **session** compare you with yourself instead. 100 is how you usually play the same parts, higher is better:

- **Accuracy:** how many times you'd normally have died on the way you got, divided by how many times you did.
- **Consistency:** how far you normally are from your usual moment for a click, divided by how far you are now. Every click counts, not only the ones you die at. It says "learning" until there are 100 clicks that you've made at least 10 times before.
- **Performance:** both together, `sqrt(accuracy * consistency)`. Just the accuracy while the consistency is still learning.

Some details:

- The history tab shows the performance of every session. Each one is compared with what was normal when it began, so it moves along as you get better. For your progress over a long time, look at the all-time accuracy.
- What's normal is worked out when a session starts, from your older runs, and newer ones count more. Without at least 20 older runs from a start position, it's compared with your first runs there in this session.
- Every point on the graph is the last 5 minutes together, or up to 10 if there were few runs. There is a gap where that's not enough to say anything.
- Zoom the graph with the mouse wheel or two fingers, and drag it left and right. Hover over it or tap it for the exact values.
- A session is one level. It goes on if you come back within 10 minutes. 2 minutes or more without playing is a break.
- The break hint compares the last 8 minutes with your best 10 since the last break. In simulated 2-hour sessions where nothing really got worse, it was still wrong in up to 1% (Low), 5% (Medium) and 20% (High) of them.
- Practicing something new or playing differently on purpose also lowers the score. It can't tell that from being tired.
- Sessions are saved as one line per minute, not per run.

## Limits

- The player and nearby objects are rewound, but level triggers aren't run again. If the replay can't match your real death, it says "can't measure" instead of guessing.
- Nothing is recorded after you die, so moving objects are assumed to keep going the same way.
- A replay counts as a survive if it lives about 0.2 s past where you died.
- It turns itself off in platformer levels.
- In duals both players are replayed. Normally one click moves both players, so a fix moves or adds the click for both. In 2-player mode only the dead player's clicks are changed.

## Build

Both versions come from the same code. The Geode SDK you build with decides which one you get:

| Geometry Dash | Geode SDK | Geode CLI | Compiler on Windows |
| --- | --- | --- | --- |
| 2.2091 | 6.2.0 | 4.0.1 or newer | Clang (Visual Studio 2022's own compiler fails on the SDK) |
| 2.2081 | 5.11.2 | 3.9.0 | Visual Studio 2022 |

You also need CMake, and Ninja for 2.2091. Set `GEODE_SDK` to the SDK you want, use a separate build folder for each, and keep its path short.

For 2.2091, in the "x64 Native Tools Command Prompt" with Clang in your `PATH`:

```bat
cmake -S . -B D:\hfb91 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_SCAN_FOR_MODULES=OFF "-DGEODE_CODEGEN_CMAKE_ARGS=-DCMAKE_C_COMPILER=clang;-DCMAKE_CXX_COMPILER=clang++;-G Ninja" -DGEODE_TARGET_PLATFORM=Win64 -DGEODE_DONT_INSTALL_MODS=ON
cmake --build D:\hfb91 --parallel
```

For 2.2081:

```bat
cmake -S . -B D:\hfb81 -A x64 -DGEODE_DONT_INSTALL_MODS=ON
cmake --build D:\hfb81 --config RelWithDebInfo --parallel
```

- `src/gd_versions.hpp` has the differences between the two Geometry Dash versions. Write new code with the 2.2091 names. If a field has another name in 2.2081, add it there.
- `mod.json` is written for 2.2091. CMake makes the 2.2081 copy of it.
- `tests/stats_test.cpp`, `tests/score_test.cpp` and `tests/zoom_test.cpp` test the stats, the scores and the graph's zoom without the game.
- GitHub Actions builds both versions on every push. Pushing a version tag, like `v1.6.0`, puts both files in a release.

## Contact

Found a bug in this version, or have an idea? Message me on Discord: **wfabiangd**

## Credits

- **[taiagoglazer](https://github.com/Grief618)** made the original mod, [How Many Frames Off?](https://github.com/Grief618/how-many-frames-off): the idea, and the recording and replay that measure your death.
- **[FabianGD](https://github.com/wFabianGD)** made this modified version. The changes were written with the help of an AI (Claude).
- **[theyareonit](https://github.com/theyareonit)** made [Click Between Frames](https://github.com/theyareonit/Click-Between-Frames), which the click splitting is adapted from.

## License

MIT, like the original. See [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
