#include "core/model/combatant.h"

#include <algorithm>
#include <set>

#include "core/is_index.h"
#include "core/model/level_curves.h"
#include "tunables.h"

namespace mal {

int Combatant::heldCount() const {
    int n = 0;
    for (size_t i = 0; i < moves.size(); ++i) n += holds(static_cast<int>(i)) ? 1 : 0;
    return n;
}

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
int Combatant::wholeBubble() const {
    return kPhishBubbleByStage[stageIndex(stage)] * defenseMultPct / 100 * (100 + bubbleThickPct) /
           100;
}

int Combatant::liveTrust() const {
    return shieldHp > 0 && shieldHp <= wholeBubble() ? trust : 0;
}

int conTakes(const Combatant& c, int pct) {
    const int won = c.livePower() - c.basePowerMultPct;
    const int power = 100 + (c.basePowerMultPct - 100) * kPhishStartPowerPct / 100 + won;
    // Rounded, or the small shares would sit still through half the ramp.
    return (pct * std::max(1, c.liveTrust()) * std::max(kStealPowerFloorPct, power) + 50) / 100;
}

int ledgerGrudgePct(const Combatant& c) {
    const int base = kMaxHealthByStage[stageIndex(c.stage)];
    const int pct = c.ransomPool * kLedgerGrudgeFullPct / base;
    return std::min(pct, kLedgerGrudgeMaxPct);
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
    if (c.adrenalinePerStep <= 0 || c.maxHealth <= 0) return c.speed;
    // Health sits below 0 between a hit and checkOutcome: no more than all of it can be missing.
    const int health = std::max(0, c.health);
    const int missingPct = (c.maxHealth - health) * 100 / c.maxHealth;
    const int steps = missingPct / kLevelSpeedAdrenalineStepPct;
    return c.speed + static_cast<float>(steps * c.adrenalinePerStep);
}

Pace turnPace(const Combatant& a, const Combatant& b) {
    const float as = std::max(1.0f, effectiveSpeed(a));
    const float bs = std::max(1.0f, effectiveSpeed(b));
    const float lead = std::max(as, bs) / std::min(as, bs) - 1;
    // The slower waits longer and the faster keeps its own pace, or a big lead would bank several
    // turns at once and the slower would never be dealt one.
    const float turns = std::min<float>(1 + lead * lead, kSpeedTurnsMax);
    const float slower = std::max(as, bs) / turns;
    // A clog is a share of its turns and not of its speed, which a small lead would swallow.
    const auto clogged = [](const Combatant& c, float pace) {
        return pace * static_cast<float>(100 - c.clogPct) / 100;
    };
    return {clogged(a, as >= bs ? as : slower), clogged(b, bs >= as ? bs : slower)};
}

} // namespace mal
