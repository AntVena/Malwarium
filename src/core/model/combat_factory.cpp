#include "core/model/combat.h"

#include <cstring>
#include <utility>

#include "tunables.h"
#include "core/content/areas/area_defs.h"
#include "core/content/areas/darkweb_crawl/area.h"
#include "core/content/areas/deepweb_dive/area.h"
#include "core/content/registry.h"
#include "core/model/loadout.h"
#include "core/model/move_loadout.h"
#include "core/model/lcg.h"

namespace mal {

void Combatant::setLine(const ContentRegistry& reg, const char* lineId) {
    line = lineId;
    const CreatureLine* cl = reg.creatureLine(lineId);
    linePassives = cl ? cl->passives : 0;
}

// The wildcard pools (MoveDef::drawLineA/B), built alongside the chain steps and for the
// same reason: the registry is read HERE so the turn engine never has to.
//
// One pool per slot, banded generic-then-A-then-B in a single vector (WildPool). A row is
// eligible when it matches the wildcard's own KIND (an Attack wildcard rolls attacks, so
// the slot typing an operator equipped into still means what it says), and when the pet's
// stage has unlocked it, which is what keeps a Boot pet off the Daemon roster without a
// per-stage table anywhere.
//
// The metamorphic track excludes itself for free: a pool is the generic roster plus two of
// the OTHER lines, and a line's own rows are gated to its line, so nothing here has to
// filter them and no roll can nest.
void buildWildPools(const ContentRegistry& reg, Combatant& c, Stage stage) {
    // Nothing is allocated for a kit holding no wildcard row, which is every fight the
    // metamorphic track is not in. The pools are the only per-fight heap this file would
    // add, and a build that pays for them regardless would charge every pet on the roster
    // for a line it is not on: on a board where an allocation that fails takes the whole
    // device down with it (no exceptions).
    bool any = false;
    for (const MoveDef* m : c.moves)
        if (m && moveIsWildcard(*m)) { any = true; break; }
    if (!any) return;
    c.wildPools.assign(c.moves.size(), WildPool{});
    for (size_t i = 0; i < c.moves.size(); ++i) {
        const MoveDef* w = c.moves[i];
        if (!w || !moveIsWildcard(*w)) continue;
        c.polymorphic = true;
        WildPool& p = c.wildPools[i];
        auto take = [&](const char* line) {
            for (const MoveDef* m : reg.allMoves()) {
                if (m->kind != w->kind || !moveUnlockedAtStage(*m, stage)) continue;
                const bool generic = m->line == nullptr;
                if (line ? (generic || std::strcmp(m->line, line) != 0) : !generic) continue;
                p.rows.push_back(m);
            }
        };
        take(nullptr);                                  // the shared roster
        p.genericEnd = static_cast<int>(p.rows.size());
        if (w->drawLineA) take(w->drawLineA);
        p.lineAEnd = static_cast<int>(p.rows.size());
        if (w->drawLineB) take(w->drawLineB);
        // A borrowed row arrives carrying its line's passive, so the flags are resolved
        // from the same read that found the rows (Combatant::setLine makes this lookup too).
        if (const CreatureLine* la = w->drawLineA ? reg.creatureLine(w->drawLineA) : nullptr)
            p.passivesA = la->passives;
        if (const CreatureLine* lb = w->drawLineB ? reg.creatureLine(w->drawLineB) : nullptr)
            p.passivesB = lb->passives;
    }
}

void resolveChains(const ContentRegistry& reg, Combatant& c) {
    c.chainFollow.assign(c.moves.size(), nullptr);
    for (size_t i = 0; i < c.moves.size(); ++i)
        if (c.moves[i] && c.moves[i]->chainNextId)
            c.chainFollow[i] = reg.chainStep(c.moves[i]->chainNextId);
}

Combatant makePlayerCombatant(const ContentRegistry& reg, const CreatureDef& pet,
                              const MoveLoadout& moves, const ModSlots& mods) {
    Combatant c;
    c.name = pet.displayName;
    c.spriteName = pet.spriteName;
    c.creature = &pet;                              // authored clips, for the fight's poses
    c.stage = pet.stage;                            // drives the per-line passive
    c.setLine(reg, pet.line);                       // line identity + its passives, read once
    // The stage body, leaned by the care branch (creatureHealthMultPct: neutral 100 for
    // everything that does not branch). This is the Good branch's half of the trade the
    // power lean below is the Bad branch's: priced so the two take the same number of
    // turns to put each other down, in opposite currencies.
    c.maxHealth = kMaxHealthByStage[stageIndex(pet.stage)] * creatureHealthMultPct(pet) / 100;
    c.health = c.maxHealth;
    c.bodyHealth = c.maxHealth;                     // the pet's own base, before any mod
    c.defense += creatureBranchDefense(pet);        // the Good branch's armour half
    c.speed = kCombatBaseSpeed;
    // branch lean, scaled by the per-stage offensive multiplier so an
    // evolved pet's output keeps pace with tier-scaled enemy Health (4–8-exchange
    // target). The two compose: branch% × stage% / 100.
    c.powerMultPct = pet.powerMultPct * kStagePowerScalePct[stageIndex(pet.stage)] / 100;
    c.fragMultPct = pet.fragMultPct;                // branch loss-Frag multiplier
    // The default (Quick Jab) is a PER-SLOT fallback, not
    // an always-additive extra. One pool entry per UNLOCKED slot. That slot's
    // equipped move if it's present and unlocked at this stage, else the default
    // filling the gap ('s evolution gate reuses this same fallback: an
    // equipped-but-not-yet-unlocked move is inert, exactly as before, it just now
    // yields the default for that slot instead of nothing). A fully-kitted pet
    // therefore never rolls Quick Jab; an unequipped pet rolls nothing else.
    const int slots = MoveLoadout::slotsForStage(pet.stage);
    for (int i = 0; i < slots; ++i) {
        const char* id = moves.equipped(i);
        const MoveDef* m = id ? reg.move(id) : nullptr;
        if (m && moveUnlockedAtStage(*m, pet.stage)) {
            c.moves.push_back(m);
        } else if (const MoveDef* d = reg.move(moves.defaultMove())) {
            c.moves.push_back(d);
        }
    }
    // Mod passives read at fight start, driven by ModDef data: one loop over the
    // equipped slots. A `line` affinity ADDS its bonus when the pet's line matches
    // (never locks). Fight- start effects land on the base stats here; ones that stay
    // live for the fight go into c.mods for applyEffect/resolveTurn to read;
    // post-battle ones (Bits/Frag) are read by the Game (game_combat) off the same
    // ModDef.
    for (int i = 0; i < kModSlots; ++i) {
        const char* id = mods.equipped(i);
        if (!id) continue;
        const ModDef* m = reg.mod(id);
        if (!m) continue;
        int mag = m->magnitude;
        if (m->line && c.line && std::strcmp(m->line, c.line) == 0) mag += m->affinityBonus;
        switch (m->effectKind) {
            // MULTIPLICATIVE, for the reason applyLevelStatPoints (below) spells out at
            // length about the level bonus: a flat add lands on a base kStagePowerScalePct
            // has already inflated 100 -> 230, so the same row was worth 18% of output on a
            // Process pet and 7.8% on a Daemon. It decayed across exactly the stretch a
            // player spends earning the mod. The prose says "raises attack power by {mag}%"
            // and this is what makes that true at every stage. Identical arithmetic at
            // scale 100, so nothing early moves; only the late decay goes away.
            //
            // The CONDITIONAL power rows (Meltdown Core, Race Condition, the Ledger's owed half)
            // still add into `mult` at the damage calc and are left that way on purpose: they
            // measure healthy, their magnitudes were picked against that base, and they are read
            // at a different point in the pipeline. Change them only with a balance sweep,
            // because the units differ.
            case ModEffect::PowerPct:
                c.powerMultPct = c.powerMultPct * (100 + mag) / 100;
                break;
            case ModEffect::Defense: c.defense += mag; break;
            case ModEffect::MaxHealth:
                c.maxHealth += mag; c.health += mag;
                // Cold Storage: a bulk buffer costs a little boot speed. Safe to fold
                // into the shared MaxHealth case (unlike Thorns/ConditionalThorns) since
                // both effects are pure linear accumulation: no combine ambiguity if a
                // second MaxHealth mod (magnitude2 == 0) rides alongside it.
                if (m->magnitude2 > 0) c.speed -= m->magnitude2;
                break;
            case ModEffect::Speed:
                c.speed += mag;
                if (m->magnitude2 > 0)    // small attack-power COST (Overclock tradeoff)
                    c.powerMultPct = c.powerMultPct * (100 - m->magnitude2) / 100;
                break;
            // Passives that stay live for the fight: folded into c.mods by their own
            // ModRule (mod_state.cpp), which is where a second copy of the same kind is
            // reconciled. The hooks that read them are in applyEffect/resolveTurn.
            case ModEffect::RaidMirror:
            case ModEffect::Thorns:
            case ModEffect::DeathBlast:
            case ModEffect::MaxHitCapPct:
            case ModEffect::LoadBalance:
            case ModEffect::WatchdogClamp:
            case ModEffect::FaradayCut:
            case ModEffect::ArmorPiercePct:    // DRM Stripper: read at applyEffect
            case ModEffect::RegenPerTurn:      // Trickle Charger: read at resolveTurn
            case ModEffect::FirstStrikeRankMult:
            case ModEffect::FirstHitCutPct:
            case ModEffect::LowHealthPowerPct:
            case ModEffect::GambleBattlePowerPct:
            case ModEffect::ConditionalThorns:
            case ModEffect::StealAmplifyPct:
            case ModEffect::ExecOverridePct:   // Ring-0 Shim: read at execOverrideChance
            case ModEffect::ReplicaSpawnPct:   // Replication Bus: read at rollWormSpawn
            case ModEffect::ExtortionLedger:
                // The STANDING half is DEF rating and lands on the base like any other.
                // Only the seizure WINDOW stays live, since it opens and closes mid-fight.
                c.defense += mag;
                c.mods.apply(m->effectKind, mag, m->magnitude2);
                break;
            case ModEffect::ReplicaWorthPct:     // Replication Bus: read at a copy's spawn
            case ModEffect::PolymorphEffectPct:  // Mutation Engine: read at the turn engine
            case ModEffect::ScrambleWard:        // Crib Sheet: read when the picker opens
                c.mods.apply(m->effectKind, mag, m->magnitude2);
                break;
            case ModEffect::AttackCountPowerPct: {  // Botnet Swarm: +mag% power PER Attack move
                int atk = 0;
                for (const MoveDef* cm : c.moves)
                    if (cm->kind == MoveDef::Kind::Attack) ++atk;
                c.powerMultPct = c.powerMultPct * (100 + mag * atk) / 100;  // as PowerPct
                break;
            }
            case ModEffect::DefendCountDefense: {  // Air-Gap Ward: +mag DEF PER Defend move
                int def = 0;
                for (const MoveDef* cm : c.moves)
                    if (cm->kind == MoveDef::Kind::Defend) ++def;
                c.defense += mag * def;
                break;
            }
            case ModEffect::PostBattleBits:  // read post-battle by the Game (Packet Sniffer)
            case ModEffect::FatigueFragCut:  // read at the frag tax (Heat Sink)
            case ModEffect::None:
                break;
        }
    }
    // ECC Memory and Load Balancer both declare their magnitude as a % of max Health;
    // resolve each to the flat number the damage pipeline compares a hit against. Runs
    // after the equip loop so a MaxHealth mod in another slot is already folded in.
    if (ModState* ecc = c.mods.find(ModEffect::MaxHitCapPct); ecc && ecc->mag > 0) {
        ecc->mag = c.maxHealth * ecc->mag / 100;
        if (ecc->mag < 1) ecc->mag = 1;   // always a real cap, never a 0 that reads as uncapped
    }
    if (ModState* lb = c.mods.find(ModEffect::LoadBalance); lb && lb->mag > 0) {
        if (lb->mag2 > 0) {
            lb->mag = c.maxHealth * lb->mag / 100;
            if (lb->mag < 1) lb->mag = 1;
        } else {
            lb->mag = 0;                  // no deferred share declared → nothing to split
        }
    }
    resolveChains(reg, c);
    buildWildPools(reg, c, c.stage);
    return c;
}

const char* simDummyName(int tier) {
    return tier <= 0 ? "Basic Dummy" : "Hardened Dummy";
}

CombatEnemy simDummy(int tier) {
    // Safe practice targets. Both tiers share one dummy sprite; the tier shows in the
    // level and stats rows. Stats/tiers are balance.
    if (tier <= 0)
        return {"Basic Dummy", "SPR_DUMMY", 1, 30, 8, {"quick_jab"}};
    return {"Hardened Dummy", "SPR_DUMMY", 2, 55, 11,
            {"quick_jab", "packet_storm"}};
}

// The whole wild-malbeast roster, in BIT order: row i is bit i of Game's malbeastSeen /
// malbeastDefeated masks, so rows are only appended. Inserting one would hand a save's
// bits to the wrong creatures. Each wild carries its OWN SPR_MALBEAST_* sheet
// (tools/gen_malbeast_art.py), so a player can tell one encounter from another at a
// glance rather than meeting recolours of the same dog. The names here are the source of
// truth for kWildMalbeastIds below and for the 'Pedia (tools/gen_pedia_data.py reads this
// table). Base stats are the design values; the wild challenge buff (kWildEnemy*Pct) is
// applied uniformly in makeEnemyCombatant off the isWild flag, so the rows stay readable
// and bosses/Sim (which reuse the shape) are unaffected.
//
// The last field is the creature's own SIGNATURE (CombatEnemy::signatureMoveId): the one
// move that is ITS, carried past the depth ladder that overwrites everything else in the
// row. The moveIds beside it are the baseline and survive only at the shallowest sub-area;
// the signature is what a body says about itself at every depth, and what makes beating
// this one worth more than beating the other one at the same rung. The rows are in
// content_moves.cpp under "Wild SIGNATURES".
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
    // Tier 3: the Deepweb Dive, and any area past the Bayou that names no pair of its own.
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
    // The Darkweb Crawl's own pair (kDarkWebWilds), scaled to the pet like the Dive's. An
    // untraceable thing is gone before it is hit; a weaponized vuln is all payload.
    {"Anonymouse", "SPR_MALBEAST_ANONYMOUSE", 3, 70, 15, {"packet_storm", "fork_bomb"}, true,
     "untraceable"},
    {"Vulnture", "SPR_MALBEAST_VULNTURE", 3, 70, 13, {"packet_storm", "fork_bomb"}, true,
     "weaponized", 108, 0},
};

