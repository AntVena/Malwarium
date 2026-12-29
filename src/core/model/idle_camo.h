// idle_camo.h: the colour drift a resting pet plays in the habitat, for a line that wears others'
// colours (CreatureLine::wearsBorrowedColours). A fight shows it on a borrowed cast; here it
// happens on a clock of its own, rarely enough to feel like catching the pet at it.
//
// This says only WHEN, and which turn of the rotation is up. Whose colours a turn names is the
// habitat's (restingCamoSprite).
#pragma once

#include <cstdint>

#include "core/render/camo.h"   // camoAdvance: one grain of scatter for every FX_CAMO

namespace mal {

// In heartbeats: ~40s in its own colours, then ~6s drifted.
constexpr int kIdleCamoRestBeats = 160;
constexpr int kIdleCamoWearBeats = 24;

class IdleCamo {
public:
    // One heartbeat. `wearer`: this creature does this at all. Passed every beat, as
    // IdleWander::step's locomotion is, so a hatch or a loaded save needs no reset.
    void step(bool wearer) {
        if (!wearer) { beat_ = 0; slot_ = 0; level_ = 0; return; }
        const bool wasWorn = worn();
        if (++beat_ >= kIdleCamoRestBeats + kIdleCamoWearBeats) beat_ = 0;
        // As a drift BEGINS: the level is still falling out of the old palette after one ends.
        if (worn() && !wasWorn) ++slot_;
        level_ = camoAdvance(level_, worn());
    }

    // How far into the borrowed palette, 0..255: drawSpriteCamo's level.
    uint8_t level() const { return level_; }

    // Counts from the first drift and never wraps: the habitat takes it modulo the families there
    // are.
    int slot() const { return slot_; }

private:
    bool worn() const { return beat_ >= kIdleCamoRestBeats; }

    int beat_ = 0;
    int slot_ = 0;
    uint8_t level_ = 0;
};

}  // namespace mal
