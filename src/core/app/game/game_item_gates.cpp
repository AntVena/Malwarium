// Whether an item can be used right now, and if not, the words that say why. Every gate
// answers with the refusal the detail page prints, or nullptr when it has none.
#include "core/app/game.h"

#include "core/content/content_themes.h"   // themeForChip
#include "tunables.h"

namespace mal {

const char* Game::itemGate(const ItemDef& d, ItemUseFrom from) const {
    if (player_.bag.count(d.id) <= 0) return "- NONE LEFT -";
    // An egg takes tools alone, and each of those still has its own gate below.
    if (player_.pet.inEggPhase() && d.type != ItemDef::Type::Quest) return "USABLE AFTER HATCH";
    if (const char* why = elsewhereGate(d)) return why;
    if (const char* why = usbPortGate(d)) return why;
    if (const char* why = inertGate(d)) return why;
    if (from == ItemUseFrom::Lockout)
        return itemResolvesLockout(d) ? nullptr : "- WONT RESOLVE LOCKOUT -";
    switch (d.context) {
        case ItemDef::Context::Anytime:      return nullptr;
        case ItemDef::Context::LockoutOnly:  return "USABLE IN LOCKOUT ONLY";
        case ItemDef::Context::PreEncounter: return "USABLE BEFORE ENCOUNTER";
    }
    return "- UNUSABLE HERE -";
}

// A row whose Use belongs to another screen says where to take it, and one that hands off
// to a flow with nothing to work on says so instead of opening it blank.
const char* Game::elsewhereGate(const ItemDef& d) const {
    if (d.walkWarp != ItemDef::WalkWarp::None) return "USE ON THE WALK";
    // Holding a chip once unlocks its theme for good (content_themes.h).
    if (themeForChip(d.id)) return "SET IN CFG > THEME";
    switch (d.use) {
        case ItemDef::Use::Consume: return nullptr;
        // A pet has a point to take back for every level it has.
        case ItemDef::Use::Rollback:
            return player_.pet.level > 0 ? nullptr : "NO LEVELS TO ROLL";
        case ItemDef::Use::Repartition:
            return player_.pet.level > 0 ? nullptr : "NO POINTS TO MOVE";
        case ItemDef::Use::DecryptEgg:
            return player_.pet.inEggPhase() ? nullptr : "USABLE ON EGG ONLY";
        case ItemDef::Use::GuaranteeDefrag: return "USE IN MAINT DEFRAG";
        case ItemDef::Use::OpenContainer:  return "OPEN IN VAULT (A+C)";
        case ItemDef::Use::PlayCryptogram: return "CASH IN AT VAULT (A+C)";
    }
    return nullptr;
}

const char* Game::usbPortGate(const ItemDef& d) const {
    // A soak or a hold fills the port until the boundary, and only an Eject-USB clears it: a port
    // nothing could empty would be a trap. Asked before inertGate, so the refusal names the port.
    if (player_.pet.usb.locked() && itemIsUsb(d) && !itemEjectsUsbPort(d)) return "USB PORT IN USE";
    // A soak stretches an evolution clock, which an egg and a Daemon do not have.
    if (itemEvolveSoakFactor(d) <= 0) return nullptr;
    const bool late = itemSoakReachesScript(d);
    if (player_.pet.hatched()) {
        const Stage stage = player_.pet.creature->stage;
        if (stage == Stage::Process || (late && stage == Stage::Script)) return nullptr;
    }
    return late ? "PROCESS OR SCRIPT ONLY" : "PROCESS STAGE ONLY";
}

const char* Game::inertGate(const ItemDef& d) const {
    for (const ItemEffect& e : d.effects)
        if (const char* why = effectRefusal(e)) return why;
    return nullptr;
}

const char* Game::effectRefusal(const ItemEffect& e) const {
    const auto unless = [](bool held, const char* refusal) { return held ? refusal : nullptr; };
    switch (e.kind) {
        case ItemEffect::Kind::None:
        // Food always lands. A full pet wastes some, and a dish whose once-a-life grant is spent
        // still feeds: that it is spent is a readout (lifetimeGrantSpent).
        case ItemEffect::Kind::Hunger:
        case ItemEffect::Kind::HungerStacking:
        case ItemEffect::Kind::Happy:
        case ItemEffect::Kind::HappyToward50:
        case ItemEffect::Kind::Frag:
        case ItemEffect::Kind::Bandwidth:
        case ItemEffect::Kind::BandwidthRegenBonusMin:
        case ItemEffect::Kind::StatPointPower:
        case ItemEffect::Kind::StatPointDefense:
        case ItemEffect::Kind::StatPointSpeed:
        case ItemEffect::Kind::StatPointHealth:
        case ItemEffect::Kind::XpRateBonusPct:
        case ItemEffect::Kind::RemoveCareMistakeOnce:
        case ItemEffect::Kind::ClearReplicationGhost:
        // The locking devices: usbPortGate has already refused them over a locked port.
        case ItemEffect::Kind::ArmEvolveSoak:
        case ItemEffect::Kind::ArmEvolveSoakLate:
        case ItemEffect::Kind::ArmEvolveHold:
            return nullptr;
        case ItemEffect::Kind::ClearMistakeShieldOnce:
            return unless(player_.pet.grants.restorePoint != RestorePoint::Unused,
                          "ALREADY SPENT THIS LIFE");
        case ItemEffect::Kind::ForceTrojanDivert:
            return unless(player_.pet.armed.trojanDivert, "DIVERT ALREADY ARMED");
        // One slot for both, and the last device in wins. Arming what the care record says today
        // is still worth something, since the record can change.
        case ItemEffect::Kind::ForceEvolveBranchGood:
            return unless(player_.pet.usb.branch == BranchOverride::Good, "GOOD BRANCH ARMED");
        case ItemEffect::Kind::ForceEvolveBranchBad:
            return unless(player_.pet.usb.branch == BranchOverride::Bad, "BAD BRANCH ARMED");
        case ItemEffect::Kind::ClearUsbPort:
            return unless(!player_.pet.usbPortOccupied(), "USB PORT EMPTY");
        case ItemEffect::Kind::ArmCombatShieldBuff:
            return unless(backupShieldArmed(), "SHIELD ALREADY ARMED");
        // The later one replaces the earlier, so a weaker one would be a loss.
        case ItemEffect::Kind::ArmDepthMultiplier:
            return unless(e.magnitude <= depthArming(e.zone).depthMultiplier, "STRONGER ONE ARMED");
        // Against armedStartDepth, since the raw field is negative for "the best depth".
        case ItemEffect::Kind::SetStartDepth:
            return unless(e.magnitude <= armedStartDepth(e.zone), "DEEPER START ARMED");
        case ItemEffect::Kind::SetStartDepthToBest:
            return unless(player_.pet.bestDepth[e.zone] <= armedStartDepth(e.zone),
                          "DEEPER START ARMED");
        // The pay bonus rides on the arming beside it, which already answers.
        case ItemEffect::Kind::StartDepthPayPct:
        case ItemEffect::Kind::DepthStepPayPct:
            return nullptr;
        // Inside the reveal window the clock is at the floor a cut stops at.
        case ItemEffect::Kind::CutIncubationMin:
            return unless(!player_.pet.inEggPhase() ||
                player_.pet.bootHatchRemainMs <= kHatchRevealMs,
                          "SHELL ALREADY CRACKING");
    }
    return nullptr;
}

}  // namespace mal
