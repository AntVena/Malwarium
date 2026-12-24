#include "core/model/combat_factory.h"

#include <algorithm>
#include <cstring>

#include "tunables.h"
#include "core/content/registry.h"
#include "core/model/level_curves.h"
#include "core/model/loadout.h"
#include "core/model/move_loadout.h"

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

namespace {

// One pool entry per UNLOCKED slot: that slot's equipped move when it is present and
// unlocked at this stage, else the default (Quick Jab) filling the gap. So a fully-kitted
// pet never rolls Quick Jab, and an unequipped one rolls nothing else.
void seatMoves(const ContentRegistry& reg, Combatant& c, const MoveLoadout& moves) {
    const int slots = MoveLoadout::slotsForStage(c.stage);
    for (int i = 0; i < slots; ++i) {
        const char* id = moves.equipped(i);
        const MoveDef* m = id ? reg.move(id) : nullptr;
        if (!m || !moveUnlockedAtStage(*m, c.stage)) m = reg.move(moves.defaultMove());
        if (m) c.moves.push_back(m);
    }
}

int movesOfKind(const Combatant& c, MoveDef::Kind kind) {
    int n = 0;
    for (const MoveDef* m : c.moves) n += m->kind == kind ? 1 : 0;
    return n;
}

// MULTIPLICATIVE, for the reason applyLevelStatPoints (below) spells out at length about the
// level bonus: a flat add lands on a base kStagePowerScalePct has already inflated, so the
// same row would be worth less on each later stage. The prose says "raises attack power by
// {mag}%" and this is what makes that true at every one.
//
// The CONDITIONAL power rows (Meltdown Core, Race Condition, the Ledger's owed half) still
// add into `mult` at the damage calc and are left that way on purpose: they measure healthy,
// their magnitudes were picked against that base, and they are read at a different point in
// the pipeline. Change them only with a balance sweep, because the units differ.
void raisePower(Combatant& c, int pct) { c.powerMultPct = c.powerMultPct * (100 + pct) / 100; }

// One equipped mod, read at fight start. What it changes outright lands on the base stats
// here; what stays live for the fight goes into c.mods for the turn engine to read, folded
// in by its own ModRule (mod_state.cpp), which is where a second copy of the same kind is
// reconciled. A `line` affinity ADDS its bonus when the pet's line matches (never locks).
void installMod(Combatant& c, const ModDef& m) {
    const int mag = modMagnitudeFor(m, c.line);
    switch (m.effectKind) {
        case ModEffect::PowerPct: raisePower(c, mag); break;
        case ModEffect::Defense:  c.defense += mag; break;
        case ModEffect::MaxHealth:
            c.maxHealth += mag;
            c.health += mag;
            c.speed -= m.magnitude2;   // Cold Storage: a bulk buffer costs a little boot speed
            break;
        case ModEffect::Speed:
            c.speed += mag;
            raisePower(c, -m.magnitude2);   // Overclock: a small attack-power COST
            break;
        case ModEffect::AttackCountPowerPct:   // Botnet Swarm: +mag% power PER Attack move
            raisePower(c, mag * movesOfKind(c, MoveDef::Kind::Attack));
            break;
        case ModEffect::DefendCountDefense:    // Air-Gap Ward: +mag DEF PER Defend move
            c.defense += mag * movesOfKind(c, MoveDef::Kind::Defend);
            break;
        case ModEffect::ExtortionLedger:
            // The STANDING half is DEF rating and lands on the base like any other. Only
            // the seizure WINDOW stays live, since it opens and closes mid-fight.
            c.defense += mag;
            c.mods.apply(m.effectKind, mag, m.magnitude2);
            break;
        case ModEffect::RaidMirror:
        case ModEffect::Thorns:
        case ModEffect::DeathBlast:
        case ModEffect::MaxHitCapPct:
        case ModEffect::LoadBalance:
        case ModEffect::WatchdogClamp:
        case ModEffect::FaradayCut:
        case ModEffect::ArmorPiercePct:
        case ModEffect::RegenPerTurn:
        case ModEffect::FirstStrikeRankMult:
        case ModEffect::FirstHitCutPct:
        case ModEffect::LowHealthPowerPct:
        case ModEffect::GambleBattlePowerPct:
        case ModEffect::ConditionalThorns:
        case ModEffect::StealAmplifyPct:
        case ModEffect::ExecOverridePct:
        case ModEffect::ReplicaSpawnPct:
        case ModEffect::ReplicaWorthPct:
        case ModEffect::PolymorphEffectPct:
        case ModEffect::ScrambleWard:
            c.mods.apply(m.effectKind, mag, m.magnitude2);
            break;
        case ModEffect::PostBattleBits:  // read post-battle by the Game (Packet Sniffer)
        case ModEffect::FatigueFragCut:  // read at the frag tax (Heat Sink)
        case ModEffect::None:
            break;
    }
}

// ECC Memory and Load Balancer both declare their magnitude as a % of max Health; resolve
// each to the flat number the damage pipeline compares a hit against. Runs once every mod is
// in, so a MaxHealth one in another slot already counts. Always a real cap, never a 0 that
// reads as uncapped.
void resolveHealthShares(Combatant& c) {
    const auto shareOfHealth = [&](int pct) { return std::max(1, c.maxHealth * pct / 100); };
    if (ModState* ecc = c.mods.find(ModEffect::MaxHitCapPct); ecc && ecc->mag > 0)
        ecc->mag = shareOfHealth(ecc->mag);
    // A Load Balancer that declares no deferred share has nothing to split.
    if (ModState* lb = c.mods.find(ModEffect::LoadBalance); lb && lb->mag > 0)
        lb->mag = lb->mag2 > 0 ? shareOfHealth(lb->mag) : 0;
}

}  // namespace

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
    // The branch lean, scaled by the per-stage offensive multiplier so an evolved pet's
    // output keeps pace with tier-scaled enemy Health (4 to 8 exchanges).
    c.powerMultPct = pet.powerMultPct * kStagePowerScalePct[stageIndex(pet.stage)] / 100;
    c.fragMultPct = pet.fragMultPct;                // branch loss-Frag multiplier
    seatMoves(reg, c, moves);
    for (int i = 0; i < kModSlots; ++i)
        if (const ModDef* m = mods.equipped(i) ? reg.mod(mods.equipped(i)) : nullptr)
            installMod(c, *m);
    resolveHealthShares(c);
    resolveChains(reg, c);
    buildWildPools(reg, c, c.stage);
    return c;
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
    // dive enemy (applyEndlessScale) spending a pile of points here is still hurtable.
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
