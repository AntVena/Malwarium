// achievement_banner.h: the home-screen announcement of an unlocked achievement, from the
// beat it opens to the moment it retires. Which rows are due and marking them announced are the
// game's (Game::tickAchievementBanner), and what the plate says is core/ui/achievement_plate.h's;
// this holds what is on screen and for how long.
#pragma once

#include <cstdint>

#include "core/content/content_achievements.h"   // kAchievementWireCap
#include "core/deadline.h"
#include "core/model/wire_set.h"

namespace mal {

class AchievementBanner {
public:
    // The row on screen, by wire number, or -1 for none.
    int wire() const { return wire_; }
    bool showing() const { return wire_ >= 0; }
    // How many unlocks it speaks for: 1 is the named row; more is a burst too long to
    // parade one at a time (a firmware update that retro-awards a back catalogue),
    // collapsed into one "N UNLOCKED" banner that still names `wire`.
    int count() const { return covers_.size(); }
    // The rows themselves, by wire: what is announced once it has been up.
    const WireSet<kAchievementWireCap>& covers() const { return covers_; }
    // The beat it arrived on: drives the wipe-open, and starts its marquee at the head
    // of the line rather than wherever the free-running beat happens to be.
    int openBeat() const { return openBeat_; }
    bool expired(uint32_t nowMs) const { return showing() && !dwell_.pending(nowMs); }

    // What it will say. The dwell is set after, by open(), because the composed copy
    // decides how long it needs.
    void compose(int wire) {
        WireSet<kAchievementWireCap> only;
        only.add(wire);
        composeBurst(wire, only);
    }
    // One banner for all of `rows`, naming `wire`.
    void composeBurst(int wire, const WireSet<kAchievementWireCap>& rows) {
        wire_ = wire;
        covers_ = rows;
    }
    void open(int beat, Deadline dwell) {
        openBeat_ = beat;
        dwell_ = dwell;
    }
    void clear() { *this = {}; }

private:
    int wire_ = -1;
    WireSet<kAchievementWireCap> covers_;
    Deadline dwell_;
    int openBeat_ = 0;
};

}  // namespace mal
