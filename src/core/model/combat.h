// combat.h: the shared autonomous combat engine. Each fighter ROLLS a move off its slot mix and
// never the same one twice running. The player acts through the loadout, and through the A+C
// Exploit that commands one move.
// Health is the fight's own. Resolution is deterministic from a seed, which is what lets two
// devices fight the same duel.
#pragma once

#include <cstdint>
#include <limits>
#include <vector>

#include "core/content/defs.h"
#include "core/model/cant.h"                // SigilSet: what the pet can read
#include "core/model/combatant.h"
#include "core/model/exploit_picker.h"
#include "tunables.h"

namespace mal {

// Whether `m` is only the one-shot `guard` brace. Casting one onto a live brace buys nothing, so
// Combat::chooseMove re-rolls off it.
bool braceOnlyDefend(const MoveDef& m);

// An item the Exploit picker offers. Combat applies the Health, and hands the id back for the Game
// to spend (takeCommittedItem). Pointers are borrowed.
struct ExploitItem {
    const char* id;      // stable content id
    const char* label;   // display name for the picker row
    int heal;            // transient combat Health restored on use
};

// Longer than any fight: what the DARKWEB CRAWL sets.
constexpr int kScrambleWholeFight = std::numeric_limits<int>::max();

// The Worm replicas the last turn destroyed. Dead copies are packed away at once, so without this the
// screen would have nothing to dissolve.
struct WormKill {
    int attackers = 0;
    int defenders = 0;
    bool onPlayer = false;   // whose board lost them (Combat's slot, not the seat)
    bool happened() const { return attackers + defenders > 0; }
};

// A ransom that began on the last turn: the cue to play its holder WORKED UP.
struct Provoked {
    bool happened = false;
    bool onPlayer = false;   // whose pet it is (Combat's slot, not the seat)
    const MoveDef* held[kLockedTricksMax] = {};   // the rival's moves it holds with the hit
};

// A fighter's first Chimera Splice, cast last turn: the cue to flare it.
struct ChimeraBorn {
    bool happened = false;
    bool onPlayer = false;   // whose pet it is (Combat's slot, not the seat)
};

// A Trojan's sleeper that woke last turn, over whoever had sat still.
struct SleeperWoke {
    bool happened = false;
    bool onPlayer = false;   // whose turn it was (Combat's slot, not the seat)
};

// A con whose bubble broke last turn.
struct FoundOut {
    bool happened = false;
    bool covered = false;    // Proxy-Shell took the blame, and most of the Trust stands
    bool onPlayer = false;   // whose con it was (Combat's slot, not the seat)
};

// What the last turn cost the side that TOOK it, which lastDamage() is not: that is the other side's.
struct Backlash {
    enum class From : uint8_t { None, Ransom, Trap, Backdoor, Swarm };
    From from = From::None;
    int cost = 0;
};

// The slot and not the seat: in PvP each device is the Player of its own Combat.
enum class Side : uint8_t { Player, Enemy };
constexpr Side opposite(Side s) { return s == Side::Player ? Side::Enemy : Side::Player; }

class Combat {
public:
    enum class Stakes { Live, Safe };       // live = +Frag on loss; safe = nothing
    // Draw: kCombatTurnCap called it with both on the same share of their max Health. It is
    // recorded apart and counts as a LOSS (lostOrDrawn): nobody wins by surviving to the clock.
    enum class Outcome { Ongoing, Win, Lose, Fled, Draw };

    // By speed, or the enemy outright (a battle a gate stages).
    enum class Opener : uint8_t { BySpeed, Enemy };
    struct Terms {
        Stakes stakes;
        uint32_t seed;   // resolution is deterministic from it
        Opener opener = Opener::BySpeed;
        int carryHealth = -1;   // Health the player limps in with, as a gauntlet's
                                // rounds run with no heal between; < 0 is full
        int exploitUses = kExploitUsesPerBattle;   // crew Exploits the player may commit
    };
    // The enemy always starts at full Health.
    void begin(const Combatant& player, const Combatant& enemy, const Terms& terms);
    // Whoever `outcome` beats is down, and both are on a Draw.
    void callBeforeFirstBlow(Outcome outcome);