CombatEnemy wildMalbeastAt(int rosterIdx) {
    if (rosterIdx < 0) rosterIdx = 0;
    if (rosterIdx >= kWildMalbeastCount) rosterIdx = kWildMalbeastCount - 1;
    return kWildRoster[rosterIdx];
}

CombatEnemy wildMalbeast(int sectorTier, uint32_t variantRoll) {
    // A tier's pair is two adjacent rows of the roster: tier 1 at 0-1, tier 2 at 2-3,
    // tier 3 (and anything deeper. The clamp) at 4-5.
    if (sectorTier < 1) sectorTier = 1;
    if (sectorTier > kWildTopTier) sectorTier = kWildTopTier;
    const int base = (sectorTier - 1) * static_cast<int>(kWildMalbeastVariants);
    return kWildRoster[base + static_cast<int>(variantRoll % kWildMalbeastVariants)];
}

// An area's `wilds` holds roster ids, and a pair is exactly kWildMalbeastVariants of them.
static_assert(sizeof(AreaDef::wilds) / sizeof(AreaDef::wilds[0]) == kWildMalbeastVariants,
              "AreaDef::wilds must hold one id per wild variant");

CombatEnemy wildMalbeastOf(const char* const (&pair)[kWildMalbeastVariants], int fallbackTier,
                          uint32_t variantRoll) {
    if (const char* id = pair[variantRoll % kWildMalbeastVariants])
        for (int i = 0; i < kWildMalbeastCount; ++i)
            if (std::strcmp(kWildMalbeastIds[i], id) == 0) return kWildRoster[i];
    // No pair named (or an id the roster does not have, which the area-pair gate in
    // test_combat.cpp catches): the tier's pair.
    return wildMalbeast(fallbackTier, variantRoll);
}

