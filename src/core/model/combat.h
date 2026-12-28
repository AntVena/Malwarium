// combat.h: the shared autonomous combat engine.
//
// Battles run themselves: on its turn each combatant ROLLS one of its moves off
// its attack/defend lean (the lean IS the slot mix) and never repeats the same
// move twice in a row. The player acts through the meta layer: the loadout, the
// evolution-unlocked slots, the MODS passives, and ONE Exploit override per
// battle (A+C) that commands the next move and may break the no-consecutive
// rule. Health is transient (resets each fight, never persisted; max scales
// with Stage). Resolution is deterministic from a seed so tests + replays are
// reproducible.
//
// The engine is shared: Sim-Battle (PRACTISE, safe stakes) and EXPL wild
// encounters (live stakes) both drive it. The only difference is the `stakes`
// flag (whether a loss touches Fragmentation).
#pragma once

#include <cstdint>
#include <vector>

#include "core/content/defs.h"
#include "core/model/cant.h"                // SigilSet: what the pet can read
#include "core/model/combatant.h"
#include "core/model/exploit_picker.h"

namespace mal {

// Whether `m`'s only contribution is the one-shot `guard` brace: a Defend row that pools a
// shield, arms a trap, spawns a defender or stacks the Cipher cut is worth a turn whatever
// the brace situation. `guard` is one-shot and discards overkill, so re-casting a pure
// brace onto a live one buys nothing, and Combat::chooseMove re-rolls off it.
bool braceOnlyDefend(const MoveDef& m);

// An item offered in the Exploit picker's USE-ITEM section.
// The Game builds these from the live inventory (items with combatHeal>0) when the
// picker opens; Combat applies the Health patch itself (it's combat state) and
// reports the committed id back so the Game can consume the stack + apply the
// item's own out-of-combat effect. Pointers are borrowed content ids (not copied).
struct ExploitItem {
    const char* id;      // stable content id
    const char* label;   // display name for the picker row
    int heal;            // transient combat Health restored on use
};

// Combatant::scrambleTurns' "for the whole fight" sentinel: what the DARKWEB CRAWL sets,
// where the scramble is part of the zone instead of a landed rider. A sentinel and not a
// large count, because a large count is a guess about how long a fight runs and this is
// not a guess.
constexpr int kScrambleWholeFight = -1;

// A Worm replica destroyed by the turn that just resolved. Replicas are packed out of
// Combatant::wormReplicas the instant they die, so without this trace the death would leave
// nothing on screen. Enough for the combat screen to play the glyph's dissolve frames over
// the freed slot. Overwritten by the next resolved turn, never accumulated.
struct WormKill {
    bool happened = false;
    bool onPlayer = false;   // whose board lost the copy (Combat's slot, not the seat)
    bool defender = false;   // which of the two glyphs dissolves
};

// A ransom seizure that happened on the step just resolved: the screen's cue to play the
// seizing pet WORKED UP. One-turn lifetime, like WormKill.
struct Seizure {
    bool happened = false;
    bool onPlayer = false;   // whose pet seized (Combat's slot, not the seat)
};

// Which of Combat's two slots is acting. The slot, not the seat: in PvP each device is
// the Player of its own Combat.
enum class Side : uint8_t { Player, Enemy };
constexpr Side opposite(Side s) { return s == Side::Player ? Side::Enemy : Side::Player; }

class Combat {
public:
    enum class Stakes { Live, Safe };       // live = +Frag on loss; safe = nothing
    // Draw: the turn limit (kCombatTurnCap) called the fight with both sides on exactly
    // the same share of their own max Health. Every other called fight is a Win or Lose.
    // Recorded as its own result, but every consequence reads it as a LOSS (lostOrDrawn):
    // nobody earns a win by surviving to the clock.
    enum class Outcome { Ongoing, Win, Lose, Fled, Draw };

    // Who acts first: by speed, or the enemy outright (a battle a gate stages).
    enum class Opener : uint8_t { BySpeed, Enemy };
    // What a battle is begun with, beyond the two fighters.
    struct Terms {
        Stakes stakes;
        uint32_t seed;   // resolution is deterministic from it
        Opener opener = Opener::BySpeed;
        int carryHealth = -1;   // Health the player limps in with, as a gauntlet's
                                // rounds run with no heal between; < 0 is full
        int exploitUses = 1;    // crew Exploits the player may commit
    };
    // Build a battle. The enemy always resets to full Health.
    void begin(const Combatant& player, const Combatant& enemy, const Terms& terms);
    // End the battle just begun before a blow lands: whoever `outcome` beats is down, both of
    // them on a Draw.
    void callBeforeFirstBlow(Outcome outcome);

