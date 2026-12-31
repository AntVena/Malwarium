#include "core/model/combatant.h"

#include <algorithm>
#include <set>

#include "core/is_index.h"
#include "core/model/level_curves.h"
#include "tunables.h"

namespace mal {

void Combatant::restoreFromBackup() {
    if (!itemShield) return;
    itemShield = false;
    // ADDED to where the pet ended up, so one buried deep stays down with the drive spent.
    health += maxHealth / 2;
    backupUse = health > 0 ? BackupUse::Restored : BackupUse::Overwhelmed;
}

int attackPowerRank(const std::vector<const MoveDef*>& moves, int moveIdx) {
    if (!isIndex(moveIdx, static_cast<int>(moves.size()))) return 0;
    const MoveDef& cast = *moves[moveIdx];
    if (cast.kind != MoveDef::Kind::Attack) return 0;
    std::set<int> lighter;
    for (const MoveDef* m : moves)
        if (m->kind == MoveDef::Kind::Attack && m->power < cast.power) lighter.insert(m->power);
    return 1 + static_cast<int>(lighter.size());
}

// 0 without a shield pooled past max Health, which keeps a fight without the track from drawing
// rng() for it.
int phishFrenzyLeanPct(const Combatant& c) {
    if (c.phishShieldPeak <= c.maxHealth || c.maxHealth <= 0) return 0;
    const int span = c.maxHealth * (kPhishFrenzyLeanFullMult - 1);
    const int pct = (c.phishShieldPeak - c.maxHealth) * 100 / span;
    return std::min(pct, kPhishFrenzyLeanMaxPct);
}

int ledgerGrudgePct(const Combatant& c) {
    const int base = kMaxHealthByStage[stageIndex(c.stage)];
    const int pct = c.ransomPool * kLedgerGrudgeFullPct / base;
    return std::min(pct, kLedgerGrudgeMaxPct);
}

int phishPoolSiphonBonusPct(const Combatant& c) {
    // Against the STAGE body: earned Health in the denominator would make a Health-steered pet
    // worse at its own line's mechanic.
    const int base = kMaxHealthByStage[stageIndex(c.stage)];
    const int own = c.shieldHp * kPhishPoolSiphonFullPct / base;
    const int pct = own * (100 + c.mods.mag(ModEffect::StealAmplifyPct)) / 100;
    return std::min(pct, kPhishPoolSiphonMaxPct);
}

int stunLandPct(const Combatant& c) {
    const int rating = c.lockResist * kLockResistRatingPerPoint + c.stunResistRating;
    return std::max(1, defendedDamage(100, rating));
}

int healthPct(const Combatant& c) {
    if (c.maxHealth <= 0 || c.health <= 0) return 0;
    return std::max(1, c.health * 100 / c.maxHealth);
}

int healthBody(const Combatant& c) {
    return c.bodyHealth > 0 ? c.bodyHealth : c.maxHealth;
}

bool Combatant::wears(ModEffect kind) const {
    return std::any_of(worn, worn + wornCount,
                       [kind](const ModDef* m) { return m->effectKind == kind; });
}

int Combatant::wornMag(ModEffect kind) const {
    int mag = 0;   // the best copy, as a mod that cannot stack folds (mod_state.cpp)
    for (int i = 0; i < wornCount; ++i)
        if (worn[i]->effectKind == kind) mag = std::max(mag, modMagnitudeFor(*worn[i], line));
    return mag;
}

void applySpeedRivalry(Combatant& a, Combatant& b) {
    // Points against points, which neither bonus moves, so the order cannot matter. On top of the
    // speed the points already bought, so a fighter built alone carries its real one.
    const int aBonus = levelSpeedUnderdogBonus(a.speedPoints, b.speedPoints);
    const int bBonus = levelSpeedUnderdogBonus(b.speedPoints, a.speedPoints);
    a.speed += static_cast<float>(aBonus);
    b.speed += static_cast<float>(bBonus);
}

float effectiveSpeed(const Combatant& c) {
    if (c.adrenalinePerStep <= 0 || c.maxHealth <= 0) return c.liveSpeed();
    // Health sits below 0 between a hit and checkOutcome: no more than all of it can be missing.
    const int health = std::max(0, c.health);
    const int missingPct = (c.maxHealth - health) * 100 / c.maxHealth;
    const int steps = missingPct / kLevelSpeedAdrenalineStepPct;
    return c.liveSpeed() + static_cast<float>(steps * c.adrenalinePerStep);
}

} // namespace mal
