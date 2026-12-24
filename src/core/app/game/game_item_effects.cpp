// What an item does to the pet: the applier behind every ItemEffect::Kind. Every magnitude
// comes off the item row (defs.h); none live in tunables.
#include "core/app/game.h"

#include <algorithm>
#include <cstdio>

#include "tunables.h"

namespace mal {

void Game::applyItemEffects(const ItemDef& d) {
    // Hunger and Happiness accumulate into ONE PetModel::feed, so a food's fill lands as a
    // single beat; the rest apply in place.
    int hunger = 0, happy = 0;
    for (const ItemEffect& e : d.effects) {
        switch (e.kind) {
            case ItemEffect::Kind::Hunger:
                hunger += e.magnitude;
                break;
            case ItemEffect::Kind::HungerStacking:
                // Polltatoes: the run counts THIS bite too, so eating one alone still
                // fills magnitude. The next Hunger decay ends it (tickHungerAndAwardXp).
                hunger += e.magnitude * ++player_.pet.armed.stackingFoodRun;
                break;
            case ItemEffect::Kind::Happy:
                happy += e.magnitude;
                break;
            default:
                applyEffect(e);
        }
    }
    if (hunger != 0 || happy != 0) player_.pet.model.feed(hunger, happy);
}

void Game::applyEffect(const ItemEffect& e) {
    switch (e.kind) {
        // Summed over the whole row by applyItemEffects.
        case ItemEffect::Kind::None:
        case ItemEffect::Kind::Hunger:
        case ItemEffect::Kind::HungerStacking:
        case ItemEffect::Kind::Happy:
            break;
        case ItemEffect::Kind::Frag:
            player_.pet.model.setFragmentation(player_.pet.model.fragmentation() + e.magnitude);
            break;
        case ItemEffect::Kind::HappyToward50:
            // The "empty feeling" numbs a too-happy pet as much as it lifts a miserable
            // one, unlike the flat Happy add.
            player_.pet.model.pullHappiness(50, e.magnitude);
            break;
        case ItemEffect::Kind::RemoveCareMistakeOnce:
            // Yubi-Cookie: once per pet.
            if (!player_.pet.grants.yubiSpent) player_.pet.model.addCareMistake(-e.magnitude);
            player_.pet.grants.yubiSpent = true;
            break;
        case ItemEffect::Kind::ClearMistakeShieldOnce:
            // Restore Point: arm the next-mistake shield, once per pet.
            if (!player_.pet.grants.shieldSpent) player_.pet.grants.shieldActive = true;
            player_.pet.grants.shieldSpent = true;
            break;
        case ItemEffect::Kind::ForceTrojanDivert:
        case ItemEffect::Kind::ForceEvolveBranchGood:
        case ItemEffect::Kind::ForceEvolveBranchBad:
        case ItemEffect::Kind::ArmEvolveSoak:
        case ItemEffect::Kind::ArmEvolveSoakLate:
        case ItemEffect::Kind::ArmEvolveHold:
        case ItemEffect::Kind::ClearUsbPort:
            plugIntoUsbPort(e);
            break;
        case ItemEffect::Kind::ArmCombatShieldBuff:
            // Backup Drive: magnitude MINUTES from now (buildPlayerCombatant reads the
            // deadline).
            player_.pet.armed.backupShield = Deadline::in(
                lifetimeUptimeMs(), static_cast<uint32_t>(e.magnitude) * 60u * 1000u);
            break;
        case ItemEffect::Kind::BandwidthRegenBonusMin:
            grantForLife(player_.pet.upgrades.bandwidthRegenMin, e.magnitude,
                         {"BW REGEN", "-%dMIN"});
            break;
        case ItemEffect::Kind::XpRateBonusPct:
            grantForLife(player_.pet.upgrades.xpRatePct, e.magnitude, {"XP RATE", "+%d%%"});
            break;
        case ItemEffect::Kind::StatPointPower:
        case ItemEffect::Kind::StatPointDefense:
        case ItemEffect::Kind::StatPointSpeed:
        case ItemEffect::Kind::StatPointHealth: {
            // An off-level point. It lands outside player_.pet.statPoints on purpose: the level
            // stays equal to the sum of EARNED points, which is the invariant Rollback
            // sheds against, so nothing here can ever be rolled back off the pet.
            const int stat = statPointEffectIndex(e.kind);
            grantForLife(player_.pet.upgrades.statBonus[stat], e.magnitude,
                         {levelStatWord(stat), "+%d"});
            break;
        }
        case ItemEffect::Kind::Bandwidth:
            // Capped at the ceiling the rig has bought: overfilling would give shielded
            // fights the operator has not paid for.
            bandwidth_.add(e.magnitude, bandwidthMax());
            break;
        case ItemEffect::Kind::ArmDeepWebDepthMultiplier:
        case ItemEffect::Kind::SetDeepWebStartDepth:
        case ItemEffect::Kind::SetDeepWebStartDepthToBest:
        case ItemEffect::Kind::DiveStartBonusPct:
        case ItemEffect::Kind::DiveStepBonusPct:
            armDive(e);
            break;
        case ItemEffect::Kind::ClearReplicationGhost:
            // Unlinkguine: cut the phantom process off from the pet it copied. The
            // achievement marks curing one, so eating it as ordinary food unlocks nothing.
            if (!player_.pet.model.hasGhost()) break;
            player_.pet.model.setGhost(false);
            log_.push(LogEventType::ItemUsed, "GHOST CLEARED");
            unlockAchievement(ach::kAirGapped);
            break;
        case ItemEffect::Kind::CutIncubationMin:
            player_.pet.cutIncubation(static_cast<uint32_t>(e.magnitude) * 60u * 1000u);
            break;
    }
}

// The USB family (UsbPatch). The gate has already refused every device but the Eject while
// a locking one is in, so nothing here overwrites a soak or a hold.
void Game::plugIntoUsbPort(const ItemEffect& e) {
    switch (e.kind) {
        case ItemEffect::Kind::ForceTrojanDivert:
            // Ambig-USB: spent at the next Process->Script evolution (fireEvolution).
            player_.pet.armed.trojanDivert = true;
            break;
        // One slot, so the last branch device plugged in is the one that fires
        // (completeEvolution).
        case ItemEffect::Kind::ForceEvolveBranchGood:
            player_.pet.usb.branch = BranchOverride::Good;
            break;
        case ItemEffect::Kind::ForceEvolveBranchBad:
            player_.pet.usb.branch = BranchOverride::Bad;
            break;
        // Which of the two soaks it is decides only WHERE it may go in (usbPortGate); the
        // doubled Script clock comes from the pet's stage. Floored at 1 the way the codec
        // floors it: the factor multiplies a clock AND an XP award, so a row authored at 0
        // would stall a pet.
        case ItemEffect::Kind::ArmEvolveSoak:
        case ItemEffect::Kind::ArmEvolveSoakLate:
            player_.pet.usb.soakFactor = std::max(1, e.magnitude);
            break;
        case ItemEffect::Kind::ArmEvolveHold:
            // Halt-USB: no evolution consumes it, because none arrives while it is in.
            player_.pet.usb.hold = true;
            break;
        case ItemEffect::Kind::ClearUsbPort:
            clearUsbPort();
            log_.push(LogEventType::ItemUsed, "USB PORT CLEARED");
            break;
        default:
            break;
    }
}

// What waits for a dive, or lands on the one in progress (diveArming). An arming overwrites
// the one before it and clears the pay bonus that rode with it; the row's own bonus, if it
// has one, is the effect after.
void Game::armDive(const ItemEffect& e) {
    switch (e.kind) {
        case ItemEffect::Kind::ArmDeepWebDepthMultiplier:
            diveArming() = {e.magnitude, /*stepBonusPct=*/0};
            break;
        case ItemEffect::Kind::DiveStepBonusPct:
            diveArming().stepBonusPct = e.magnitude;
            break;
        case ItemEffect::Kind::SetDeepWebStartDepth:
            player_.pet.armed.armStartDepth(e.magnitude);
            break;
        case ItemEffect::Kind::SetDeepWebStartDepthToBest:
            // Resolved as the dive starts, so a record improved before then counts.
            player_.pet.armed.armStartDepth(PetArmed::kStartDepthUseBest);
            break;
        case ItemEffect::Kind::DiveStartBonusPct:
            player_.pet.armed.pendingDiveStartBonusPct = e.magnitude;
            break;
        default:
            break;
    }
}

// An Epic dish's permanent grant: the first helping is the upgrade, and every one after it
// is just the food. The way to have it twice is to raise a second pet.
void Game::grantForLife(int& upgrade, int magnitude, const LifetimeGrantWords& words) {
    if (upgrade != 0) return;
    upgrade = magnitude;
    // The ordinary "FED <dish>" line says a plate was eaten and nothing more, and a
    // once-per-pet upgrade is the one thing a bite can do that the operator will want to
    // be able to find again.
    char value[12];
    std::snprintf(value, sizeof(value), words.valueFmt, magnitude);
    char buf[28];
    std::snprintf(buf, sizeof(buf), "%s %s FOR LIFE", words.what, value);
    log_.push(LogEventType::ItemUsed, buf);
}

}  // namespace mal