CombatEnemy wildMalbeastIn(int areaIdx, uint32_t variantRoll) {
    if (areaIdx < 0) areaIdx = 0;
    if (areaIdx >= kAreaCount) areaIdx = kAreaCount - 1;
    return wildMalbeastOf(area(areaIdx).wilds, areaTier(areaIdx), variantRoll);
}

// The fixed wild-malbeast roster (combat.h): slugged ids matching kWildRoster's display
// names above, in bit-position order for Game's seen/defeated masks.
const char* const kWildMalbeastIds[kWildMalbeastCount] = {
    "glitchhog",   "segfault_pup",     "packet_wraith", "cache_ghoul",
    "buffer_wyrm", "kernel_leviathan", "bloatfish",     "trialobite",
    "hoaxolotl",   "fuzzard",          "garbagoyle",    "gatorway",
    "black_window", "terminite",       "anonymouse",    "vulnture",
};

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
    for (int i = 0; i < kWildMalbeastCount; ++i)
        if (std::strcmp(slug, kWildMalbeastIds[i]) == 0) return i;
    return -1;
}

// Spend a budget of stat points across the same four stats a pet levels, in the same
// order and at the same per-point rates. Shared by both endless zones: they differ in how
// big the budget is and in nothing else, and two copies of this arithmetic would be two
// places for an enemy to stop answering to the player's own curves.
//
// A negative count takes points away (a band below its centre), never past the floor a
// stat needs to still be the same kind of fighter.
static void spendStatBudget(CombatEnemy& e, const int (&points)[kLevelStatCount]) {
    e.powerMultPct += points[0] * kLevelPowerPctPerPoint;
    // Same rating per point as the pet's Defence, so an enemy never gets a wall the
    // player could not build.
    e.defense += points[1] >= 0 ? levelDefenseRating(points[1])
                                : -levelDefenseRating(-points[1]);
    e.speed += points[2] * kLevelSpeedPerPoint;
    e.maxHealth += points[3] * kDeepWebHealthPerLevel;
    if (e.powerMultPct < 1) e.powerMultPct = 1;
    if (e.defense < 0) e.defense = 0;
    if (e.speed < 1) e.speed = 1;
    if (e.maxHealth < 1) e.maxHealth = 1;
}

int ladderBandCentre(int areaIdx, int rung) {
    const int c = areaIdx * kBandLevelsPerArea + rung * kBandLevelsPerArea / kSubAreasPerArea;
    return c > 0 ? c : 0;
}

int bandedLevel(int centre, int petLevel) {
    int shift = (petLevel - centre) * kBandTrackPct / 100;
    if (shift > kBandHalfWidth) shift = kBandHalfWidth;
    if (shift < -kBandHalfWidth) shift = -kBandHalfWidth;
    const int level = centre + shift;
    return level > 0 ? level : 0;
}

void applyLevelBand(CombatEnemy& e, int petLevel, const uint32_t* roll) {
    const int level = bandedLevel(e.level, petLevel);
    const int delta = level - e.level;
    e.level = level;
    e.hasLevel = true;
    const int sign = delta < 0 ? -1 : 1;
    const int n = delta * sign;
    int points[kLevelStatCount] = {0, 0, 0, 0};
    uint32_t r = roll ? *roll : 0;
    for (int i = 0; i < n; ++i) {
        int stat = i % kLevelStatCount;
        if (roll) {
            lcgAdvance(r);
            stat = static_cast<int>((r >> 16) % kLevelStatCount);
        }
        points[stat] += sign;
    }
    spendStatBudget(e, points);
}

void wildBodyPoints(const CombatEnemy& e, int (&out)[kLevelStatCount]) {
    out[statIndex(LevelStat::Power)] = (e.powerMultPct - 100) / kLevelPowerPctPerPoint;
    out[statIndex(LevelStat::Defense)] = e.defense / kLevelDefensePerPoint;
    out[statIndex(LevelStat::Speed)] = (e.speed - kWildBodyFrameSpeed) / kLevelSpeedPerPoint;
    out[statIndex(LevelStat::Health)] =
        (e.maxHealth - kWildBodyFrameHealth) / kWildBodyHealthPerPoint;
}

int wildBodySpreadPct(int sub) {
    if (sub < 0) sub = 0;
    if (sub >= kSubAreasPerArea) sub = kSubAreasPerArea - 1;
    return kWildSpreadFirstPct - sub * kWildSpreadStepPct;
}

int wildBodyClimbPct(int sub) {
    if (sub < 0) sub = 0;
    if (sub >= kSubAreasPerArea) sub = kSubAreasPerArea - 1;
    return kWildClimbLastPct * sub / (kSubAreasPerArea - 1);
}

namespace {
// The four stats a body is distributed across, in spendStatBudget's order. Each is a
// pointer into the enemy so one loop scales them all.
struct BodyStats {
    int* stat[kLevelStatCount];
    explicit BodyStats(CombatEnemy& e)
        : stat{&e.powerMultPct, &e.defense, &e.speed, &e.maxHealth} {}
};

// Never below 1: a stat the roll shrinks to nothing would turn a body into a different
// kind of fighter (no turns, no Health) rather than a different build of the same one.
int scaledStat(int base, int64_t num, int64_t den) {
    const int v = static_cast<int>((base * num + den / 2) / den);
    return v > 1 ? v : 1;
}
}  // namespace

void rollWildBody(CombatEnemy& e, int sub, uint32_t roll) {
    const int spread = wildBodySpreadPct(sub);
    BodyStats body(e);
    // Each stat's weight is rolled within the spread around 100, then the weights are
    // scaled back to an average of 100, so the roll changes how the body is distributed
    // and never how much of it there is. A stat at 0 (no authored DEF) has no share to
    // move and sits out, so the others average among themselves.
    int64_t weight[kLevelStatCount] = {};
    int64_t total = 0;
    int shares = 0;
    for (int i = 0; i < kLevelStatCount; ++i) {
        if (*body.stat[i] <= 0) continue;
        lcgAdvance(roll);
        weight[i] = 100 - spread +
                    static_cast<int64_t>((roll >> 16) % static_cast<uint32_t>(2 * spread + 1));
        total += weight[i];
        ++shares;
    }
    if (total == 0) return;
    for (int i = 0; i < kLevelStatCount; ++i)
        if (weight[i] > 0) *body.stat[i] = scaledStat(*body.stat[i], weight[i] * shares, total);
}

