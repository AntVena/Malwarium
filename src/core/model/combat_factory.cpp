#include "core/model/combat_factory.h"

#include <algorithm>
#include <cstring>

#include "tunables.h"
#include "core/content/content_passives.h"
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

namespace {

// What wildcard `w` can roll: every row of its own KIND that `stage` has unlocked, banded generic,
// then line A's, then line B's (WildPool). No roll can nest, because the metamorphic rows belong to
// a line that no pool draws from.
WildPool wildPoolFor(const ContentRegistry& reg, const MoveDef& w, Stage stage) {
    WildPool p;
    const auto take = [&](const char* line) {
        for (const MoveDef* m : reg.allMoves()) {
            const bool ofLine = line ? m->line && std::strcmp(m->line, line) == 0 : !m->line;
            if (ofLine && m->kind == w.kind && moveUnlockedAtStage(*m, stage)) p.rows.push_back(m);
        }
        return static_cast<int>(p.rows.size());
    };
    // A borrowed row arrives carrying its line's passive.
    const auto borrow = [&](const char* line, LinePassives& passives) {
        const CreatureLine* cl = line ? reg.creatureLine(line) : nullptr;
        if (cl) passives = cl->passives;
        return line ? take(line) : static_cast<int>(p.rows.size());
    };
    p.genericEnd = take(nullptr);
    p.lineAEnd = borrow(w.drawLineA, p.passivesA);
    borrow(w.drawLineB, p.passivesB);
    return p;
}

}  // namespace

void buildWildPools(const ContentRegistry& reg, Combatant& c, Stage stage) {
    for (size_t i = 0; i < c.moves.size(); ++i) {
        if (!moveIsWildcard(*c.moves[i])) continue;
        // Sized by the first wildcard, so a fight without one allocates nothing: on the device an
        // allocation that fails is a reset.
        c.wildPools.resize(c.moves.size());
        c.wildPools[i] = wildPoolFor(reg, *c.moves[i], stage);
        c.polymorphic = true;
        if (const MoveDef* chimera = reg.chainStep(kChimeraId)) c.chimera = *chimera;
    }
}

void resolveChains(const ContentRegistry& reg, Combatant& c) {
    c.chainFollow.assign(c.moves.size(), nullptr);
    for (size_t i = 0; i < c.moves.size(); ++i)
        if (c.moves[i]->chainNextId)
            c.chainFollow[i] = reg.chainStep(c.moves[i]->chainNextId);
}

