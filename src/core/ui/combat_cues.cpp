#include "core/ui/combat_cues.h"

#include <cstring>

#include "core/content/registry.h"
#include "core/is_index.h"
#include "core/ui/combat_frame.h"
#include "generated/assets.h"

namespace mal {

namespace {

// What a Metamorphic pet's wildcard last ROLLED, or null when its last cast was no wildcard. This
// is what the camouflage asks, or anyone casting a move its rival also knows would change colour.
const MoveDef* borrowedMove(const Combatant& c) {
    return isIndex(c.lastMoveIdx, static_cast<int>(c.wildPools.size()))
               ? c.wildPools[c.lastMoveIdx].lastRolled : nullptr;
}

// The move last cast, from either kind of slot.
const MoveDef* castMove(const Combatant& c) {
    if (const MoveDef* rolled = borrowedMove(c)) return rolled;
    return isIndex(c.lastMoveIdx, static_cast<int>(c.moves.size())) ? c.moves[c.lastMoveIdx]
                                                                    : nullptr;
}

// Null for one with no creature behind it: a wild, a boss, the dummy.
const char* fighterLine(const Combatant& c) {
    return c.creature ? c.creature->line : nullptr;
}

// By id, since a fighter built from a spec need not share pointers with one built from a loadout.
bool kitHolds(const Combatant& c, const MoveDef* m) {
    for (const MoveDef* r : c.moves)
        if (r && std::strcmp(r->id, m->id) == 0) return true;
    return false;
}

bool ofLine(const MoveDef* m, const char* line) {
    return m->line && line && std::strcmp(m->line, line) == 0;
}

// A channelling fighter's silhouette CLIMBS toward white and drops back. A hit does the opposite,
// so the two do not read alike.
constexpr int kWindupFlashPeriod = 8;
uint8_t windupFlashAmt(bool channeling, int animBeat) {
    if (!channeling) return 0;
    const int t = animBeat % kWindupFlashPeriod;
    return static_cast<uint8_t>(180 * (t + 1) / kWindupFlashPeriod);
}

// On every STRIKE, landed or absorbed, the attacker steps in and its target steps back as far, so
// the gap between them holds. The local seat is on the left, so both go the same way.
constexpr int kAttackHop = 12;
int attackHopPx(int hopBeat, int dir) {
    if (hopBeat < 0 || hopBeat >= kAttackHopPeriod) return 0;
    return dir * kAttackHop * (kAttackHopPeriod - hopBeat) / kAttackHopPeriod;
}

// A hit flashes its target white, and a heavy one shoves it back as far again as the hop. How much
// of that a seat has room for is heldOnStage's to say.
constexpr int kImpactNudge = kAttackHop;

static_assert(kAttackHop + kImpactNudge <= kCombatMaxMotionPx,
              "kCombatMaxMotionPx is what the gates widen their sampling windows by, so "
              "it has to cover a fighter lunging and being hit on the same beat");

int impactNudgePx(int hitBeat, int dir) {   // dir: -1 (shove left) / +1 (shove right)
    if (hitBeat < 0 || hitBeat >= kImpactPeriod) return 0;
    return dir * kImpactNudge * (kImpactPeriod - hitBeat) / kImpactPeriod;
}
uint8_t impactFlashAmt(int hitBeat) {
    if (hitBeat < 0 || hitBeat >= kImpactPeriod) return 0;
    return static_cast<uint8_t>(200 * (kImpactPeriod - hitBeat) / kImpactPeriod);
}

// One ordinary turn, so it is gone before the next blow, or cut short by a faster one.
constexpr int kDamagePopPeriod = 6;
constexpr int kDamagePopRise = 10;         // active px it climbs over that window

}  // namespace

int damagePopRise(int hitBeat) {
    if (hitBeat < 0 || hitBeat >= kDamagePopPeriod) return -1;
    return kDamagePopRise * hitBeat / (kDamagePopPeriod - 1);
}

CamoTarget camoTarget(const Combatant& c, const Combatant& rival) {
    const MoveDef* m = borrowedMove(c);
    if (!m) return {};
    if (kitHolds(rival, m) || ofLine(m, fighterLine(rival)))
        return {CamoTarget::Source::Rival, nullptr};
    if (m->line && !ofLine(m, fighterLine(c))) return {CamoTarget::Source::Line, m->line};
    return {};
}

StrikeMark strikeMark(const ContentRegistry& reg, const Combatant& actor, int strikeSeq) {
    const MoveDef* m = castMove(actor);
    const SpriteData* sheet = m && m->line ? reg.derivedSprite("UI_STRIKE_", m->line) : nullptr;
    if (!sheet) sheet = &ASSET_UI_STRIKE_COMMON;
    return {sheet, strikeSeq % sheet->frames};
}

bool heavyHit(const Combatant& target, int damage) {
    return target.maxHealth > 0 &&
           damage * 100 >= kHeavyHitPctOfMax * target.maxHealth;
}

bool hurtPoseEarned(const Combatant& target, int damage) {
    return target.lockedTurnsLeft > 0 || heavyHit(target, damage);
}

const AnimClip* fightPose(const Combatant& c, FighterAct act, const SpriteData* sprite) {
    if (!c.creature) {
        // One frame each, held.
        static constexpr AnimClip kWildIdle{"idle", 0, 1, 1};
        static constexpr AnimClip kWildAttack{"attack", 1, 1, 1};
        if (!sprite || sprite->rows < 2) return nullptr;
        return act == FighterAct::Swing ? &kWildAttack : &kWildIdle;
    }
    const char* authored = act == FighterAct::Flinch  ? "hurt"
                           : act == FighterAct::Swing ? "attack"
                                                      : "idle";
    const AnimClip* pose = c.creature->clip(authored);
    return pose ? pose : c.creature->clip("idle");
}

namespace {

SeatCues seatCues(const CombatFrame& f, StageSeat seat) {
    const Combat& combat = f.combat;
    const int beat = f.v.hitBeat;
    const Combatant& c = f.at(seat);
    SeatCues cues;
    const int taken = f.damageTo(seat);
    if (taken > 0) cues.hitBeat = beat;
    // A worm whose copies took the hit gets the number and does not flinch.
    const int felt = f.target() == seat && combat.lastSwarmed() ? 0 : taken;
    cues.windup = windupFlashAmt(c.channelMoveIdx >= 0, f.v.animBeat);
    cues.impact = impactFlashAmt(felt > 0 ? cues.hitBeat : -1);

    // As long as the hop, so the pose and the lunge are one motion.
    if (f.actor() == seat && combat.lastWasStrike() && beat < kAttackHopPeriod)
        cues.act = FighterAct::Swing;
    else if (cues.hitBeat >= 0 && cues.hitBeat < kImpactPeriod &&
             felt > 0 && hurtPoseEarned(c, felt))
        cues.act = FighterAct::Flinch;

    // The hop and the shove push the same way, outward, where there is least room.
    const int hop = attackHopPx(combat.lastWasStrike() ? beat : -1, strikeDir(f.actor()));
    const int outward = -strikeDir(seat);
    const int shoveBeat = heavyHit(c, felt) ? cues.hitBeat : -1;
    const SeatBand band = bandOf(f.stage, seat);
    cues.motion = heldOnStage(impactNudgePx(shoveBeat, outward) + hop, band.x, band.w, outward);

    const auto flares = [&](bool happened, bool onPlayer) {
        if (happened && (onPlayer != f.flip) == (seat == StageSeat::Local)) cues.workedUp = beat;
    };
    flares(combat.lastProvoked().happened, combat.lastProvoked().onPlayer);
    flares(combat.lastChimeraBorn().happened, combat.lastChimeraBorn().onPlayer);
    return cues;
}

}  // namespace

StageCues stageCues(const CombatFrame& f) {
    const CombatOutro& outro = f.v.outro;
    return {seatCues(f, StageSeat::Local), seatCues(f, StageSeat::Rival),
            absorbPhase(outro.beat, kAbsorbLeadBeats, kAbsorbBeats),
            outro.kind == CombatOutro::Kind::Absorb};
}

} // namespace mal