    // One actor's turn. False once resolved, and while the picker is open.
    bool step();

    // --- The A+C Exploit ------------------------------------------------------
    // The picker lists the player's moves, then usable items, then a LOCK for each wildcard slot
    // that has fired, then the crew Exploit. A duel has none (exploitUses is 0).
    bool exploitReady() const { return exploitsLeft_ > 0; }
    int exploitsLeft() const { return exploitsLeft_; }
    int exploitsTotal() const { return exploitsTotal_; }
    // Opening does NOT spend. `sigils` is what the pet can READ of the Cant (core/model/cant.h),
    // and only matters under a scramble.
    void openPicker(std::vector<ExploitItem> items = {}, CrewExploit crew = {},
                    SigilSet sigils = 0);
    ExploitPicker& picker() { return picker_; }
    const ExploitPicker& picker() const { return picker_; }
    const ExploitItem& exploitItem(int i) const { return exploitItems_[static_cast<size_t>(i)]; }
    const CrewExploit& offeredCrewExploit() const { return crewExploit_; }
    // Spend one use on the picker's choice. False, with nothing spent, when it has none.
    bool commitPick();
    // The item just committed, once, and null after: so the Game spends it once.
    const char* takeCommittedItem();

    // Safe quits at once. Live rolls, and a fail gives the enemy a free turn.
    void flee();

    // --- Inspectors (render + tests) ---------------------------------------
    const Combatant& player() const { return player_; }
    const Combatant& enemy() const { return enemy_; }
    Outcome outcome() const { return outcome_; }
    // A fight fought to the end and not won. False while Ongoing, and on a flee.
    bool lostOrDrawn() const { return outcome_ == Outcome::Lose || outcome_ == Outcome::Draw; }
    // The next attack made at `trojan` lands on its maker (Backdoor).
    static bool backdoorOpen(const Combatant& trojan);
    Stakes stakes() const { return stakes_; }
    bool playerActsFirst() const { return playerFirst_; }
    bool playerTurnNext() const { return playerTurn_; }
    const char* lastMoveName() const { return lastMoveName_; }
    int lastDamage() const { return lastDamage_; }
    bool lastByPlayer() const { return lastByPlayer_; }
    bool lastWasCharge() const {
        return lastKind_ == TurnKind::WindUp || lastKind_ == TurnKind::Stunned;
    }
    // The hit landed and the target's ransom pool HELD it, so no Health moved. The popup says so,
    // or a still bar under a number reads as a stuck gauge.
    bool lastRansomed() const { return lastKind_ == TurnKind::RansomedStrike; }
    // Worm copies took it whole, so here too no Health of the target moved.
    bool lastSwarmed() const { return lastKind_ == TurnKind::SwarmedStrike; }
    // One fighter SWINGING AT THE OTHER, landed or absorbed. Not lastDamage(): a shielded swing
    // deals 0 and is an attack, and a rot deals plenty and is not.
    bool lastWasStrike() const {
        return lastKind_ == TurnKind::Strike || lastKind_ == TurnKind::RansomedStrike ||
               lastKind_ == TurnKind::SwarmedStrike;
    }
    bool lastWasStunned() const { return lastKind_ == TurnKind::Stunned; }
    // The enemy's last turn was the free one a failed flee gave it.
    bool lastCutOffRun() const { return lastCutOffRun_; }

