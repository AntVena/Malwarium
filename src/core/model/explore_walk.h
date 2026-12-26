// explore_walk.h: the explore walk, a run (CONTRIBUTING, "Where state lives"). One walk on
// the idle habitat, from arming an area (or an endless zone) until a stop, a loss or a
// crisis ends it. Runtime-only: a reboot ends it, and the save keeps nothing of it, so
// what rides along with it (an escort, a run's arming) ends there too.
//
// Game holds the last walk after it ends, inactive: EXPL opens with its cursor on the area
// last walked, and the screens that report on a walk that just ended (the post-encounter
// readout, a Wi-Fi event's banner) still name its area. The next start replaces it whole.
#pragma once

#include <cstdarg>
#include <cstdio>

#include "core/content/areas/area_defs.h"   // endlessZone
#include "tunables.h"                       // kExploreStreakToBoss

namespace mal {

// What a depth device arms for an endless run: depth per win, and the extra pay per win.
// The pet holds one for its next run of each zone (ZoneGear::next); a run takes it over as
// it starts, and a device used mid-run writes the run's own.
struct DepthArming {
    int depthMultiplier = 1;
    int stepBonusPct = 0;
};

struct ExploreWalk {
    bool active = false;
    int sector = 0;      // the armed area, or kDeepWebSector / kDarkWebSector
    int sub = 0;         // the armed sub-area; 0 on an endless zone
    // Wins on the armed sub-area toward its boss; on an endless zone, the depth.
    int streak = 0;
    int steps = 0;       // steps this walk; the lifetime count is the Operator's
    int stepBeat = 0;    // heartbeats since the last auto-step (the step pacer)
    // Heartbeats a hands-off event screen (Wi-Fi, a shop, a guardian) has been held.
    // Each event zeroes it as it opens.
    int eventBeat = 0;
    // The line under the walk's badge: what the last resolved event left behind. Wide
    // enough for the longest line a resolver composes ("<item> - OPEN IN VAULT (A+C)" with
    // the widest cache name); wrapped to two lines on screen.
    char flavor[48] = "";

    // What rides along for this walk only, and ends with it.
    // Wild fights left with a friend or a guardian's escort at the pet's side.
    int escortBattles = 0;
    // In an endless zone: the run's arming, and the pay bonus of whatever started it deep.
    DepthArming arming;
    int startBonusPct = 0;
    // Set as an endless run ends in a loss with its zone's auto-restart on: the next run
    // starts as the loss's readout closes (Game::returnToExplore). Read off the ended walk;
    // anything else that ends the walk before then calls it off.
    bool restart = false;

    static ExploreWalk started(int sector, int sub, int streak) {
        ExploreWalk w;
        w.active = true;
        w.sector = sector;
        w.sub = sub;
        w.streak = streak;
        return w;
    }
    // The endless zone it is in, or null on the ladder and once it has ended.
    const EndlessZoneDef* zone() const { return active ? endlessZone(sector) : nullptr; }
    // That zone's place in kEndlessZones. Off the ladder only, and good after the run ends.
    int zoneIndex() const { return sector - kAreaCount; }
    // The Dive by name: its depth is its species' record too.
    bool inDive() const { return zone() == &kDeepWebDive; }
    // Wins left before the armed sub-area's boss, or on a cleared one before auto-progress
    // steps on.
    int winsToBoss() const {
        return streak < kExploreStreakToBoss ? kExploreStreakToBoss - streak : 0;
    }
    void win() { streak += zone() ? arming.depthMultiplier : 1; }
    __attribute__((format(printf, 2, 3))) void say(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        std::vsnprintf(flavor, sizeof(flavor), fmt, args);
        va_end(args);
    }
    // Losing an endless run with its zone's auto-restart on asks for the next one.
    void lose(bool autoRestart) {
        const bool endless = zone() != nullptr;
        end();
        restart = endless && autoRestart;
    }
    // A stop, a loss or a crisis. The streak is per walk, so it goes with it.
    void end() {
        active = false;
        streak = 0;
        escortBattles = 0;
        arming = DepthArming{};
        startBonusPct = 0;
        restart = false;
    }
};

}  // namespace mal