void applyWildSubAreaRamp(CombatEnemy& e, int areaIdx, int sub) {
    if (areaIdx < 0) areaIdx = 0;
    if (sub < 0) sub = 0;
    if (sub >= kSubAreasPerArea) sub = kSubAreasPerArea - 1;

    // the LEVEL + its stat half. Level is the rung's band centre (ladderBandCentre),
    // which applyLevelBand later moves toward the pet's. The STAT half: between areas it
    // rides the roster (tier-2 wilds carry far more Health); within one, every stat the
    // body has grows by wildBodyClimbPct, so the body keeps its shape and gets bigger.
    e.level = ladderBandCentre(areaIdx, sub);
    e.hasLevel = true;
    BodyStats body(e);
    const int climb = 100 + wildBodyClimbPct(sub);
    for (int* stat : body.stat)
        if (*stat > 0) *stat = scaledStat(*stat, climb, 100);

    // The moveset ladder: the first (moves-only) lever of the ramp, keyed by the
    // SUB-AREA index (the within-sector climb). The BETWEEN-sector step is already
    // carried by the tier roster in wildMalbeast() (tier-2 wilds have far more Health
    // + speed, so they soak longer and swing more often), so moves only need to make
    // each sub-area meaner than the last. Rungs are ordered by EFFECTIVE per-turn
    // damage, since the enemy rotates its kit and gets only a few turns before it
    // dies: so the average swing matters more than the strongest move. That last point
    // matters: fork_bomb's 26 is spread over a 2-turn windup (~13 eff/turn), so adding
    // it to a set of single-turn hitters LOWERS the average and makes the fight
    // EASIER. So the apex is the two hardest single-turn hitters (buffer_overflow 20 +
    // rootkit_strike 24); fork_bomb stays a boss/late-tier flavor move, not the wild
    // ceiling. quick_jab(6) < packet_storm(12) < buffer_overflow(20) < rootkit_strike
    // (24). Sub 0 keeps the roster baseline; each rung raises the average from there.
    static const std::vector<const char*> kLadder[kSubAreasPerArea] = {
        {},                                                          // sub 0: baseline
        {"quick_jab", "packet_storm"},                              // sub 1  avg  9
        {"quick_jab", "packet_storm", "buffer_overflow"},           // sub 2  avg 13
        {"packet_storm", "buffer_overflow"},                        // sub 3  avg 16
        {"buffer_overflow", "rootkit_strike"},                      // sub 4  avg 22 (apex)
    };
    if (sub > 0) e.moveIds = kLadder[sub];             // sub 0: keep the roster baseline

    // ...and this AREA's own pair, on top of whatever rung the ladder just set. The two
    // levers answer different questions and so compose rather than replace: the ladder is
    // HOW HARD this rung swings, the pair is WHERE the player is. Without it a wild has
    // only its tier's three moves, so a fight in the Bayou looks the same as one in the
    // Moors.
    //
    // Depth picks how much of the pair rides. The Attack comes from the first rung, so a
    // zone announces itself immediately; the Defend joins deeper, because a braced wild
    // makes a longer fight without making it harder, and the rung that has already
    // earned more Health and speed is the one that can afford to spend a turn holding.
    // One brace, never two: chooseMove is uniform, and the same reason kMaxBossTeaches
    // caps a boss at one applies to anything that takes turns.
    const AreaDef& a = area(areaIdx);
    if (a.wildAttackMoveId) e.moveIds.push_back(a.wildAttackMoveId);
    if (a.wildDefendMoveId && sub >= kWildAreaDefendSub)
        e.moveIds.push_back(a.wildDefendMoveId);

    // ...and the CREATURE's own, the third lever, riding every rung at every depth. The
    // ladder says how hard this rung swings and the area pair says where the player is;
    // without this the body itself says nothing, and two malbeasts sharing a tier are one
    // fight wearing two sprites. Appended for the same reason the pair is: it composes
    // with the rung rather than replacing it, so the depth ramp the ladder builds is
    // still there underneath.
    //
    // Signatures are authored small (content_moves.cpp) so adding one cannot reorder the
    // rungs: the ladder is sorted by EFFECTIVE per-turn damage, and a constant appended
    // to every rung alike moves them all the same way.
    if (e.signatureMoveId) e.moveIds.push_back(e.signatureMoveId);
}

std::vector<const char*> deepWebMoveIds(int depth, uint32_t roll) {
    if (depth < 0) depth = 0;
    // Past the gate the deep pool replaces the rung, so deep fights reliably field
    // boss moves.
    const bool deep = depth >= kDeepWebBossMoveDepth;
    int rung = 0;                                // the deepest rung this depth has opened
    while (rung + 1 < kDeepWebMoveRungTotal && depth >= kDeepWebMoveRungDepths[rung + 1])
        ++rung;
    const char* const* pool = deep ? kDeepWebMovesBoss : kDeepWebMoveRungs[rung];
    const int poolN = deep ? kDeepWebMovesBossCount : kDeepWebMoveRungCounts[rung];
    // Two distinct picks: enough that a dive enemy is not one move on repeat, few enough
    // that Combat::chooseMove's uniform pick still lets each one read. Drawn without
    // replacement so a "pair" is never the same move twice wearing two hats.
    std::vector<const char*> out;
    for (int i = 0; i < 2 && static_cast<int>(out.size()) < poolN; ++i) {
        for (int tries = 0; tries < poolN; ++tries) {
            lcgAdvance(roll);
            const char* pick = pool[(roll >> 16) % static_cast<uint32_t>(poolN)];
            bool dup = false;
            for (const char* got : out)
                if (std::strcmp(got, pick) == 0) { dup = true; break; }
            if (!dup) { out.push_back(pick); break; }
        }
    }
    return out;
}

namespace {
// The dive's FOOTHOLD: the first kDeepWebRampFreeDepth wins do not push the enemy up at
// all, so a dive opens as a flat parity fight and stays one long enough to be worth arming.
// Subtracted from depth before the curve, so past the foothold the curve starts at its
// beginning.
int deepWebRampDepth(int depth) {
    return depth > kDeepWebRampFreeDepth ? depth - kDeepWebRampFreeDepth : 0;
}
}  // namespace

int deepWebEnemyLevel(int petLevel, int depth) {
    return petLevel + kDeepWebEnemyLevelOffset +
           kDeepWebDepthLevelPerLog2 * floorLog2(deepWebRampDepth(depth) + 1);
}

int darkWebEnemyLevel(int petLevel, int depth) {
    // No foothold term: the pet that gets here cleared the whole ladder, and a flat stretch
    // to stand on is what a farm gives you.
    return petLevel + kDarkWebEnemyLevelOffset +
           kDarkWebDepthLevelPerLog2 * floorLog2((depth > 0 ? depth : 0) + 1);
}

void applyDarkWebScale(CombatEnemy& e, int petLevel, int depth, uint32_t roll) {
    if (petLevel < 0) petLevel = 0;
    if (depth < 0) depth = 0;
    // Same shape as the dive's below, on the crawl's own constants.
    e.level = darkWebEnemyLevel(petLevel, depth);
    e.hasLevel = true;
    const int effLevel = e.level - kDarkWebEnemyLevelOffset;
    const int surplus = effLevel > kEndlessParLevel ? effLevel - kEndlessParLevel : 0;
    const int budget = surplus * kDarkWebBudgetPct / 100 + depth / kDarkWebDepthPointsPerN;
    int points[kLevelStatCount] = {0, 0, 0, 0};
    for (int i = 0; i < budget; ++i) {
        lcgAdvance(roll);
        ++points[(roll >> 16) % kLevelStatCount];
    }
    spendStatBudget(e, points);
    // Kit: the dive's deep pool at its deepest rung (no depth ladder here), the dive's
    // own wild pair, and the creature's signature. The move a win against it can teach,
    // which no other kit in the crawl carries.
    e.moveIds = deepWebMoveIds(kDeepWebBossMoveDepth, roll);
    e.moveIds.push_back(kDeepWebWildAttackMoveId);
    e.moveIds.push_back(kDeepWebWildDefendMoveId);
    if (e.signatureMoveId) e.moveIds.push_back(e.signatureMoveId);
}