    // Strikes so far, either side. The strike mark alternates on this and never on a clock, so both
    // devices of a duel draw the same frame.
    int strikeCount() const { return strikeCount_; }
    const WormKill& lastWormKill() const { return lastWormKill_; }
    const Provoked& lastProvoked() const { return lastProvoked_; }
    const ChimeraBorn& lastChimeraBorn() const { return lastChimeraBorn_; }
    const SleeperWoke& lastSleeperWoke() const { return lastSleeperWoke_; }
    const Backlash& lastBacklash() const { return lastBacklash_; }
    const FoundOut& lastFoundOut() const { return lastFoundOut_; }
    // Turns running by the same actor. For pacing only (Fight::beatsForTurn).
    int streakCount() const { return streakCount_; }
    bool streakIsPlayer() const { return streakIsPlayer_; }

private:
    Combatant& seat(Side s) { return s == Side::Player ? player_ : enemy_; }
    uint32_t rng();
    // 0 and below draw nothing from the stream.
    bool rolls(int pct);
    int chooseMove(Combatant& self);                 // autonomous roll (lean + no-repeat)
    // -1: nothing qualifies, so keep what you had.
    enum class SlotPool { AnyButLast, AnyAttack, AnyTrick, Any };
    int pickSlot(const Combatant& self, SlotPool pool);
    void takeTurn(Side side);   // one whole turn: every count, clock and popup it moves
    void resolveTurn(Combatant& actor, Combatant& target, Side side);
    // resolveTurn's phases. A `bool` says the phase used up the turn.
    struct TurnCast {
        int moveIdx = -1;                    // the equipped slot this turn casts from
        const MoveDef* mv = nullptr;         // what actually resolves (a step, a wild roll)
        const MoveDef* chained = nullptr;    // the follow-up step, when this turn is one
        const WildPool* wild = nullptr;      // the wildcard pool `mv` was rolled from
    };
    bool payTurnStartDebts(Combatant& actor, Side side);
    void healAtTurnStart(Combatant& actor);
    void hardenBrace(Combatant& actor, Combatant& target);
    bool settleRansom(Combatant& actor, Combatant& target, Side side);
    bool spendStun(Combatant& actor, Side side);
    void takeCast(Combatant& actor, Combatant& target, Side side);
    TurnCast pickCast(Combatant& actor, Side side);
    bool backfire(Combatant& actor, Combatant& target, const TurnCast& cast, Side side);
    bool windUpChannel(Combatant& actor, const TurnCast& cast, Side side);
    void absorbCast(Combatant& actor, const TurnCast& cast);
    void landCast(Combatant& actor, Combatant& target, const TurnCast& cast, Side side);
    void repeatOnFailover(Combatant& actor, Combatant& target, const TurnCast& cast,
                          Side side);
    void armCrewExploit(Combatant& self, const CrewExploit& x, Side side);
    bool fireAutoExploit(Combatant& actor, Side side);   // true: that was the turn
    // After checkOutcome, so a death-save is paid at what it was armed with.
    void tickCrewExploitClocks(Side acted);

    // `moveIdx` is the actor's slot for `mv`, or -1.
    //
    // Plain is a turn with no swing: a defend, an item, a crew Exploit, a rot come due.
    enum class TurnKind : uint8_t { Plain, WindUp, Stunned, Strike, RansomedStrike, SwarmedStrike,
                                    Backfire };

