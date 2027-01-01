#include "core/model/mod_state.h"

#include <algorithm>

#include "core/content/content_passives.h"

namespace mal {

namespace {

// How the copies of each ModEffect that keeps per-fight state combine. A kind that is not here
// keeps none: a stat kind lands on the Combatant when it is built, and the Game reads a
// post-battle kind off ModDef.
//
// Mostly the BEST copy wins (LowestMag for a cap, HighestMag for a cut), so a second never loosens
// the first, and its mag2 comes with it, since a threshold belongs with its payload. A bonus to a
// roll or a count Sums, and one to a percent roll stops at 100.
constexpr ModRule kModRules[] = {
    {ModEffect::RaidMirror,           ModCombine::Arm,         0,   true},
    {ModEffect::Thorns,               ModCombine::Sum,         0,   false},
    {ModEffect::DeathBlast,           ModCombine::Sum,         0,   true},
    {ModEffect::MaxHitCapPct,         ModCombine::LowestMag,   0,   false},
    {ModEffect::LoadBalance,          ModCombine::LowestMag,   0,   false},
    {ModEffect::WatchdogClamp,        ModCombine::LowestMag,   0,   false},
    {ModEffect::FaradayCut,           ModCombine::HighestMag,  100, false},
    // Not summed: two could out-heal the damage a fight deals, and then nobody can end it.
    {ModEffect::RegenPerTurn,         ModCombine::HighestMag,  0,   false},
    // Not summed: a defender must always have something to spend points against.
    {ModEffect::ArmorPiercePct,       ModCombine::HighestMag,  0,   false},
    {ModEffect::FirstStrikeRankMult,  ModCombine::Arm,         0,   true},
    {ModEffect::FirstHitCutPct,       ModCombine::HighestMag,  0,   true},
    {ModEffect::LowHealthPowerPct,    ModCombine::HighestMag,  0,   false},
    // Race Condition's chance and payout have no better pair, so the last slot walked has it.
    {ModEffect::GambleBattlePowerPct, ModCombine::Replace,     0,   false},
    // Tripwire's threshold is its mag2, so the widest window wins.
    {ModEffect::ConditionalThorns,    ModCombine::HighestMag2, 0,   false},
    {ModEffect::ScrambleWard,         ModCombine::HighestMag,  0,   false},
    {ModEffect::StealGuardPct,        ModCombine::HighestMag,  100, false},
    {ModEffect::StealAmplifyPct,      ModCombine::Sum,         0,   false},
    // Not summed: two would leave one trap to open it.
    {ModEffect::BackdoorFoothold,     ModCombine::HighestMag,  kBackdoorMarks - 1, false},
    {ModEffect::PolymorphEffectPct,   ModCombine::Sum,         0,   false},
    // Two magnitudes, standing and while a ransom is held, and Sum only adds the first.
    {ModEffect::ExtortionLedger,       ModCombine::HighestMag,  0,   false},
    {ModEffect::ReplicaWorthPct,      ModCombine::Sum,         0,   false},
    {ModEffect::OpeningTraps,         ModCombine::HighestMag,  0,   false},
    {ModEffect::DeeperStrips,         ModCombine::HighestMag,  0,   false},
    {ModEffect::CopyThorns,           ModCombine::HighestMag,  0,   false},
    {ModEffect::OpeningCopies,        ModCombine::HighestMag,  0,   false},
    {ModEffect::MoreLockedTricks,     ModCombine::HighestMag,  kLockedTricksMax - 1, false},
    {ModEffect::FirstHookTrust,       ModCombine::HighestMag,  0,   true},
    {ModEffect::RegrownTrust,         ModCombine::HighestMag,  0,   false},
    {ModEffect::BubbleNoSpill,        ModCombine::HighestMag,  0,   false},
    {ModEffect::HandoverMaxHealthPct, ModCombine::HighestMag,  0,   false},
    {ModEffect::OpeningLessons,       ModCombine::HighestMag,  0,   false},
};

}  // namespace

const ModRule* modRule(ModEffect kind) {
    for (const ModRule& r : kModRules)
        if (r.kind == kind) return &r;
    return nullptr;
}

ModState* ModStateSet::find(ModEffect kind) {
    for (int i = 0; i < n_; ++i)
        if (e_[i].kind == kind) return &e_[i];
    return nullptr;
}

const ModState* ModStateSet::find(ModEffect kind) const {
    for (int i = 0; i < n_; ++i)
        if (e_[i].kind == kind) return &e_[i];
    return nullptr;
}

int ModStateSet::mag(ModEffect kind) const {
    const ModState* s = find(kind);
    return s ? s->mag : 0;
}

int ModStateSet::mag2(ModEffect kind) const {
    const ModState* s = find(kind);
    return s ? s->mag2 : 0;
}

bool ModStateSet::armed(ModEffect kind) const {
    const ModState* s = find(kind);
    return s && s->pending > 0;
}

bool ModStateSet::spend(ModEffect kind) {
    ModState* s = find(kind);
    if (!s || s->pending <= 0) return false;
    --s->pending;
    return true;
}

ModState* ModStateSet::slot(ModEffect kind) {
    if (ModState* s = find(kind)) return s;
    if (n_ >= kCap) return nullptr;
    ModState* s = &e_[n_++];
    s->kind = kind;
    const ModRule* r = modRule(kind);
    if (r && r->oneShot) s->pending = 1;   // a fresh one-shot arrives armed
    return s;
}

void ModStateSet::arm(ModEffect kind, int magnitude, int magnitude2) {
    if (ModState* s = slot(kind)) {
        s->mag = magnitude;
        s->mag2 = magnitude2;
    }
}

namespace {

// Whether a copy of a mod replaces the one already recorded. A comparison rule only ever
// records a winner, so a copy that loses (or declares nothing) leaves the set untouched: an
// absent entry reads as 0 at every hook.
bool replacesHeld(ModCombine rule, const ModState* held, int magnitude, int magnitude2) {
    switch (rule) {
        case ModCombine::HighestMag: return magnitude > 0 && (!held || magnitude > held->mag);
        case ModCombine::LowestMag: return magnitude > 0 && (!held || magnitude < held->mag);
        case ModCombine::HighestMag2:
            return magnitude2 > 0 && (!held || magnitude2 > held->mag2);
        case ModCombine::Replace: return true;
        case ModCombine::Arm:
        case ModCombine::Sum: break;   // these add to what is held
    }
    return false;
}

}  // namespace

void ModStateSet::apply(ModEffect kind, int magnitude, int magnitude2) {
    const ModRule* r = modRule(kind);
    if (!r) return;
    if (r->combine == ModCombine::Arm) {
        slot(kind);
        return;
    }
    if (r->combine == ModCombine::Sum) {
        if (ModState* s = slot(kind)) s->mag += magnitude;
    } else if (replacesHeld(r->combine, find(kind), magnitude, magnitude2)) {
        arm(kind, magnitude, magnitude2);
    }
    if (r->capMag > 0)
        if (ModState* s = find(kind)) s->mag = std::min(s->mag, r->capMag);
}

}  // namespace mal
