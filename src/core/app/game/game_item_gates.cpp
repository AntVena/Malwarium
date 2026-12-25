// Whether an item can be used right now, and if not, the words that say why. Every gate
// answers with the refusal the detail page prints, or nullptr when it has none.
#include "core/app/game.h"

#include "core/content/content_themes.h"   // themeForChip
#include "tunables.h"

namespace mal {

const char* Game::itemGate(const ItemDef& d, ItemUseFrom from) const {
    if (player_.bag.count(d.id) <= 0) return "- NONE LEFT -";
    // Boot-Sector egg: only quest items are usable (an egg can't be fed or buffed).
    // Quest items still fall through to their own context gate below.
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
    // Warp keys are spent only on the walk (the B warp picker), so a stray Use
    // from ITEMS cannot burn one.
    if (d.walkWarp != ItemDef::WalkWarp::None) return "USE ON THE WALK";
    // A palette chip is not spent to apply a theme, and applying one is not a thing done
    // to the pet: holding it EVER is the whole unlock (content_themes.h), and the set is
    // chosen on the CFG row this points at.
    if (themeForChip(d.id)) return "SET IN CFG > THEME";
    switch (d.use) {
        case ItemDef::Use::Consume: return nullptr;
        // A level-0 pet has no earned points, so the Rollback and Repartition pickers
        // would be empty: level equals the count of earned points.
        case ItemDef::Use::Rollback:
            return player_.pet.level > 0 ? nullptr : "NO LEVELS TO ROLL";
        case ItemDef::Use::Repartition:
            return player_.pet.level > 0 ? nullptr : "NO POINTS TO MOVE";
        // The Boot Accelerator only shortens an egg's incubation, so it does nothing once
        // hatched.
        case ItemDef::Use::DecryptEgg:
            return player_.pet.inEggPhase() ? nullptr : "USABLE ON EGG ONLY";
        // Spent only by a TOOL DEFRAG in MAINT (a guaranteed clean).
        case ItemDef::Use::GuaranteeDefrag: return "USE IN MAINT DEFRAG";
        // Caches open in the Hacker VAULT, never pet-side, and the Decryptogram is cashed
        // in there too: what it buys is a player-level unlock.
        case ItemDef::Use::OpenContainer:  return "OPEN IN VAULT (A+C)";
        case ItemDef::Use::PlayCryptogram: return "CASH IN AT VAULT (A+C)";
    }
    return nullptr;
}

const char* Game::usbPortGate(const ItemDef& d) const {
    // A LOCKING device (a soak, a hold) owns the boundary while it is in, so nothing else
    // in the family goes in beside it: no divert, branch override or second soak. The
    // Eject-USB is the one exception, because pulling that device is its job: a port that
    // could only be emptied by the boundary it was refusing to reach would be a trap
    // rather than a decision. Asked ahead of the inert gate so the refusal names the port
    // rather than the state of whatever was being plugged in.
    if (usbPortLocked() && itemIsUsb(d) && !itemEjectsUsbPort(d)) return "USB PORT IN USE";
    // A soak only goes in at a stage its own row reaches: PROCESS for both, plus SCRIPT
    // for the late one (itemSoakReachesScript). A Boot egg has no evolution clock to
    // stretch and a Daemon has no boundary left, so neither is ever a soak's stage.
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
        // A vitals lever always lands: feeding a full pet wastes some of the fill, but
        // that is the player's choice. So does everything a dish carries beside its fill,
        // a spent once-per-pet grant and Unlinkguine's cure included: the helping still
        // feeds the pet. That the grant is gone is a readout (lifetimeItemSpent).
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
            return unless(player_.pet.grants.shieldSpent, "ALREADY SPENT THIS LIFE");
        case ItemEffect::Kind::ForceTrojanDivert:
            return unless(player_.pet.armed.trojanDivert, "DIVERT ALREADY ARMED");
        // The branch-override pair shares ONE slot, so a second device pointing the way
        // the slot already points would buy nothing. Pointing it the other way always
        // does something (the most recently plugged-in device wins), and so does arming
        // it over a care record that agrees today, because the record can change and the
        // override cannot.
        case ItemEffect::Kind::ForceEvolveBranchGood:
            return unless(player_.pet.usb.branch == BranchOverride::Good, "GOOD BRANCH ARMED");
        case ItemEffect::Kind::ForceEvolveBranchBad:
            return unless(player_.pet.usb.branch == BranchOverride::Bad, "BAD BRANCH ARMED");
        case ItemEffect::Kind::ClearUsbPort:
            return unless(!usbPortOccupied(), "USB PORT EMPTY");
        // Re-arming only ever REPLACES the deadline, so a second one over a live shield
        // trades an item for nothing. The STAT BUFFS page carries the time remaining.
        case ItemEffect::Kind::ArmCombatShieldBuff:
            return unless(backupShieldArmed(), "SHIELD ALREADY ARMED");
        // These overwrite rather than stack, so a weaker one after a stronger one is a
        // downgrade paid for with an item.
        case ItemEffect::Kind::ArmDeepWebDepthMultiplier:
            return unless(e.magnitude <= diveArming().depthMultiplier, "STRONGER ONE ARMED");
        // Both bells are measured against the depth a dive would actually start at, and
        // not the raw armed field, where a Checkpoint is a negative SENTINEL that any
        // bell would seem to beat.
        case ItemEffect::Kind::SetDeepWebStartDepth:
            return unless(e.magnitude <= armedDeepWebStartDepth(), "DEEPER START ARMED");
        case ItemEffect::Kind::SetDeepWebStartDepthToBest:
            return unless(player_.pet.bestDepth[kDeepWebZone] <= armedDeepWebStartDepth(),
                          "DEEPER START ARMED");
        // The pay bonus rides on the arming beside it, which already answers.
        case ItemEffect::Kind::DiveStartBonusPct:
        case ItemEffect::Kind::DiveStepBonusPct:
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
