#include "core/app/game/post_encounter_screen.h"

#include <cstdio>

#include "core/app/game_internal.h"   // levelStatName
#include "core/model/fight.h"
#include "core/ui/walk_screens.h"

namespace mal {

void PostEncounterScreen::draw(Framebuffer& fb, const PostEncounterHost& host) const {
    const FightResult& r = host.lastFightResult();
    // The ACTUAL change wins: a Bandwidth-shielded LOSS still takes the loss penalty, so a fight
    // can be shielded AND up. SHIELDED is a charge spent and nothing lost.
    const PostEncounterFragState st =
        (r.fragAfter > r.fragBefore) ? PostEncounterFragState::Rose
        : (r.shielded ? PostEncounterFragState::Shielded : PostEncounterFragState::None);
    // "LVL n" and a "STAT +k" for each stat that gained, or null if the fight levelled nothing.
    char lvlBuf[64];   // "LVL n" + up to kLevelStatCount " STAT +k" chips (multi-level lump)
    const char* lvlLine = nullptr;
    int gained = 0;
    for (int i = 0; i < kLevelStatCount; ++i) gained += r.statGain[i];
    if (gained > 0) {
        int off = std::snprintf(lvlBuf, sizeof(lvlBuf), "LVL %d", r.levelAfter);
        for (int i = 0; i < kLevelStatCount && off > 0 && off < (int)sizeof(lvlBuf); ++i)
            if (r.statGain[i] > 0)
                off += std::snprintf(lvlBuf + off, sizeof(lvlBuf) - off, "  %s +%d",
                                     levelStatName(i), r.statGain[i]);
        lvlLine = lvlBuf;
    }
    PostEncounterView v;
    v.bwBefore = r.bwBefore;
    v.bwAfter = r.bwAfter;
    v.bwMax = host.bandwidthMax();
    v.fragState = st;
    v.fragDelta = r.fragAfter - r.fragBefore;
    v.levelLine = lvlLine;
    drawPostEncounter(fb, v);
}

}  // namespace mal