void applyDeepWebScale(CombatEnemy& e, int petLevel, int depth, uint32_t roll) {
    if (petLevel < 0) petLevel = 0;
    if (depth < 0) depth = 0;
    // depth (the dive's current win-streak) folds in as a logarithmic bonus "effective
    // level" on top of the pet's own, so a fresh dive is still today's parity fight,
    // but pushing deeper gradually punches the pet up (wildWinXp's diff bonus, since
    // enemyLevel now exceeds petLevel) and thickens Health/speed to match, without an
    // endless zone runaway-scaling (floorLog2 flattens the curve at deep streaks).
    // The isWild challenge buff still applies in makeEnemyCombatant. The Bits payout is
    // keyed on diffPips and ignores this scale; see deepWebDepthBitsPct.
    e.level = deepWebEnemyLevel(petLevel, depth);
    e.hasLevel = true;
    const int rampDepth = deepWebRampDepth(depth);
    const int effLevel = e.level - kDeepWebEnemyLevelOffset;

    // A budget of points, spent at random: the same shape a pet's own growth takes (one
    // point per level into one of four stats, game_combat.cpp's addCombatXp), so a dive
    // enemy is built the way the player was, instead of a second curve to reason about.
    // Rolled per point, so a shallow dive throws real variety (a glass cannon, a wall,
    // a blur), and a deep one evens out as the count grows.
    //
    // The LEVEL half answers only the pet's surplus over the level the zone is framed at.
    // Spending against the whole level made the arriving pet fight an endgame body with a
    // full level of points on top of it AND left the maxed pet fighting that same body
    // with a budget its own stage growth had long outrun: one number producing both
    // failures at opposite ends. A peer is whatever the pet has that the frame does not.
    const int surplus = effLevel > kEndlessParLevel ? effLevel - kEndlessParLevel : 0;
    // The DEPTH half is what makes the zone endless in the honest sense: effLevel's own
    // depth term is logarithmic and flattens into a fair fight a good build wins forever,
    // and this one does not. It uses rampDepth so the foothold covers the whole ramp,
    // where a dive is the same fight at every depth.
    const int budget = surplus * kDeepWebBudgetPct / 100 +
                       rampDepth / kDeepWebDepthPointsPerN;
    int points[kLevelStatCount] = {0, 0, 0, 0};
    for (int i = 0; i < budget; ++i) {
        lcgAdvance(roll);
        ++points[(roll >> 16) % kLevelStatCount];
    }
    // ...and what it fights WITH, drawn from the rung this depth has reached. Done here
    // rather than at the call site so "a dive enemy" is one statement: the roster picked
    // the body, the depth picked everything else about it.
    e.moveIds = deepWebMoveIds(depth, roll);
    // ...plus the dive's OWN pair, weighted by depth exactly as an area weights its own
    // (deepweb_dive/area.h): the Attack from the first dive, the Defend once the zone has
    // had a rung's worth of depth to establish itself. Appended rather than folded into
    // the rungs so the dive's two moves survive kDeepWebBossMoveDepth, past which the boss
    // pool replaces the rung and would otherwise take them with it.
    e.moveIds.push_back(kDeepWebWildAttackMoveId);
    if (depth >= kDeepWebWildDefendDepth) e.moveIds.push_back(kDeepWebWildDefendMoveId);
    // ...and the creature's signature, as on the ladder (applyWildSubAreaRamp): a wild met
    // only down here is the only enemy that carries it, so without it the move could
    // never be taught.
    if (e.signatureMoveId) e.moveIds.push_back(e.signatureMoveId);

    spendStatBudget(e, points);
}

// Both endless zones mirror their depth ramp onto Bits with the same curve and differ
// only in the per-rung rate and the ceiling, so the arithmetic is written once: a second
// copy is a second place for one zone's ramp to quietly stop being the other's shape.
// Which constants go in is still each zone's own statement, below.
static int endlessDepthBitsPct(int depth, int pctPerLog2, int maxPct) {
    if (depth < 0) depth = 0;
    const int pct = 100 + floorLog2(depth + 1) * pctPerLog2;
    return pct > maxPct ? maxPct : pct;
}

int deepWebDepthBitsPct(int depth) {
    return endlessDepthBitsPct(depth, kDeepWebDepthBitsPctPerLog2, kDeepWebDepthBitsMaxPct);
}

int darkWebDepthBitsPct(int depth) {
    return endlessDepthBitsPct(depth, kDarkWebDepthBitsPctPerLog2, kDarkWebDepthBitsMaxPct);
}

void applySimDummyLevelScale(CombatEnemy& e, int petLevel) {
    if (petLevel < 0) petLevel = 0;
    e.level = petLevel;
    e.hasLevel = true;
    e.maxHealth += petLevel * kSimDummyHealthPerLevel;
    if (kSimDummySpeedPerNLevels > 0) e.speed += petLevel / kSimDummySpeedPerNLevels;
}

namespace {
// One boss malbeast at a given DEPTH. Health climbs with the area's ladder depth
// (areaTier) + the sub index, so sub 1 opens easy and the signature sub 5 is the wall;
// moves thicken as the sub climbs.
//
// `sub` is the depth to build AT, which is not always the sub-area being fought: an escort
// round (SubBossRound::rung) is the same fight drawn a rung shallower, and expressing that
// as "run the whole formula at sub-1" is what keeps an escort automatically consistent with
// the boss it guards. There is no second stat curve to keep in step with this one.
// The depth spine every authored boss is drawn on: Health and speed as a function of the
// area's tier and the rung within it. Named rather than inlined because the GUARDIAN
// (guardianEnemy, below) stands off the ladder but is still this area's, and has to read
// off exactly this curve: a copy of the formula there would be the second stat block
// AREA_CONTENT_STANDARD.md keeps warning about.
struct BossSpine { int health; int speed; };

BossSpine bossSpine(int tier, int sub) {
    return {kSubBossHealthBase + tier * 8 + sub * kSubBossHealthStep,
            kSubBossSpeedBase + tier + (sub >= kSubAreasPerArea - 1 ? 2 : 0)};
}

// What a boss wears while its own sheet is not drawn yet (SubBossDef::sprite,
// AreaDef::areaBossSprite left nullptr).
constexpr const char* kUndrawnBossSprite = "SPR_PET_CACHEMUTT";

CombatEnemy subBossEnemy(const AreaDef& a, int tier, int sub, const char* name,
                         const char* sprite, const SubBossDef* teacher,
                         const char* extraMoveId = nullptr) {
    const BossSpine spine = bossSpine(tier, sub);
    const int health = spine.health;
    const int speed = spine.speed;
    std::vector<const char*> moves = {"quick_jab"};
    if (sub >= 2) moves.push_back("packet_storm");
    if (sub >= kSubAreasPerArea - 1) {
        moves.push_back("fork_bomb");
        // The signature (sub 4) boss introduces its area's THREAT rider, where the
        // player brings the matching counter-mod earned in that same area's own loot
        // table (AreaDef::modPoolIds). An escort drops to a shallower `sub` and so never
        // carries it: the rider is the wall's tell, not the doorway's.
        if (a.apexThreatMoveId) moves.push_back(a.apexThreatMoveId);
    }
    // ...and what this boss TEACHES, on top of the depth spine. This is the only reason
    // most of the move roster is reachable at all: a drop is drawn from the defeated
    // enemy's kit, so a move reaches a player exactly when some boss row names it. An
    // escort carries its boss's list too: it is that boss a rung shallower, and the
    // not-yet-owned drop filter stops the extra rounds from paying twice.
    if (teacher)
        for (const char* id : teacher->teaches)
            if (id) moves.push_back(id);
    if (extraMoveId) moves.push_back(extraMoveId);
    CombatEnemy e{name, sprite ? sprite : kUndrawnBossSprite, tier + 1, health, speed,
                  std::move(moves)};
    e.lockResist = kBossLockResist;
    e.level = ladderBandCentre(tier - 1, sub + 1);
    e.hasLevel = true;
    return e;
}
}  // namespace

BossGauntlet subAreaBoss(int areaIdx, int sub) {
    // The sub-area's boss, fought as the rounds its own row spells out, usually one, but
    // a row may author escorts (Castle Rapidscare's pawn ranks) and they run back-to-back
    // on the same carried-Health plumbing (startBossRound/finishBossRound) the area boss
    // already uses. Boss names are a content pool disjoint from the roster + the wild
    // malbeasts (namespace guard, tested), owned by each area's own AreaDef.
    if (areaIdx < 0) areaIdx = 0;
    if (areaIdx >= kAreaCount) areaIdx = kAreaCount - 1;
    if (sub < 0) sub = 0;
    if (sub >= kSubAreasPerArea) sub = kSubAreasPerArea - 1;
    const AreaDef& a = area(areaIdx);
    const SubBossDef& b = a.subBosses[sub];
    const int tier = areaTier(areaIdx);
    BossGauntlet g{b.name, tier + 1, {}};
    for (int r = 0; r < b.roundCount(); ++r) {
        const SubBossRound rd = b.round(r);
        // An escort's rung is a DELTA, so the depth it lands on may sit BELOW the area's
        // first sub-area, on purpose: a doorway boss (sub 0) has nowhere shallower to draw
        // from, and flooring at 0 would silently hand it an escort identical to itself. The
        // formula stays sound below zero (Health is base + tier*8 + depth*step, and the
        // move rungs are all `depth >= n` tests), so the floor only has to keep Health
        // positive: a full ladder-span below is as far as any escort can reach.
        int depth = sub + rd.rung;
        if (depth < -(kSubAreasPerArea - 1)) depth = -(kSubAreasPerArea - 1);
        if (depth >= kSubAreasPerArea) depth = kSubAreasPerArea - 1;
        g.rounds.push_back(
            subBossEnemy(a, tier, depth, rd.name, rd.sprite ? rd.sprite : b.sprite, &b));
    }
    return g;
}

