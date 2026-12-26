#include "core/model/wild_roster.h"

#include <algorithm>
#include <cstring>
#include <set>
#include <string>

#include "core/content/areas/area_defs.h"

namespace mal {

// The whole wild-malbeast roster, in BIT order: row i is number i in the Operator's malbeastsSeen /
// malbeastsDefeated sets, so rows are only appended. Inserting one would hand a save's
// bits to the wrong creatures. Each wild carries its OWN SPR_MALBEAST_* sheet
// (tools/gen_malbeast_art.py), so a player can tell one encounter from another at a
// glance rather than meeting recolours of the same dog. The names here are the source of
// truth for kWildMalbeastIds below and for the 'Pedia (tools/dump_content.cpp prints
// this table). Base stats are the design values; the wild challenge buff (kWildEnemy*Pct) is
// applied uniformly in makeEnemyCombatant off the isWild flag, so the rows stay readable
// and bosses/Sim (which reuse the shape) are unaffected.
//
// The last field is the creature's own SIGNATURE (CombatEnemy::signatureMoveId): the one
// move that is ITS, carried past the depth ladder that overwrites everything else in the
// row. The moveIds beside it are the baseline and survive only at the shallowest sub-area;
// the signature is what a body says about itself at every depth, and what makes beating
// this one worth more than beating the other one at the same rung. The rows are in
// content_moves.cpp under "Wild SIGNATURES".
namespace {
const CombatEnemy kWildRoster[kWildMalbeastCount] = {
    // Tier 1: Citrus Circuit.
    {"GlitchHog", "SPR_MALBEAST_GLITCHHOG", 1, 35, 9, {"quick_jab"}, true, "screen_tear"},
    {"Segfault Pup", "SPR_MALBEAST_SEGFAULT_PUP", 1, 30, 10, {"quick_jab"}, true,
     "wild_pointer"},
    // Tier 2: Pirate Bayou.
    {"Packet Wraith", "SPR_MALBEAST_PACKET_WRAITH", 2, 55, 12,
     {"quick_jab", "packet_storm"}, true, "dropped_packet"},
    {"Cache Ghoul", "SPR_MALBEAST_CACHE_GHOUL", 2, 50, 13, {"quick_jab", "packet_storm"},
     true, "stale_read"},
    // Tier 3: the first two the Deepweb Dive fields, and any area past the Bayou that names
    // no pair of its own.
    // The apex gets a bigger 64x56 cell than the 56x48 the rest of the roster uses: drawn
    // from its own frame size, so nothing else needs to handle it.
    {"Buffer Wyrm", "SPR_MALBEAST_BUFFER_WYRM", 3, 80, 14, {"packet_storm", "fork_bomb"},
     true, "coil_overrun"},
    {"Kernel Leviathan", "SPR_MALBEAST_KERNEL_LEVIATHAN", 3, 85, 13,
     {"packet_storm", "fork_bomb"}, true, "ring_zero"},
    // From here on every row is the tier-3 frame (kWildBodyFrameHealth, kWildBodyFrameSpeed,
    // 100% power, 0 DEF) reshaped zero-sum, so a pair costs what the deep pair does and
    // differs in how it is built. The trailing pair is power% and DEF.
    //
    // Net-Sea Crossing (AreaDef::wilds). Adware bloats into Health and loses its feet; a
    // free trial is quick and bites, and has nothing behind it.
    {"Bloatfish", "SPR_MALBEAST_BLOATFISH", 3, 100, 11, {"packet_storm", "fork_bomb"}, true,
     "bundled_extras", 96, 0},
    {"Trialobite", "SPR_MALBEAST_TRIALOBITE", 3, 70, 14, {"packet_storm", "fork_bomb"}, true,
     "free_trial", 104, 0},
    // Napstorrent Moors. A hoax regrows what is cut off it, so it walls; a fuzzer throws
    // input as fast as it can and breaks easily.
    {"Hoaxolotl", "SPR_MALBEAST_HOAXOLOTL", 3, 88, 11, {"packet_storm", "fork_bomb"}, true,
     "urban_legend", 96, 14},
    {"Fuzzard", "SPR_MALBEAST_FUZZARD", 3, 70, 16, {"packet_storm", "fork_bomb"}, true,
     "fuzz_test", 96, 0},
    // Castle Rapidscare. Stone on the battlements, slow and hard to chip; an ambusher in
    // the moat that is on you before you see it.
    {"Garbagoyle", "SPR_MALBEAST_GARBAGOYLE", 3, 88, 12, {"packet_storm", "fork_bomb"}, true,
     "deallocate", 92, 14},
    {"Gatorway", "SPR_MALBEAST_GATORWAY", 3, 76, 14, {"packet_storm", "fork_bomb"}, true,
     "ambush"},
    // The Silk Lode. A window that will not close soaks everything thrown at it; a
    // termite has no shell and eats through yours.
    {"Black Window", "SPR_MALBEAST_BLACK_WINDOW", 3, 94, 12, {"packet_storm", "fork_bomb"}, true,
     "unclosable", 96, 0},
    {"Terminite", "SPR_MALBEAST_TERMINITE", 3, 70, 14, {"packet_storm", "fork_bomb"}, true,
     "hollow_out", 104, 0},
    // The Darkweb Crawl's own pair, scaled to the pet like the Dive's. An
    // untraceable thing is gone before it is hit; a weaponized vuln is all payload.
    {"Anonymouse", "SPR_MALBEAST_ANONYMOUSE", 3, 70, 15, {"packet_storm", "fork_bomb"}, true,
     "untraceable"},
    {"Vulnture", "SPR_MALBEAST_VULNTURE", 3, 70, 13, {"packet_storm", "fork_bomb"}, true,
     "weaponized", 108, 0},
};
}  // namespace

// The fixed wild-malbeast roster (wild_roster.h): slugged ids matching kWildRoster's display
// names above, in bit-position order for Game's seen/defeated masks.
const char* const kWildMalbeastIds[kWildMalbeastCount] = {
    "glitchhog",   "segfault_pup",     "packet_wraith", "cache_ghoul",
    "buffer_wyrm", "kernel_leviathan", "bloatfish",     "trialobite",
    "hoaxolotl",   "fuzzard",          "garbagoyle",    "gatorway",
    "black_window", "terminite",       "anonymouse",    "vulnture",
};

namespace {
// The row a roster id names, or -1 for null and for anything not on the roster.
int rowOfId(const char* id) {
    if (!id) return -1;
    for (int i = 0; i < kWildMalbeastCount; ++i)
        if (std::strcmp(kWildMalbeastIds[i], id) == 0) return i;
    return -1;
}
}  // namespace

CombatEnemy wildMalbeastAt(int rosterIdx) {
    return kWildRoster[std::clamp(rosterIdx, 0, kWildMalbeastCount - 1)];
}

CombatEnemy wildMalbeast(int sectorTier, uint32_t variantRoll) {
    // A tier's pair is two adjacent rows of the roster: tier 1 at 0-1, tier 2 at 2-3,
    // tier 3 (and anything deeper) at 4-5.
    const uint32_t firstOfPair =
        static_cast<uint32_t>(std::clamp(sectorTier, 1, kWildTopTier) - 1) * kWildMalbeastVariants;
    return kWildRoster[firstOfPair + variantRoll % kWildMalbeastVariants];
}

// An area's `wilds` holds roster ids, and a pair is exactly kWildMalbeastVariants of them.
static_assert(sizeof(AreaDef::wilds) / sizeof(AreaDef::wilds[0]) == kWildMalbeastVariants,
              "AreaDef::wilds must hold one id per wild variant");

CombatEnemy wildMalbeastIn(int areaIdx, uint32_t variantRoll) {
    areaIdx = clampArea(areaIdx);
    const int row = rowOfId(area(areaIdx).wilds[variantRoll % kWildMalbeastVariants]);
    if (row >= 0) return kWildRoster[row];
    // No pair named (or an id the roster does not have, which the area-pair gate in
    // test_combat.cpp catches): the tier's pair.
    return wildMalbeast(areaTier(areaIdx), variantRoll);
}

namespace {
// Lowercase + non-alnum -> '_', one-for-one (no collapsing): matching how
// kWildMalbeastIds above was derived from each CombatEnemy::name.
void slugify(const char* s, char* out, size_t outSize) {
    size_t i = 0;
    for (const char* p = s; *p && i + 1 < outSize; ++p) {
        char c = *p;
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) c = '_';
        out[i++] = c;
    }
    out[i] = '\0';
}
}  // namespace

