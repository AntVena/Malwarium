// endless_zone.h: the ENDLESS ZONES, the parts of the map with no ladder in them. A zone
// here has no sub-areas, no boss and no shop, so an AreaDef does not fit it: it is one
// walk whose win streak is its depth, against enemies built to the pet's own level, and a
// loss ends the run.
//
// A zone is a row, authored in its own folder (deepweb_dive/, darkweb_crawl/), and what
// two zones do differently is a field on it. The walk, the fight builder, the payouts, the
// story archive and the EXPL list all read the row, so adding a zone is a folder and an
// entry in kEndlessZones. What only the DeepWeb Dive has is its gear (bells, Deep-Learning
// modules, AUTO-REDIVE), and that lives with the dive's own code in the game.
#pragma once

#include "core/content/defs.h"     // LootEntry
#include "core/content/story.h"    // AreaStoryDef
#include "core/render/scene_id.h"  // SceneId

namespace mal {

// The curve a zone's enemies follow as the streak climbs. Every depth below is counted
// from the end of `foothold`.
struct EndlessCurve {
    int levelOffset;     // on top of the pet's own level; 0 opens at parity
    int levelPerLog2;    // levels per doubling of depth: steep early, flat late
    int foothold;        // wins before depth starts to count
    int budgetPct;       // stat points, as a % of the pet's surplus over kEndlessParLevel
    int depthsPerPoint;  // one more stat point per this many depths; the term that ends a run
    // The depth its kits are drawn at from the first fight (deepWebMoveIds' rungs). 0
    // climbs the rungs with the streak.
    int kitDepth;
};

struct EndlessPay {
    int xpPct;           // of the flat wild-win XP every ladder rung pays
    int bitsPctPerLog2;  // extra Bits per doubling of depth...
    int bitsMaxPct;      // ...and where that stops
    int sigilEvery;      // a Cant sigil every this many wins deep; 0 teaches none
};

// What a zone meets that has no 'Pedia entry: a body, called by one of the zone's words and
// its own noun ("Socket" + "Drifter") and carrying one of the zone's strays. The noun says
// what the sheet shows, so a name never promises a shape the fight does not have.
struct EndlessBody {
    const char* noun;
    const char* sprite;
    int fromDepth;  // the streak it starts turning up at
    int maxHealth;
    int speed;
    int powerPct;
    int defense;
};

// How EXPL's ENDLESS list words the zone.
struct EndlessWords {
    const char* enter;    // the row's tag while it is open
    const char* running;  // ...and while the walk is in it
    const char* hint;     // the hint band with the cursor on it
    const char* best;     // the detail line; the pet's best depth as %d, first
    const char* noRun;    // ...and before it has one
};

struct EndlessZoneDef {
    const char* name;
    const char* badge;  // the short name the walk badge and the archive carry
    const char* icon;
    SceneId scene;      // where its fights are staged; None = the pet's home
    EndlessWords words;
    // The area that opens it, by id: a rung is not an identity. Reaching that area opens
    // the zone, or clearing it does where `opensOnClear` is set.
    const char* unlockAreaId;
    bool opensOnClear;
    // The roster's own that live here, by id (kWildMalbeastIds, wild_roster.h), at any depth.
    const char* const* wildIds;
    int wildCount;
    // The nameless ones, shallowest first. A body stays in the draw below the depth it joins
    // at, so a run meets more kinds of thing the deeper it gets. Growing any of these three
    // lists is one new entry: each meeting draws from all of them.
    const EndlessBody* bodies;
    int bodyCount;
    const char* const* nameWords;
    int nameWordCount;
    const char* const* strayIds;  // the signature moves they carry
    int strayCount;
    EndlessCurve curve;
    EndlessPay pay;
    bool scrambled;        // every fight runs with the A+C picker scrambled
    const char* const* modPoolIds;
    int modPoolCount;
    const LootEntry* wildLootPool;
    int wildLootPoolCount;
    AreaStoryDef story;    // only the AreaIntro beat can fire: there is no gauntlet here
};

extern const EndlessZoneDef kDeepWebDive;
extern const EndlessZoneDef kDarkWebCrawl;

// In the order the ENDLESS list draws them. The place in this list is the zone's sector
// past the ladder (kDeepWebSector, area_defs.h) and its slot in Pet::bestDepth, so a new
// zone goes on the end.
inline constexpr const EndlessZoneDef* kEndlessZones[] = {&kDeepWebDive, &kDarkWebCrawl};
constexpr int kEndlessZoneCount = sizeof(kEndlessZones) / sizeof(kEndlessZones[0]);
constexpr int kDeepWebZone = 0;
constexpr int kDarkWebZone = 1;
static_assert(kEndlessZones[kDeepWebZone] == &kDeepWebDive);
static_assert(kEndlessZones[kDarkWebZone] == &kDarkWebCrawl);

}  // namespace mal