    // Advance one action beat (one actor's turn). No-op once resolved or while the
    // Exploit picker is open (the fight pauses for the human). Returns true if a
    // turn actually resolved.
    bool step();

    // --- The A+C Exploit ------------------------------------------------------
    // N uses per battle. The picker's rows are the player's moves, then any combat-usable
    // items the Game supplies, then a LOCK row for each wildcard slot that has already fired
    // once, then the crew Exploit (if any). In a duel the picker never opens at all
    // (exploitUses is 0, core/model/pvp_battle.h).
    bool exploitReady() const { return exploitsLeft_ > 0; }
    int exploitsLeft() const { return exploitsLeft_; }
    int exploitsTotal() const { return exploitsTotal_; }
    // Opening does NOT spend. `crew` defaults to "no crew" (no extra row). `sigils` is what
    // the pet can READ of the Cant (core/model/cant.h), only consulted while the player
    // wears a scramble, and 0 is the default for callers with no Cant (tests, the arena's
    // fighters).
    void openPicker(std::vector<ExploitItem> items = {}, CrewExploit crew = {},
                    SigilSet sigils = 0);
    // Where the cursor is and what it is over. The buttons move it through here.
    ExploitPicker& picker() { return picker_; }
    const ExploitPicker& picker() const { return picker_; }
    // What the open picker's Item and Crew rows stand for.
    const ExploitItem& exploitItem(int i) const { return exploitItems_[static_cast<size_t>(i)]; }
    const CrewExploit& offeredCrewExploit() const { return crewExploit_; }
    // B → act on the picker's choice and spend one use: force that move, use that item,
    // freeze that wildcard slot on the move it last rolled, or fire the crew Exploit. False,
    // with nothing spent, when the picker has no choice to give (ExploitPicker::choice).
    bool commitPick();
    // A committed item's id (set by commitPick, applied Health-side already);
    // returns it once then clears, so the Game consumes the stack + out-of-combat
    // effect exactly once. nullptr when the last commit was a move (or none).
    const char* takeCommittedItem();

    // Flee / quit. Safe → immediate quit (Fled). Live → escape roll; a fail
    // gives the enemy a free turn. `seedFlee` keeps the roll deterministic.
    void flee();

    // --- Inspectors (render + tests) ---------------------------------------
    const Combatant& player() const { return player_; }
    const Combatant& enemy() const { return enemy_; }
    Outcome outcome() const { return outcome_; }
    // The player side did not win a fight it fought to the end: a Lose, or a Draw, which
    // every result path treats as one. False while Ongoing and on a flee.
    bool lostOrDrawn() const { return outcome_ == Outcome::Lose || outcome_ == Outcome::Draw; }
    // Execution-Override (Trojan passive): the % chance `trojan` hijacks an enemy move.
    // 0 for a non-Trojan side (checked before any rng() draw at the call site); else
    // kExecOverrideBasePct + the armed traps' bonuses. Public so it's directly assertable.
    int execOverrideChance(const Combatant& trojan) const;
    Stakes stakes() const { return stakes_; }
    bool playerActsFirst() const { return playerFirst_; }
    bool playerTurnNext() const { return playerTurn_; }
    const char* lastMoveName() const { return lastMoveName_; }
    int lastDamage() const { return lastDamage_; }
    bool lastByPlayer() const { return lastByPlayer_; }
    bool lastWasCharge() const {
        return lastKind_ == TurnKind::WindUp || lastKind_ == TurnKind::Stunned;
    }
    // True when lastDamage() was HELD by the target's ransom pool instead of taken:
    // the hit landed in full, its riders applied, but no Health moved. The combat
    // screen captions the popup differently for it, so a still Health bar under a
    // damage number reads as the passive working rather than as a stuck gauge.
    bool lastRansomed() const { return lastKind_ == TurnKind::RansomedStrike; }
    // Whether the last resolved turn was one fighter SWINGING AT THE OTHER: an attack that
    // reached its target, whether it landed or was absorbed. False for a defend, an item, a
    // crew Exploit, a wind-up, and the passive ticks. The combat screen's directional cues
    // read this rather than lastDamage(): a shielded swing deals 0 and is still an attack,
    // and a ransom bill deals plenty and is not one.
    bool lastWasStrike() const {
        return lastKind_ == TurnKind::Strike || lastKind_ == TurnKind::RansomedStrike;
    }
    // The last resolved turn was a stunned fighter's skipped one (lockTurns).
    bool lastWasStunned() const { return lastKind_ == TurnKind::Stunned; }