int wildMalbeastIndex(const char* enemyName) {
    if (!enemyName) return -1;
    char slug[32];
    slugify(enemyName, slug, sizeof(slug));
    return rowOfId(slug);
}

namespace {
// "Socket Drifter", kept for the life of the program because CombatEnemy::name is a pointer.
// Bounded by the zones' tables: one string for each word and noun that have met.
const char* namelessName(const char* word, const char* noun) {
    static std::set<std::string> names;
    return names.insert(std::string(word) + " " + noun).first->c_str();
}
}  // namespace

CombatEnemy endlessNameless(const EndlessZoneDef& z, int body, int word, int stray) {
    const EndlessBody& b = z.bodies[body];
    CombatEnemy e = wildMalbeast(kWildTopTier);   // the tier's pips and baseline kit
    e.name = namelessName(z.nameWords[word], b.noun);
    e.spriteName = b.sprite;
    e.maxHealth = b.maxHealth;
    e.speed = b.speed;
    e.powerMultPct = b.powerPct;
    e.defense = b.defense;
    e.signatureMoveId = z.strayIds[stray];
    return e;
}

int endlessWildsAt(const EndlessZoneDef& z, int depth) {
    int n = 0;
    while (n < z.bodyCount && z.bodies[n].fromDepth <= depth) ++n;
    return z.wildCount + n;
}

CombatEnemy endlessWild(const EndlessZoneDef& z, int depth, uint32_t roll) {
    // One roll read as three digits (which body, which word, which move), so a zone's
    // tables can grow without the walk's random sequence moving.
    auto digit = [&roll](int count) {
        const uint32_t n = static_cast<uint32_t>(count);
        const int d = static_cast<int>(roll % n);
        roll /= n;
        return d;
    };
    const int pick = digit(endlessWildsAt(z, depth));
    if (pick < z.wildCount) return wildMalbeastAt(rowOfId(z.wildIds[pick]));
    const int word = digit(z.nameWordCount);
    return endlessNameless(z, pick - z.wildCount, word, digit(z.strayCount));
}

} // namespace mal