BossGauntlet areaBoss(int areaIdx) {
    // Five rounds back-to-back. Health carries across them (no heal), so this is the real
    // finale. The first four are the area's sub-area bosses; the fifth is the AREA BOSS
    // itself, on the signature rung's stats and kit plus its own move, drawn on its own
    // Daemon-wide sheet.
    //
    // Each sub-area contributes its boss (that banner, at its own rung) without the
    // escorts. So the finale stays exactly five rounds however many escorts a sub-area
    // grows: composing whole sub-gauntlets would balloon the area boss every time one rung
    // gained a round, a cost nobody authoring that rung intends. It is also why this
    // builds the enemy directly instead of picking a round out of subAreaBoss: a round is
    // named for the shape it takes IN ITS OWN fight (THE BACK RANK), and the finale is
    // announcing the boss (THE EIGHT PWNS).
    if (areaIdx < 0) areaIdx = 0;
    if (areaIdx >= kAreaCount) areaIdx = kAreaCount - 1;
    const AreaDef& a = area(areaIdx);
    const int tier = areaTier(areaIdx);
    BossGauntlet g{a.areaBossName, tier + 1, {}};
    for (int s = 0; s < kSubAreasPerArea; ++s) {
        // The area boss's own move rides only on the last round, so it rewards clearing
        // all five stages: that sub-boss's own fight never carries it (a drop is rolled
        // per round, off the round's own kit, so where the move sits IS what it costs to
        // learn).
        const bool finale = (s == kSubAreasPerArea - 1);
        const SubBossDef& b = a.subBosses[s];
        g.rounds.push_back(subBossEnemy(a, tier, s, finale ? a.areaBossName : b.name,
                                        finale ? a.areaBossSprite : b.sprite, &b,
                                        finale ? a.areaBossMoveId : nullptr));
    }
    return g;
}

CombatEnemy guardianEnemy(int areaIdx, int sub) {
    // The area's guardian, as a fight. It is drawn on the same spine as every boss, at
    // the rung the pet is on, and then stepped up by the shared kGuardian* margin, so
    // it is always a step above the stretch it was met in.
    //
    // `sub`, and not the area's deepest rung: a guardian is met on the WALK and the
    // walk can be armed anywhere, so pinning it to the gauntlet's last stage would put
    // a wall in front of a pet on its first sub-area that it cannot have built for yet,
    // and losing here ends the run, the same as any wild. Meeting the pet where it
    // stands is also the truer reading of what the thing is: it watches this stretch,
    // and it is above whatever the stretch is fielding.
    //
    // Two deliberate omissions. It does NOT carry the area's apexThreatMoveId: that
    // rider is the signature boss's tell and the only way to earn it, and a second
    // carrier would quietly hand it out on the walk. It does not set isWild, so the
    // wild challenge buff never applies.
    //
    // Its "stronger mods" are the stat leans, because an enemy fields leans rather than a
    // mod rack (CombatEnemy has no loadout): powerMultPct and defense are the same
    // two numbers a mod would have moved, applied directly.
    if (areaIdx < 0) areaIdx = 0;
    if (areaIdx >= kAreaCount) areaIdx = kAreaCount - 1;
    if (sub < 0) sub = 0;
    if (sub >= kSubAreasPerArea) sub = kSubAreasPerArea - 1;
    const AreaDef& a = area(areaIdx);
    const int tier = areaTier(areaIdx);
    const BossSpine spine = bossSpine(tier, sub);

    // NO FRAME: a guardian is drawn as the flock it is (FX_SWARM, core/render/swarm.h),
    // which costs no art. isSwarm is what tells the stage that
    // this empty seat is a creature and not a fighter whose art is missing.
    CombatEnemy e{a.guardian.name,
                  nullptr,
                  tier + 1,
                  spine.health * (100 + kGuardianHealthBonusPct) / 100,
                  spine.speed + kGuardianSpeedBonus,
                  {"quick_jab", "packet_storm", "fork_bomb"}};
    // ...and what beating it TEACHES, which is the only place these moves are carried
    // (content_moves.cpp's guardian pool).
    for (const char* id : a.guardian.teaches)
        if (id) e.moveIds.push_back(id);
    e.powerMultPct = kGuardianPowerMultPct;
    e.defense = kGuardianDefense;
    e.isSwarm = true;
    e.level = ladderBandCentre(areaIdx, sub + 1);
    e.hasLevel = true;
    return e;
}

// Zone move pools ------------------------------------------------
//
// What a PLACE can teach, as opposed to what a fight can. Built from the enemy builders
// above, so a kit that changes shape (a rung of the wild ladder, an escort round, a
// guardian's list) changes what its zone is advertised as teaching in the same edit. A
// parallel table would be the one thing this must never be: a promise the drop roll
// does not keep.

namespace {
void poolAdd(std::vector<const char*>& out, const char* id) {
    if (!id) return;
    for (const char* c : out)
        if (std::strcmp(c, id) == 0) return;
    out.push_back(id);
}
void poolAdd(std::vector<const char*>& out, const std::vector<const char*>& ids) {
    for (const char* id : ids) poolAdd(out, id);
}
void poolAdd(std::vector<const char*>& out, const char* const* ids, int n) {
    for (int i = 0; i < n; ++i) poolAdd(out, ids[i]);
}
void poolAdd(std::vector<const char*>& out, const BossGauntlet& g) {
    for (const CombatEnemy& e : g.rounds) poolAdd(out, e.moveIds);
}

std::vector<const char*> buildSubAreaMovePool(int areaIdx, int sub) {
    std::vector<const char*> out;
    // The WILDS, both of the area's pair: which of the two a walk rolls is a coin the
    // player does not call, so a rung teaches the union of them.
    for (uint32_t variant = 0; variant < kWildMalbeastVariants; ++variant) {
        CombatEnemy e = wildMalbeastIn(areaIdx, variant);
        applyWildSubAreaRamp(e, areaIdx, sub);        // the rung, the area pair, the signature
        poolAdd(out, e.moveIds);
    }
    poolAdd(out, subAreaBoss(areaIdx, sub));          // ...the boss and any escorts with it
    poolAdd(out, guardianEnemy(areaIdx, sub).moveIds);  // ...and what watches the walk
    return out;
}

std::vector<const char*> buildAreaGauntletMovePool(int areaIdx) {
    std::vector<const char*> out;
    poolAdd(out, areaBoss(areaIdx));
    return out;
}

std::vector<const char*> buildAreaMovePool(int areaIdx) {
    std::vector<const char*> out;
    for (int sub = 0; sub < kSubAreasPerArea; ++sub)
        poolAdd(out, subAreaMovePool(areaIdx, sub));
    poolAdd(out, areaGauntletMovePool(areaIdx));
    return out;
}

std::vector<const char*> buildDeepWebMovePool() {
    std::vector<const char*> out;
    for (int rung = 0; rung < kDeepWebMoveRungTotal; ++rung)
        poolAdd(out, kDeepWebMoveRungs[rung], kDeepWebMoveRungCounts[rung]);
    poolAdd(out, kDeepWebMovesBoss, kDeepWebMovesBossCount);
    poolAdd(out, kDeepWebWildAttackMoveId);
    poolAdd(out, kDeepWebWildDefendMoveId);
    return out;
}

std::vector<const char*> buildDarkWebMovePool() {
    // applyDarkWebScale draws the DEEP pool at every depth (there is no shallow end to
    // the crawl), plus the dive's own pair, which it borrows.
    std::vector<const char*> out;
    poolAdd(out, kDeepWebMovesBoss, kDeepWebMovesBossCount);
    poolAdd(out, kDeepWebWildAttackMoveId);
    poolAdd(out, kDeepWebWildDefendMoveId);
    return out;
}

// One table per zone shape, filled on first ask and kept. `built` rather than an empty
// test because a pool may legitimately BE empty (an area whose every kit is the shared
// spine), and rebuilding that one every repaint is the case this cache exists for.
struct MovePoolCache {
    std::vector<const char*> ids;
    bool built = false;
};
MovePoolCache kSubPools[kAreaCount][kSubAreasPerArea];
MovePoolCache kGauntletPools[kAreaCount];
MovePoolCache kAreaPools[kAreaCount];
MovePoolCache kDeepWebPool;
MovePoolCache kDarkWebPool;

template <typename Build>
const std::vector<const char*>& poolOf(MovePoolCache& c, Build build) {
    if (!c.built) {
        c.ids = build();
        c.built = true;
    }
    return c.ids;
}
}  // namespace