    // How many strikes this fight has resolved, either side. The combat screen walks its
    // strike mark's pair off this (ui/combat_cues.cpp) so no two swings in a row draw the
    // same frame. Derived from the resolved turn (setLast), never from a clock, so both
    // devices of a duel land on the same frame with nothing sent between them.
    int strikeCount() const { return strikeCount_; }
    // The Worm replica the last resolved turn destroyed, if any (see WormKill).
    const WormKill& lastWormKill() const { return lastWormKill_; }
    const Seizure& lastSeizure() const { return lastSeizure_; }
    // Consecutive same-actor turns; 0 before the first turn, and reset to 1 the instant the
    // other side acts. Pacing only (Fight::beatsForTurn): the steal-attack combo counts its
    // own run (Combatant::phishStreak), which a turn by the other side does not end.
    int streakCount() const { return streakCount_; }
    bool streakIsPlayer() const { return streakIsPlayer_; }

private:
    Combatant& seat(Side s) { return s == Side::Player ? player_ : enemy_; }
    const Combatant& seat(Side s) const { return s == Side::Player ? player_ : enemy_; }
    uint32_t rng();
    // True `pct` times in a hundred. 0 and below draw nothing, so a fighter without an effect
    // never moves the stream for the one that has it.
    bool rolls(int pct);
    int chooseMove(Combatant& self);                 // autonomous roll (lean + no-repeat)
    // The two pools chooseMove draws from. -1 = nothing qualifies: keep what you had.
    enum class SlotPool { AnyButLast, AnyAttack };
    int pickSlot(const Combatant& self, SlotPool pool);
    void takeTurn(Side side);   // one whole turn: every count, clock and popup it moves
    void resolveTurn(Combatant& actor, Combatant& target, Side side);
    // resolveTurn's phases. A `bool` return means the phase used up the turn.
    struct TurnCast {
        int moveIdx = -1;                    // the equipped slot this turn casts from
        const MoveDef* mv = nullptr;         // what actually resolves (a step, a wild roll)
        const MoveDef* chained = nullptr;    // the follow-up step, when this turn is one
        const WildPool* wild = nullptr;      // the wildcard pool `mv` was rolled from
    };
    bool payTurnStartDebts(Combatant& actor, Side side);
    void healAtTurnStart(Combatant& actor);
    bool settleRansom(Combatant& actor, Side side);
    bool spendStun(Combatant& actor, Side side);
    TurnCast pickCast(Combatant& actor, Side side);
    bool hijackCast(Combatant& actor, Combatant& target, const TurnCast& cast, Side side);
    bool windUpChannel(Combatant& actor, const TurnCast& cast, Side side);
    void absorbCast(Combatant& actor, const TurnCast& cast);
    void landCast(Combatant& actor, Combatant& target, const TurnCast& cast, Side side);
    void repeatOnFailover(Combatant& actor, Combatant& target, const TurnCast& cast,
                          Side side);
    // Every kind a crew has, for either side.
    void armCrewExploit(Combatant& self, const CrewExploit& x, Side side);
    bool fireAutoExploit(Combatant& actor, Side side);   // true: that was the turn
    // After checkOutcome, so the turn that needed a death-save is paid at what it was armed with.
    void tickCrewExploitClocks(Side acted);

    // `moveIdx` is the actor's slot for `mv`, or -1 for a cast that has none.
    //
    // THE PURE RIDER RULE, which the LOADOUT screen states to the player: a cast that deals no
    // damage lands its effect on the enemy pet, whatever it stands behind. Every defence here
    // works on damage, and asks for some before it acts, so a cast with none meets none of them. A
    // new one has to ask too.
    void applyEffect(Combatant& actor, Combatant& target, const MoveDef* mv,
                     Side side, int moveIdx);
    // The hit pipeline's phases, in running order.
    void trackFrenzyStreak(Combatant& actor, const MoveDef& mv);
    int swingDamage(Combatant& actor, const MoveDef& mv, Side side, bool swingingSeized);
    bool replicaAte(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg,
                    Side side);
    int mitigate(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg,
                 int baseDmg, int& wallAbsorbed);
    int capAndSplit(Combatant& actor, Combatant& target, int dmg, int moveIdx);
    int soakShieldPool(Combatant& actor, Combatant& target, int dmg);
    int springTrojanTrap(Combatant& actor, Combatant& target, int dmg, int baseDmg);
    int bankRansomAndSeize(Combatant& target, const MoveDef& mv, int dmg);
    // After the hit is spent on Health, since Tripwire reads what it left.
    void applyRetaliation(Combatant& actor, Combatant& target, int dmg, int wallAbsorbed);
    struct SwingResult {
        int dealt;            // to anything; 0 for a pure rider or a hit a mirror deleted
        bool reachedHealth;   // some of it landed on Health
    };
    void payCaster(Combatant& actor, Combatant& target, const MoveDef& mv,
                   const SwingResult& swing);
    void applyDeathBlast(Combatant& actor, Combatant& target);
    void applyOnHitRiders(Combatant& target, const MoveDef& mv);