namespace {

// One move per UNLOCKED slot: the one equipped there if this stage can use it, else the default.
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

// Multiplicative, as a stat point is (applyLevelStatPoints), so the row's "{mag}%" is that at
// every stage. The CONDITIONAL rows (Meltdown Core, Race Condition, the Ledger's owed half) add
// into `mult` at the damage calc instead, and their magnitudes were picked for it: the units
// differ.
void raisePower(Combatant& c, int pct) { c.powerMultPct = c.powerMultPct * (100 + pct) / 100; }

// One equipped mod. What it changes outright lands on the base stats here, and what stays live for
// the fight goes into c.mods, folded in by its own ModRule (mod_state.cpp).
void installEffect(Combatant& c, ModEffect kind, int mag, int mag2) {
    switch (kind) {
        case ModEffect::PowerPct: raisePower(c, mag); break;
        case ModEffect::Defense:  c.defense += mag; break;
        case ModEffect::MaxHealth:
            c.maxHealth += mag;
            c.speed -= mag2;   // Cold Storage: a bulk buffer costs a little boot speed
            break;
        case ModEffect::Speed:
            c.speed += mag;
            raisePower(c, -mag2);   // Overclock: a small attack-power COST
            break;
        case ModEffect::AttackCountPowerPct:   // Botnet Swarm: +mag% power PER Attack move
            raisePower(c, mag * movesOfKind(c, MoveDef::Kind::Attack));
            break;
        case ModEffect::DefendCountDefense:    // Air-Gap Ward: +mag DEF PER Defend move
            c.defense += mag * movesOfKind(c, MoveDef::Kind::Defend);
            break;
        case ModEffect::ExtortionLedger:
            // The standing half. The other comes and goes with the ransom.
            c.defense += mag;
            c.mods.apply(kind, mag, mag2);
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
        case ModEffect::BackdoorFoothold:
        case ModEffect::ReplicaWorthPct:
        case ModEffect::PolymorphEffectPct:
        case ModEffect::ScrambleWard:
        case ModEffect::StealGuardPct:
        case ModEffect::OpeningTraps:
        case ModEffect::DeeperStrips:
        case ModEffect::CopyThorns:
        case ModEffect::OpeningCopies:
        case ModEffect::MoreLockedTricks:
        case ModEffect::FirstHookTrust:
        case ModEffect::RegrownTrust:
        case ModEffect::BubbleNoSpill:
        case ModEffect::HandoverMaxHealthPct:
        case ModEffect::OpeningLessons:
            c.mods.apply(kind, mag, mag2);
            break;
        case ModEffect::PostBattleBits:  // read post-battle by the Game (Packet Sniffer)
        case ModEffect::FatigueFragCut:  // read at the frag tax (Heat Sink)
        case ModEffect::RivalModPowerPct:   // these three wait for the other fighter
        case ModEffect::PassiveJam:         // (Combat::readRivalMods)
        case ModEffect::CopyRivalMods:
        case ModEffect::None:
            break;
    }
}

void installMod(Combatant& c, const ModDef& m) {
    installEffect(c, m.effectKind, modMagnitudeFor(m, c.line), m.magnitude2);
    if (modFavours(m, c.line)) installEffect(c, m.lineEffect, m.lineMagnitude, m.lineMagnitude2);
}

// ECC Memory and Load Balancer declare a % of max Health, and the damage pipeline compares a hit
// with a flat number. Runs once for each `kind`, with every mod in, so a MaxHealth one in another
// slot counts.
void resolveHealthShares(Combatant& c, ModEffect kind) {
    ModState* held = c.mods.find(kind);
    if (!held) return;
    // A Load Balancer that declares no deferred share has nothing to split.
    const bool splitsNothing = kind == ModEffect::LoadBalance && held->mag2 <= 0;
    held->mag = splitsNothing ? 0 : std::max(1, c.maxHealth * held->mag / 100);
}

}  // namespace

void fitCopiedMod(Combatant& c, const ModDef& m) {
    if (m.requiresLine && !(c.line && std::strcmp(m.requiresLine, c.line) == 0)) return;
    // A share of Health already resolved to a flat number cannot be weighed against a percentage.
    if (c.mods.find(m.effectKind)) return;
    const int before = c.maxHealth;
    installMod(c, m);
    c.health += c.maxHealth - before;
    if (m.effectKind == ModEffect::MaxHitCapPct || m.effectKind == ModEffect::LoadBalance)
        resolveHealthShares(c, m.effectKind);
}

Combatant makePlayerCombatant(const ContentRegistry& reg, const CreatureDef& pet,
                              const MoveLoadout& moves, const ModSlots& mods) {
    Combatant c;
    c.name = pet.displayName;
    c.spriteName = pet.spriteName;
    c.creature = &pet;
    c.stage = pet.stage;
    c.setLine(reg, pet.line);
    // The care branches trade in opposite currencies, Health and armour against power, priced so
    // the two take as many turns to put each other down.
    c.maxHealth = kMaxHealthByStage[stageIndex(pet.stage)] * creatureHealthMultPct(pet) / 100;
    c.bodyHealth = c.maxHealth;   // before any mod
    c.defense += creatureBranchDefense(pet);
    c.speed = kCombatBaseSpeed;
    // By stage as well, so an evolved pet keeps pace with tier-scaled enemy Health (4 to 8
    // exchanges).
    c.powerMultPct = pet.powerMultPct * kStagePowerScalePct[stageIndex(pet.stage)] / 100;
    c.fragMultPct = pet.fragMultPct;
    seatMoves(reg, c, moves);
    for (int i = 0; i < kModSlots; ++i)
        if (const ModDef* m = mods.equipped(i) ? reg.mod(mods.equipped(i)) : nullptr) {
            c.worn[c.wornCount++] = m;
            installMod(c, *m);
        }
    c.health = c.maxHealth;
    resolveHealthShares(c, ModEffect::MaxHitCapPct);
    resolveHealthShares(c, ModEffect::LoadBalance);
    resolveChains(reg, c);
    buildWildPools(reg, c, c.stage);
    return c;
}

