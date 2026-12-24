#include "core/model/combat_factory.h"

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
        const int mag = modMagnitudeFor(*m, c.line);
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