const std::vector<const char*>& subAreaMovePool(int areaIdx, int sub) {
    if (areaIdx < 0) areaIdx = 0;
    if (areaIdx >= kAreaCount) areaIdx = kAreaCount - 1;
    if (sub < 0) sub = 0;
    if (sub >= kSubAreasPerArea) sub = kSubAreasPerArea - 1;
    return poolOf(kSubPools[areaIdx][sub],
                  [&] { return buildSubAreaMovePool(areaIdx, sub); });
}

const std::vector<const char*>& areaGauntletMovePool(int areaIdx) {
    if (areaIdx < 0) areaIdx = 0;
    if (areaIdx >= kAreaCount) areaIdx = kAreaCount - 1;
    return poolOf(kGauntletPools[areaIdx],
                  [&] { return buildAreaGauntletMovePool(areaIdx); });
}

const std::vector<const char*>& areaMovePool(int areaIdx) {
    if (areaIdx < 0) areaIdx = 0;
    if (areaIdx >= kAreaCount) areaIdx = kAreaCount - 1;
    return poolOf(kAreaPools[areaIdx], [&] { return buildAreaMovePool(areaIdx); });
}

const std::vector<const char*>& deepWebMovePool() {
    return poolOf(kDeepWebPool, [] { return buildDeepWebMovePool(); });
}

const std::vector<const char*>& darkWebMovePool() {
    return poolOf(kDarkWebPool, [] { return buildDarkWebMovePool(); });
}

// Bits payout. randInt(R, R²): one uniform draw in the inclusive range.
int normalBitsReward(int stageRank, uint32_t& rng) {
    const int R = stageRank < 1 ? 1 : stageRank;
    const int lo = R, hi = R * R;                 // Process 2..4, Script 3..9, ...
    const int span = hi - lo + 1;                 // ≥1 (hi≥lo since R≥1)
    lcgAdvance(rng);
    return lo + static_cast<int>((rng >> 16) % static_cast<uint32_t>(span));
}

// A boss rolls the normal range R times and sums (Process boss 4..8, Script boss
// 9..27, Daemon boss 16..64). A gauntlet calls this once per round and banks the
// lump for the end (game orchestration).
int bossBitsReward(int stageRank, uint32_t& rng) {
    const int R = stageRank < 1 ? 1 : stageRank;
    int total = 0;
    for (int i = 0; i < R; ++i) total += normalBitsReward(R, rng);
    return total;
}

// level-difference XP scaling. See combat.h for the contract.
int wildWinXp(int baseXp, int enemyLevel, int petLevel) {
    const int diff = enemyLevel - petLevel;              // >0 = punching up
    // The two directions carry their own rate (tunables.h): a level of punching up is
    // worth more than a level of farming shallow costs, so the same pet reads the ladder
    // as "go deeper" rather than "the rung you cleared is worthless now".
    const int rate = diff >= 0 ? kWildXpOverLevelPct : kWildXpUnderLevelPct;
    int pct = 100 + diff * rate;
    if (pct < kWildXpDiffMinPct) pct = kWildXpDiffMinPct; // floor (never zero)
    if (pct > kWildXpDiffMaxPct) pct = kWildXpDiffMaxPct; // ceiling (cap the bonus)
    int xp = baseXp * pct / 100;
    return xp < 1 ? 1 : xp;                              // always at least a trickle
}

// The accelerating pair. Counted in whole points, one multiply per band, so neither
// rounds a band away.
int levelPowerPct(int points) {
    if (points <= 0) return 0;
    const int base = points < kLevelPowerSpecPoints ? points : kLevelPowerSpecPoints;
    const int spec = points - base;
    return base * kLevelPowerPctPerPoint + spec * kLevelPowerPctPerSpecPoint;
}

int levelHealthPct(int points) {
    if (points <= 0) return 0;
    const int base = points < kLevelHealthSpecPoints ? points : kLevelHealthSpecPoints;
    const int spec = points - base;
    return base * kLevelHealthPctPerPoint + spec * kLevelHealthPctPerSpecPoint;
}

int healthBody(const Combatant& c) {
    return c.bodyHealth > 0 ? c.bodyHealth : c.maxHealth;
}

int levelDefensePierceResistPct(int points) {
    return points >= kLevelDefensePierceResistPoints ? kLevelDefensePierceResistPct : 0;
}

int levelDefenseBraceRetainPct(int points) {
    return points >= kLevelDefenseBraceRetainPoints ? kLevelDefenseBraceRetainPct : 0;
}

int levelDefenseBackscatterPct(int points) {
    return points >= kLevelDefenseBackscatterPoints ? kLevelDefenseBackscatterPct : 0;
}

// The rest of the ladder, all cut to the same pattern: one threshold, one magnitude, a
// total function of the point count and 0 below the rung. Written out one per tier rather
// than folded into a table lookup because each names the tunable it pays in, and a table
// of (threshold, magnitude) pairs would hide exactly the thing a reader came here for.
int levelPowerPiercePct(int points) {
    return points >= kStatTier2Points ? kLevelPowerPiercePct : 0;
}

int levelPowerGuardSmashPct(int points) {
    return points >= kStatTier3Points ? kLevelPowerGuardSmashPct : 0;
}

int levelHealthScrubPct(int points) {
    return points >= kStatTier3Points ? kLevelHealthScrubPct : 0;
}

int levelHealthOwnDamagePct(int points) {
    return points >= kStatTier2Points ? kLevelHealthOwnDamagePct : 0;
}

int levelSpeedFirstStrikeMult(int points) {
    return points >= kStatTier1Points ? kLevelSpeedFirstStrikeMult : 1;
}

int levelSpeedAdrenalinePerStep(int points) {
    return points >= kStatTier3Points ? kLevelSpeedAdrenalinePerStep : 0;
}

// Speed T2, as the extra initiative it actually hands over. The rung is earned at
// kStatTier2Points but only PAYS while this fighter's Speed points trail the opponent's:
// strictly, so two pets with identical investment get no catch-up.
//
// CLAMPED AT PARITY, which is the whole difference between a catch-up rung and a broken
// stat. At the raw doubled rate a pet with 16 points out-runs one with 20, and investing
// more in Speed would make a pet slower against that rival. So the bonus stops the moment
// the two are level: the rung is worth up to double, and never worth passing them.
// Against an opponent far ahead it still falls short (16 points close to 32, not to 100),
// so committing to Speed is not made pointless by the rung that exists to forgive not
// committing to it.
int levelSpeedUnderdogBonus(int points, int enemyPoints) {
    if (points < kStatTier2Points || points >= enemyPoints) return 0;
    const int doubled = points * (kLevelSpeedUnderdogPerPoint - kLevelSpeedPerPoint);
    const int toParity = (enemyPoints - points) * kLevelSpeedPerPoint;
    return doubled < toParity ? doubled : toParity;
}

