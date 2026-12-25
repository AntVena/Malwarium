#include "core/ui/combat_cues.h"

#include <cstring>

#include "core/content/registry.h"
#include "core/ui/combat_frame.h"
#include "generated/assets.h"

namespace mal {

namespace {

// The move a combatant actually cast last, following a wildcard slot through to what it
// ROLLED: a metamorphic row is a pool, so the slot's own MoveDef says nothing about
// which line the cast came from and `lastRolled` is the only thing that does.
const MoveDef* castMove(const Combatant& c) {
    if (c.lastMoveIdx < 0) return nullptr;
    if (c.lastMoveIdx < static_cast<int>(c.wildPools.size()))
        return c.wildPools[c.lastMoveIdx].lastRolled;
    return nullptr;
}

// The row this fighter actually cast, whichever kind of slot it came out of: a wildcard
// answers with what it ROLLED, every other slot answers with itself.
//
// Deliberately NOT castMove above, which stays wildcard-only. That one feeds FX_CAMO,
// which asks whether a cast was BORROWED: widen it and an ordinary fighter casting a
// move its opponent happens to carry would start wearing that opponent's colours.
const MoveDef* castRow(const Combatant& c) {
    if (c.lastMoveIdx < 0) return nullptr;
    if (c.lastMoveIdx < static_cast<int>(c.wildPools.size()) &&
        c.wildPools[c.lastMoveIdx].lastRolled)
        return c.wildPools[c.lastMoveIdx].lastRolled;
    if (c.lastMoveIdx < static_cast<int>(c.moves.size())) return c.moves[c.lastMoveIdx];
    return nullptr;
}

// The line a combatant belongs to, or null for one built from a sprite-named spec rather
// than from a creature: a malbeast, a boss, the dummy. That null is the case the kit
// match below exists for.
const char* fighterLine(const Combatant& c) {
    return c.creature ? c.creature->line : nullptr;
}

// Is `m` a row this fighter is carrying? By ID rather than by pointer: both sides resolve
// their rows out of the same registry today, but a combatant built from a spec rather than
// from a loadout is free not to, and colours that only appear on one build path are worse
// than none.
bool kitHolds(const Combatant& c, const MoveDef* m) {
    for (const MoveDef* r : c.moves)
        if (r && r->id && m->id && std::strcmp(r->id, m->id) == 0) return true;
    return false;
}

// Wind-up cue: a channelling combatant's silhouette CHARGES toward warn-bright over
// kWindupFlashPeriod anim-ticks and drops back, repeating for the wind-up's length. The
// ramp CLIMBS, where an impact (impactFlashAmt) snaps to its peak and fades: a wind-up
// that decayed would read as a hit landing on the charging fighter. Pairs with
// drawWindupMark's countdown, the countable half that survives grayscale.
constexpr int kWindupFlashPeriod = 8;
uint8_t windupFlashAmt(bool channeling, int animBeat) {
    if (!channeling) return 0;
    const int t = animBeat % kWindupFlashPeriod;
    return static_cast<uint8_t>(180 * (t + 1) / kWindupFlashPeriod);
}

// Attack "hop" cue: the combatant that just acted steps a couple of active-px TOWARD its
// target and the target the same distance AWAY, decaying over kAttackHopPeriod anim-ticks.
// Unlike the impact punch below it fires on every resolved STRIKE (combat.h lastWasStrike),
// so a fully shielded swing still reads as "who just attacked" while a defend, an item or a
// ransom bill moves nobody. The local seat sits left of the rival seat, so "attacker
// forward" and "target away" point the same screen direction on a given turn and one
// dir/beat pair drives both sprites.
//
// How far the swinging fighter steps in. Big enough to read as a lunge rather than a
// shuffle, and it is the lane that makes that affordable: the stage is framed at 1/1
// and the gap between two fighters is most of the canvas, so the step has somewhere to
// go. The pair still never meets: the attacker comes forward by this and its target
// gives up the same distance in the same direction, so the gap between them holds and a
// heavy hit opens it by kImpactNudge on top.
constexpr int kAttackHop = 12;
int attackHopPx(int hopBeat, int dir) {
    if (hopBeat < 0 || hopBeat >= kAttackHopPeriod) return 0;
    return dir * kAttackHop * (kAttackHopPeriod - hopBeat) / kAttackHopPeriod;
}

// Impact "punch" cue (no new art/frames): the side that just took a hit flashes white,
// and a HEAVY one (heavyHit) also recoils a few active-px AWAY from its
// opponent, both decaying over kImpactPeriod anim-ticks. An "a hit just happened" tell
// that reads independently of the breathe-loop frame, so an accelerated feeding-frenzy
// streak still feels like a string of impacts rather than a silent, motionless damage
// number.
//
// How far a heavy hit shoves its target, at the beat it lands: one kAttackHop, so the blow
// reads as DOUBLING the step its target was already taking off the attacker's lunge rather
// than as a second motion with a size of its own.
//
// What the number buys is travel for a fighter that HAS the room: heldOnStage is what
// decides how much of it any given seat can actually spend.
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

// The damage popup's own window, in anim-ticks: one ordinary turn
// (kCombatBeatsPerTurn heartbeats at kCombatAnimMs each), so the number is still up when
// the fight asks what just happened and gone before the next blow lands. A feeding-frenzy
// streak that resolves faster simply cuts it short with the next hit, which is right:
// the newest number is the one being read.
constexpr int kDamagePopPeriod = 6;
constexpr int kDamagePopRise = 10;         // active px it climbs over that window

}  // namespace

int damagePopRise(int hitBeat) {
    if (hitBeat < 0 || hitBeat >= kDamagePopPeriod) return -1;
    return kDamagePopRise * hitBeat / (kDamagePopPeriod - 1);
}

// What this ranks and why it ranks that way are on the declaration.
// Game::tick is what asks it, once per anim tick.
CamoTarget camoTarget(const Combatant& c, const Combatant& rival) {
    const MoveDef* m = castMove(c);
    if (!m) return {};
    const char* rivalLine = fighterLine(rival);
    const bool theirs =
        kitHolds(rival, m) ||
        (rivalLine && m->line && std::strcmp(m->line, rivalLine) == 0);
    if (theirs) return {CamoTarget::Source::Rival, nullptr};
    const char* own = fighterLine(c);
    if (m->line && own && std::strcmp(m->line, own) != 0)
        return {CamoTarget::Source::Line, m->line};
    return {};
}

// What this answers and why it is answered off the MOVE are on the declaration.
StrikeMark strikeMark(const ContentRegistry& reg, const Combatant& actor, int strikeSeq) {
    const MoveDef* m = castRow(actor);
    const SpriteData* sheet = m && m->line ? reg.derivedSprite("UI_STRIKE_", m->line) : nullptr;
    if (!sheet) sheet = &ASSET_UI_STRIKE_COMMON;
    const int n = sheet->frames > 0 ? sheet->frames : 1;
    // Modulo the fight's swing count, so the pair walks however many frames the sheet
    // actually ships: a source drawn with one is simply never alternated.
    return {sheet, ((strikeSeq % n) + n) % n};
}

// The threshold, and why both body cues are measured against it, are on the declaration.
bool heavyHit(const Combatant& target, int damage) {
    return target.maxHealth > 0 &&
           damage * 100 >= kHeavyHitPctOfMax * target.maxHealth;
}

// Why the lock outranks the threshold for the POSE alone is on the declaration.
bool hurtPoseEarned(const Combatant& target, int damage) {
    return target.lockedTurnsLeft > 0 || heavyHit(target, damage);
}

// The fallbacks and their reasoning are on the declaration.
const AnimClip* fightPose(const Combatant& c, FighterAct act, const SpriteData* sprite) {
    if (!c.creature) {
        // A wild's two poses, read off its sheet's rows. One frame each and held: a wild
        // stands still and lunges, it does not breathe through its attack frame.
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
    // A landed, non-charge hit shoves its TARGET (not the actor) away from whoever just
    // hit it, so the recoil direction is fixed by the seat the target is in, not by who
    // attacked.
    const bool hitLanded = combat.lastDamage() > 0 && !combat.lastWasCharge();
    if (hitLanded && f.target() == seat) cues.hitBeat = beat;
    cues.windup = windupFlashAmt(c.channelMoveIdx >= 0, f.v.animBeat);
    cues.impact = impactFlashAmt(cues.hitBeat);

    // The flash and the damage popup fire for every landed hit; the pose and the knock-back
    // that carries it (heavyHit) are earned. The swing window is the hop's own, so an
    // authored attack clip runs exactly as long as the lunge that carries it: one motion,
    // not a pose that outlives its nudge.
    if (f.actor() == seat && combat.lastWasStrike() && beat >= 0 && beat < kAttackHopPeriod)
        cues.act = FighterAct::Swing;
    else if (cues.hitBeat >= 0 && cues.hitBeat < kImpactPeriod &&
             hurtPoseEarned(c, combat.lastDamage()))
        cues.act = FighterAct::Flinch;

    // Attacker-forward / target-back hop: any resolved STRIKE, landed or fully absorbed
    // (see attackHopPx above for why one dir/beat pair covers both sprites). It and the
    // recoil push the same way, and outward is the direction the stage has the least of
    // (heldOnStage, combat_stage.h).
    const int hop = attackHopPx(combat.lastWasStrike() ? beat : -1, strikeDir(f.actor()));
    const int outward = -strikeDir(seat);
    const int shoveBeat = heavyHit(c, combat.lastDamage()) ? cues.hitBeat : -1;
    const SeatBand band = bandOf(f.stage, seat);
    cues.motion = heldOnStage(impactNudgePx(shoveBeat, outward) + hop, band.x, band.w, outward);

    const Seizure& seizure = combat.lastSeizure();
    const StageSeat seizer = seizure.onPlayer != f.flip ? StageSeat::Local : StageSeat::Rival;
    if (seizure.happened && seizer == seat) cues.workedUp = beat;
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