    // What payCaster pays.
    void applyStealTrack(Combatant& actor, Combatant& target, const MoveDef& mv,
                         bool reachedHealth);
    void applyCrewOnHit(Combatant& actor, int dmg);
    void stackLockoutPower(Combatant& actor, Combatant& target, const MoveDef& mv);
    struct BubbleSteals {   // 0: the move has none
        int speedPct = 0;
        int healthPct = 0;
    };
    BubbleSteals rollBubbleSteals(const Combatant& actor, const MoveDef& mv);
    bool siphonPower(Combatant& actor, Combatant& target, int pct);
    void siphonDefense(Combatant& actor, Combatant& target, int pct);
    void siphonSpeed(Combatant& actor, Combatant& target, int pct);
    void drainHealth(Combatant& actor, Combatant& target, int pct);
    void siphonMaxHealth(Combatant& actor, Combatant& target, int pct);

    // A Defend cast, and what it can raise.
    void applyDefend(Combatant& actor, Combatant& target, const MoveDef& mv, int moveIdx,
                     Side side);
    void brace(Combatant& actor, Combatant& target, const MoveDef& mv);
    void raiseCipherWall(Combatant& actor, Combatant& target, const MoveDef& mv, int moveIdx);
    void layTrojanTrap(Combatant& actor, const MoveDef& mv);
    void workUp(Combatant& actor);

    void releaseRansomSeizure(Combatant& c);   // inert when it holds nothing
    bool ransomArmRolls(const Combatant& c);
    bool bubbleBiteRolls(Stage stage);
    bool stunLands(const Combatant& target);
    void syncWormSpeed();   // at every scheduling point, so a change of speed is matched at once
    void rollWormSpawn(Combatant& actor, const MoveDef& mv);
    bool pickNextActor();   // true: the player acts next
    // What the last resolved turn was, for the screen's cues. Plain is everything with no
    // swing in it: a defend, an item, a crew Exploit, a bill or a rot that came due.
    enum class TurnKind : uint8_t { Plain, WindUp, Stunned, Strike, RansomedStrike };
    void setLast(const char* name, int dmg, Side side, TurnKind kind);
    void resetTurnState();
    void settleOpening();
    void checkOutcome();

    Combatant player_, enemy_;
    Stakes stakes_ = Stakes::Safe;
    Outcome outcome_ = Outcome::Ongoing;
    int turnsTaken_ = 0;        // actions resolved this fight: the kCombatTurnCap clock
    bool playerFirst_ = true;
    bool playerTurn_ = true;
    uint32_t rng_ = 1;
    float plGauge_ = 0;         // speed-accumulator scheduler (see pickNextActor):
    float enGauge_ = 0;         // each side's gauge, filled by its speed, spent per action
    // Speed T1's "first". There is one opening hit per fight, so the flag belongs to the
    // fight: a defender who takes the first blow must not keep its own first strike.
    bool firstHitLanded_ = false;
    int streakCount_ = 0;       // see streakCount() above
    bool streakIsPlayer_ = true;

    int exploitsLeft_ = 1;      // Exploit uses remaining this fight
    int exploitsTotal_ = 1;     // allowance at fight start (for the pip readout)
    ExploitPicker picker_;
    std::vector<ExploitPicker::Row> pickerRows() const;
    void freezeWildSlot(int slot);
    int forcedMoveIdx_ = -1;        // committed pick → the player's next move
    std::vector<ExploitItem> exploitItems_;     // combat-usable items this picker offers
    CrewExploit crewExploit_;                   // the crew row this picker offers (if any)
    const char* committedItemId_ = nullptr;     // set when an item is committed
    char itemPopup_[16] = "";                   // backing store for the PATCH / crew popup

    const char* lastMoveName_ = "";
    int lastDamage_ = 0;
    bool lastByPlayer_ = false;
    TurnKind lastKind_ = TurnKind::Plain;
    int strikeCount_ = 0;
    WormKill lastWormKill_;
    Seizure lastSeizure_;
};

} // namespace mal