void applySpeedRivalry(Combatant& a, Combatant& b) {
    // Both sides asked, and each judged against the OTHER'S un-adjusted point count: the
    // rung measures investment, so the two answers cannot depend on which side is handled
    // first. Adding a bonus on top of what applyLevelStatPoints already banked, rather
    // than deferring the whole contribution, keeps a Combatant built alone (a Sim dummy,
    // an arena scout sheet) carrying its real speed and makes this exactly a no-op for
    // everyone else.
    const int aBonus = levelSpeedUnderdogBonus(a.speedPoints, b.speedPoints);
    const int bBonus = levelSpeedUnderdogBonus(b.speedPoints, a.speedPoints);
    a.speed += static_cast<float>(aBonus);
    b.speed += static_cast<float>(bBonus);
}

float effectiveSpeed(const Combatant& c) {
    if (c.adrenalinePerStep <= 0 || c.maxHealth <= 0) return c.speed;
    // Health is left unclamped between a hit and checkOutcome's floor, so a fighter buried
    // past 0 would otherwise read as more than 100% missing and be handed initiative it
    // will never spend. Clamped here rather than there: that floor is deliberately late
    // (the Backup Drive weighs the hole before it is erased).
    const int health = c.health > 0 ? c.health : 0;
    const int missingPct = (c.maxHealth - health) * 100 / c.maxHealth;
    const int steps = missingPct / kLevelSpeedAdrenalineStepPct;
    return c.speed + static_cast<float>(steps * c.adrenalinePerStep);
}

int levelDefenseRating(int points) {
    return points > 0 ? points * kLevelDefensePerPoint : 0;
}

// The curve and why it is this one are on the declaration (combat.h). Rounded to the
// nearest point rather than truncated: the hits here are small, and truncating a curve
// whose ratings are rarely exact percentages would quietly add a point of cut to most of
// them. 64-bit in the middle because neither side is bounded: a deep wall and a big hit
// multiply.
int defendedDamage(int dmg, int defense) {
    if (dmg <= 0) return dmg;
    const int64_t d = dmg;
    const int64_t neg = defense < 0 ? -int64_t{defense} : 0;
    const int64_t num = defense >= 0 ? d * 100 : d * (100 + 2 * neg);
    const int64_t den = defense >= 0 ? 100 + int64_t{defense} : 100 + neg;
    return static_cast<int>((2 * num + den) / (2 * den));
}

// Rounded to the nearest whole percent, away from zero on a half, so a rating that is
// visibly there never reads as a 0% cut.
int defenseCutPct(int defense) {
    const int64_t d = defense;
    const int64_t den = defense >= 0 ? 100 + d : 100 - d;
    const int64_t num = 100 * d;
    return static_cast<int>(num >= 0 ? (2 * num + den) / (2 * den)
                                     : -((-2 * num + den) / (2 * den)));
}

// The exchange and why it is this one are on the declaration (combat.h).
int capOverflowHealth(int overflowPct, int perPointPct, int body) {
    if (overflowPct <= 0 || perPointPct <= 0 || body <= 0) return 0;
    return overflowPct * body * kLevelHealthPctPerPoint / (100 * perPointPct);
}

void applyLevelStatPoints(Combatant& c, const int statPoints[kLevelStatCount]) {
    if (!statPoints) return;
    const int power = statPoints[statIndex(LevelStat::Power)];
    const int defense = statPoints[statIndex(LevelStat::Defense)];
    const int speed = statPoints[statIndex(LevelStat::Speed)];
    const int health = statPoints[statIndex(LevelStat::Health)];
    // power → +% attack lean, ACCELERATING past its specialisation point (levelPowerPct); defense →
    // +DEF rating (linear and uncapped: the curve itself keeps a hit from ever being nulled) AND +%
    // defend-move brace magnitude AND, past their thresholds, the three investment TIERS (pierce
    // resist, brace retain, backscatter); speed → +initiative, plus the three tempo tiers (first
    // strike, the underdog rate, adrenaline); max-Health → +HP, accelerating like power, plus its
    // turn-start scrub and its one free death-save. The per-point half and the tier half of every
    // stat are applied HERE together: they are one investment and reading them apart is what let
    // the thresholds drift. Multiplicative, so it does not act as hidden stage scaling. A level
    // bonus added into powerMultPct lands on a base the stage multiplier has already inflated
    // (kStagePowerScalePct runs 100 -> 230), so the same earned point was worth 32% more damage on
    // a Process pet and 14% on a Daemon: the stat quietly decayed across exactly the stretch a
    // player spends earning it. As a percentage OF the pet's own output it is worth the same
    // everywhere, which is what the row always said it was. It scales the whole output, mods
    // included, as those rows describe.
    c.powerMultPct = c.powerMultPct * (100 + levelPowerPct(power)) / 100;
    c.defense += levelDefenseRating(defense);
    c.pierceResistPct = levelDefensePierceResistPct(defense);
    c.braceRetainPct = kBraceRetainBasePct + levelDefenseBraceRetainPct(defense);
    c.backscatterPct = levelDefenseBackscatterPct(defense);
    // The rest of the ladder. Every rung this fighter has NOT reached resolves to its
    // inert value, so this block is unconditional and a pet with nothing invested carries
    // the same fields as one that built for a stat: the fight never asks "does this
    // fighter have tiers", only "what is this field".
    c.piercePct = levelPowerPiercePct(power);
    c.guardSmashPct = levelPowerGuardSmashPct(power);
    c.firstStrikeMult = levelSpeedFirstStrikeMult(speed);
    c.adrenalinePerStep = levelSpeedAdrenalinePerStep(speed);
    // Speed T2 is banked as its INPUTS, not its answer: the rate depends on the opponent,
    // and there isn't one yet (applySpeedRivalry, called once both fighters exist).
    c.speedPoints = speed;
    c.scrubPct = levelHealthScrubPct(health);
    c.stunResistRating =
        health > 0 ? health * kLevelHealthStunResistPerPoint : 0;
    c.ownHealthDamagePct = levelHealthOwnDamagePct(health);
    // What the brace cap refuses, paid into max-Health (capOverflowHealth). The rating
    // has no ceiling, so it is the only Defence discard left.
    int braceOverflow = 0;
    int brace = defense * kLevelDefenseBracePctPerPoint;
    if (brace > kLevelDefenseBraceCapPct) {
        braceOverflow = brace - kLevelDefenseBraceCapPct;
        brace = kLevelDefenseBraceCapPct;
    }
    c.defenseMultPct += brace;
    c.speed += speed * kLevelSpeedPerPoint;
    // Both measured against the body BEFORE either is added, so the order they land in
    // cannot change what they are worth.
    const int body = healthBody(c);
    c.maxHealth += body * levelHealthPct(health) / 100;
    c.maxHealth += capOverflowHealth(braceOverflow, kLevelDefenseBracePctPerPoint, body);
    c.health = c.maxHealth;
}

Combatant makeEnemyCombatant(const ContentRegistry& reg, const CombatEnemy& spec) {
    Combatant c;
    c.name = spec.name;
    c.spriteName = spec.spriteName;
    c.isSwarm = spec.isSwarm;
    c.diffPips = spec.diffPips;
    c.level = spec.level;
    c.hasLevel = spec.hasLevel;
    c.maxHealth = spec.maxHealth;
    c.health = spec.maxHealth;
    c.speed = spec.speed;
    c.lockResist = c.lockResistFloor = spec.lockResist;
    c.powerMultPct = spec.powerMultPct;
    // Taken from the spec as it is: the Defence curve never reaches immunity, so a rolled
    // dive enemy (applyDeepWebScale) spending a pile of points here is still hurtable.
    c.defense = spec.defense;
    if (spec.isWild) {                              // wild-encounter challenge buff
        c.maxHealth = c.maxHealth * kWildEnemyHealthPct / 100;
        c.health = c.maxHealth;
        c.enemyDamageMultPct = kWildEnemyDamagePct;
    }
    for (const char* id : spec.moveIds)
        if (const MoveDef* m = reg.move(id)) c.moves.push_back(m);
    if (c.moves.empty())                            // never actionless
        if (const MoveDef* d = reg.move("quick_jab")) c.moves.push_back(d);
    resolveChains(reg, c);
    buildWildPools(reg, c, c.stage);
    return c;
}

} // namespace mal