void applyLevelStatPoints(Combatant& c, const int statPoints[kLevelStatCount]) {
    const int power = statPoints[statIndex(LevelStat::Power)];
    const int defense = statPoints[statIndex(LevelStat::Defense)];
    const int speed = statPoints[statIndex(LevelStat::Speed)];
    const int health = statPoints[statIndex(LevelStat::Health)];
    // A rung this fighter has not reached resolves to its inert value, so nothing here asks which
    // tiers it has (level_curves.h).
    //
    // Multiplicative: added into a base the stage has already inflated (kStagePowerScalePct runs
    // 100 to 230), a point would be worth less on every later stage, across the stretch spent
    // earning it.
    c.powerMultPct = c.powerMultPct * (100 + levelPowerPct(power)) / 100;
    c.defense += levelDefenseRating(defense);
    c.pierceResistPct = levelDefensePierceResistPct(defense);
    c.braceRetainPct = kBraceRetainBasePct + levelDefenseBraceRetainPct(defense);
    c.backscatterPct = levelDefenseBackscatterPct(defense);
    c.piercePct = levelPowerPiercePct(power);
    c.guardSmashPct = levelPowerGuardSmashPct(power);
    c.firstStrikeMult = levelSpeedFirstStrikeMult(speed);
    c.adrenalinePerStep = levelSpeedAdrenalinePerStep(speed);
    // As its input: the rate depends on an opponent there isn't one of yet (applySpeedRivalry).
    c.speedPoints = speed;
    c.scrubPct = levelHealthScrubPct(health);
    c.stunResistRating = health * kLevelHealthStunResistPerPoint;
    c.ownHealthDamagePct = levelHealthOwnDamagePct(health);
    // What the brace cap refuses is paid into max Health (capOverflowHealth).
    const int bracePct = defense * kLevelDefenseBracePctPerPoint;
    const int brace = std::min(bracePct, kLevelDefenseBraceCapPct);
    c.defenseMultPct += brace;
    c.speed += speed * kLevelSpeedPerPoint;
    // Both measured against the body BEFORE either is added, so the order they land in
    // cannot change what they are worth.
    const int body = healthBody(c);
    c.maxHealth += body * levelHealthPct(health) / 100;
    c.maxHealth += capOverflowHealth(bracePct - brace, kLevelDefenseBracePctPerPoint, body);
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
    c.speed = spec.speed;
    c.lockResist = c.lockResistFloor = spec.lockResist;
    c.powerMultPct = spec.powerMultPct;
    c.defense = spec.defense;
    if (spec.isWild) {   // the challenge buff
        c.maxHealth = c.maxHealth * kWildEnemyHealthPct / 100;
        c.enemyDamageMultPct = kWildEnemyDamagePct;
    }
    c.health = c.maxHealth;
    for (const char* id : spec.moveIds)
        if (const MoveDef* m = reg.move(id)) c.moves.push_back(m);
    if (c.moves.empty())                            // never actionless
        if (const MoveDef* d = reg.move("quick_jab")) c.moves.push_back(d);
    resolveChains(reg, c);
    return c;
}

} // namespace mal