    // THE PURE RIDER RULE, which the LOADOUT screen states: a cast that deals no damage lands its
    // effect whatever the enemy stands behind. Every defence asks for some damage before it acts,
    // and a new one has to ask too.
    void applyEffect(Combatant& actor, Combatant& target, const MoveDef* mv,
                     Side side, int moveIdx);
    // The hit pipeline's phases, in running order.
    int swingDamage(Combatant& actor, const MoveDef& mv, Side side);
    void buryReplicas(Combatant& worm, bool onPlayer);
    bool replicaAte(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg,
                    Side side);
    int mitigate(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg,
                 int baseDmg, int& wallAbsorbed);
    int capAndSplit(Combatant& actor, Combatant& target, int dmg, int moveIdx);
    int soakShieldPool(Combatant& target, int dmg);
    int hurt(Combatant& c, int dmg);
    void drainShield(Combatant& c, int by);   // every way a bubble shrinks
    static void markBackdoor(Combatant& trojan, int marks);
    static void bareArmour(const Combatant& by, Combatant& target, const MoveDef& mv);
    void wakeSleeper(Combatant& actor, Combatant& trojan);
    void stripArmour(Combatant& actor, Combatant& target, const MoveDef& mv);
    int springTrojanTrap(Combatant& actor, Combatant& target, int dmg, int baseDmg);
    static void workTheNote(Combatant& actor, const MoveDef& mv);
    bool holdForRansom(Combatant& actor, Combatant& target, int dmg);
    void holdATrick(Combatant& owner);
    int collectRansom(Combatant& actor, Combatant& target, int pct);
    // After the hit is spent, since Tripwire reads what it left.
    void applyRetaliation(Combatant& actor, Combatant& target, int dmg, int wallAbsorbed);
    // `dealt` is to anything; 0 for a pure rider or a hit a mirror deleted.
    void payCaster(Combatant& actor, Combatant& target, const MoveDef& mv, int dealt);
    void applyDeathBlast(Combatant& actor, Combatant& target);
    void closeSwing(Combatant& actor, Combatant& target, const MoveDef& mv, int dmg, Side side,
                    TurnKind kind);
    void applyOnHitRiders(const Combatant& by, Combatant& target, const MoveDef& mv);

    // What payCaster pays.
    void applyStealTrack(Combatant& actor, Combatant& target, const MoveDef& mv);
    void applyCrewOnHit(Combatant& actor, int dmg);
    void stackLockoutPower(Combatant& actor, Combatant& target, const MoveDef& mv);
    void setTheHook(Combatant& actor, Combatant& target, const MoveDef& mv);
    void siphonPower(Combatant& actor, Combatant& target, int pct);
    void siphonDefense(Combatant& actor, Combatant& target, int pct);
    void siphonMaxHealth(Combatant& actor, Combatant& target, int pct);

    // A Defend cast, and what it can raise.
    static void tendSwarm(Combatant& actor, const MoveDef& mv);
    void applyDefend(Combatant& actor, Combatant& target, const MoveDef& mv, Side side);
    void brace(Combatant& actor, Combatant& target, const MoveDef& mv);
    void layTrojanTrap(Combatant& actor, const MoveDef& mv);
    void workOnBubble(Combatant& actor, Combatant& target, const MoveDef& mv);
    void workUp(Combatant& actor);

    bool ransomArmRolls(const Combatant& c);
    bool stunLands(const Combatant& target);
    void clogSpeeds();   // at every scheduling point, so a copy lost is speed back at once
    void growSwarm(Combatant& actor);
    void growBubble(Combatant& c);
    static void regrowBubble(Combatant& c);
    void prick(Combatant& actor, const Combatant& target);
    void setOut(Combatant& c);
    void handOver(Combatant& hooked, Combatant& phisher);
    void spawnFrom(Combatant& actor, const MoveDef& mv);
    bool pickNextActor();   // true: the player acts next
    void setLast(const char* name, int dmg, Side side, TurnKind kind);
    void settleOpening();
    void readRivalMods();
    void dealWildHand(Combatant& c);
    void learnAhead(Combatant& c, int lessons);
    const MoveDef* replayOf(const MoveDef& mv, const Combatant& target) const;
    void tearDown(Combatant& target, int pct);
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
    // There is one opening hit per fight, so this is the fight's: a defender who takes the first
    // blow must not keep its own first strike.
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
    bool lastCutOffRun_ = false;
    int strikeCount_ = 0;
    WormKill lastWormKill_;
    Provoked lastProvoked_;
    ChimeraBorn lastChimeraBorn_;
    SleeperWoke lastSleeperWoke_;
    bool lastWasRider_ = false;   // the last attack had no damage in it
    Backlash lastBacklash_;
    FoundOut lastFoundOut_;
};

} // namespace mal
