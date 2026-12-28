#include "core/model/combatant.h"

#include <algorithm>

#include "core/model/level_curves.h"
#include "tunables.h"

namespace mal {

void Combatant::restoreFromBackup() {
    if (!itemShield) return;
    itemShield = false;
    // Half of max, ADDED to where the pet ended up rather than restored TO a fixed level.
    // A pet buried deeper stays down, and the drive is spent either way, which is the
    // difference the two BackupUse states record.
    health += maxHealth / 2;
    backupUse = health > 0 ? BackupUse::Restored : BackupUse::Overwhelmed;
}

int attackPowerRank(const std::vector<const MoveDef*>& moves, int moveIdx) {
    if (moveIdx < 0 || moveIdx >= kMaxMoveSlots ||
        moveIdx >= static_cast<int>(moves.size()))
        return 0;
    if (moves[moveIdx]->kind != MoveDef::Kind::Attack) return 0;
    // Collect the DISTINCT Attack powers, sort ascending, and report where this move's
    // power lands. Ties share a rank, so a kit with one attack tier is rank 1 throughout.
    int distinctPowers[kMaxMoveSlots];
    int distinctCount = 0;
    for (const MoveDef* cm : moves) {
        if (cm->kind != MoveDef::Kind::Attack) continue;
        bool seen = false;
        for (int k = 0; k < distinctCount; ++k)
            if (distinctPowers[k] == cm->power) { seen = true; break; }
        if (!seen && distinctCount < kMaxMoveSlots) distinctPowers[distinctCount++] = cm->power;
    }
    for (int a = 1; a < distinctCount; ++a) {          // small insertion sort, ascending
        const int key = distinctPowers[a];
        int b = a - 1;
        while (b >= 0 && distinctPowers[b] > key) {
            distinctPowers[b + 1] = distinctPowers[b];
            --b;
        }
        distinctPowers[b + 1] = key;
    }
    for (int k = 0; k < distinctCount; ++k)
        if (distinctPowers[k] == moves[moveIdx]->power) return k + 1;
    return 0;
}

// The frenzy lean (Phishing): contract in combatant.h. 0 unless a shield has been pooled
// past max Health, which is also the guard keeping this path from drawing rng() in a
// fight without the track.
int phishFrenzyLeanPct(const Combatant& c) {
    if (c.phishShieldPeak <= c.maxHealth || c.maxHealth <= 0) return 0;
    const int span = c.maxHealth * (kPhishFrenzyLeanFullMult - 1);
    if (span <= 0) return kPhishFrenzyLeanMaxPct;
    const int pct = (c.phishShieldPeak - c.maxHealth) * 100 / span;
    return pct > kPhishFrenzyLeanMaxPct ? kPhishFrenzyLeanMaxPct : pct;
}

int ledgerGrudgePct(const Combatant& c) {
    if (c.ransomPool <= 0) return 0;
    const int base = kMaxHealthByStage[stageIndex(c.stage)];
    if (base <= 0) return 0;
    const int pct = c.ransomPool * kLedgerGrudgeFullPct / base;
    return pct > kLedgerGrudgeMaxPct ? kLedgerGrudgeMaxPct : pct;
}

int phishPoolSiphonBonusPct(const Combatant& c) {
    if (c.shieldHp <= 0) return 0;
    // Against the STAGE body, not this pet's levelled maxHealth: earned max-Health points
    // would inflate the denominator while the pool only tracks Defence, so a Health-steered
    // pet would get worse at its own line's mechanic.
    const int base = kMaxHealthByStage[stageIndex(c.stage)];
    if (base <= 0) return 0;
    // Phishing Rod (mod) scales the siphon itself, because the cap is almost never
    // reached.
    int pct = c.shieldHp * kPhishPoolSiphonFullPct / base;
    pct = pct * (100 + c.mods.mag(ModEffect::StealAmplifyPct)) / 100;
    return pct > kPhishPoolSiphonMaxPct ? kPhishPoolSiphonMaxPct : pct;
}

int stunLandPct(const Combatant& c) {
    const int rating = c.lockResist * kLockResistRatingPerPoint + c.stunResistRating;
    if (rating <= 0) return 100;
    // The curve never reaches zero; the clamp only stops rounding from getting there.
    const int pct = defendedDamage(100, rating);
    return pct < 1 ? 1 : pct;
}

int healthPct(const Combatant& c) {
    if (c.maxHealth <= 0 || c.health <= 0) return 0;
    return std::max(1, c.health * 100 / c.maxHealth);
}

int healthBody(const Combatant& c) {
    return c.bodyHealth > 0 ? c.bodyHealth : c.maxHealth;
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

} // namespace mal
