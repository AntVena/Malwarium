// content_passives.h: the numbers behind each line's passive, whose hooks are Combat's. Here and
// not in tunables.h because they only move together with the line's own moves.
#pragma once

namespace mal {

// --- Ransomware: Ransom Note --------------------------------------------------
// A roll at the start of each of the ransomer's turns ARMS a window, which stays open until a hit
// lands in it. That hit is held at full strength, before any armour (its riders land as usual), and
// kRansomHoldTurns of the ransomer's own turns later BOTH sides take the whole pool, each through
// the DEF it has by then. So the wait is the pet's to harden in, and that is what it earns.
// Braces do not count: nobody is swinging. While one ransom is held the passive arms no other, but
// a Cipher brace still does, onto the same clock.
// The hit that opens one also has a trick of its owner's held with it (moveIsTrick), at random from
// its kit, until the ransom is collected. Nobody can use it. A pet with no tricks loses nothing, and
// one move is always left.
// The window is decided up front and not per hit, so a linked duel's two devices agree whatever the
// speeds.
// Every ...ByStage array here is Boot, Process, Script, Daemon; an egg cannot fight.
constexpr int kRansomArmPctByStage[4] = {0, 45, 35, 45};
constexpr int kRansomHoldTurns = 3;   // one more if stretched (workTheNote); also sizes the combat screen's blip row

constexpr int kLockedTricksMax = 2;   // how many tricks one ransom can hold, mods and all

// WORKED UP: while a pool is held, each brace turns this % of it into Power and each landed attack
// turns this % into DEF rating. Read off it, never spent. The Power is toughness too: a Cipher brace
// is measured by it (bracedBy, combat.cpp). The DEF is faint at Process, because the first area's apex
// is meant to stop a hatchling.
constexpr int kRansomBracePowerPctByStage[4] = {0, 40, 100, 100};
constexpr int kRansomStrikeDefensePctByStage[4] = {0, 15, 30, 15};

// THE GRUDGE: Extortion Ledger's power bonus, scaled by the pool against the STAGE body (a levelled
// maxHealth would make a Health-steered pet worse at its own line). A modest scale on a bonus that
// pays at any size: the line is brute force from the first turn, not a ramp.
constexpr int kLedgerGrudgeFullPct = 100;   // ...at a pool the size of the stage's own body
constexpr int kLedgerGrudgeMaxPct = 100;    // ...and never more than doubling

// --- Phishing: On the Hook, and what any siphon obeys ------------------------------
// Floors a siphon cannot drag its target below. What a floor holds back is not stolen, so it pays
// the thief nothing.
constexpr int kStealPowerFloorPct = 20;
// % of what was taken. Over 100, so two siphoning kits ramp each other instead of trading the same
// Power forever.
constexpr int kStealPowerGainPct = 110;

// ON THE HOOK. The bubble is the passive's own: up at the bell, and back by itself after it breaks.
// The line's own attacks work the con: the first to land from behind it hooks the rival at Trust 1, and
// each one after adds one. At the end of every turn the rival takes it hands over this % of its Power,
// times the Trust. After its swing, so it always has the chance to break the bubble first, and never
// for a turn it lost to a stun, or a freeze and a con together would have no answer. The same Trust
// multiplies what a lure takes. The bubble breaking is the con found out: Trust goes to 0, and what was stolen stays
// stolen.
constexpr int kPhishTrustMax = 3;
constexpr int kPhishTrustPowerPctByStage[4] = {0, 5, 6, 7};
// Power scales all of it. Power won during the fight counts whole. What the pet walked in with over
// 100 counts by this %, or the answer would be to start with nothing else, and at 0 to start with none.
constexpr int kPhishStartPowerPct = 30;
constexpr int kPhishLureMaxPct = 40;      // the most one lure takes of anything
// Thick enough to outlast an ordinary hit, or no con ever runs. The Defense stat thickens it.
constexpr int kPhishBubbleByStage[4] = {10, 12, 23, 46};
constexpr int kPhishRegrowTurns = 3;      // of the pet's own turns, before Proxy-Shell and never under 1
constexpr int kPhishUpgradeCap = 3;       // how many casts of one defend count

// --- Trojan: Backdoor ---------------------------------------------------------
// The rival lets it in: each trap a hit springs is a mark (MoveDef::trapMarks), and so is each strip that finds no armour
// left (Combat::stripArmour). At this many the next attack the rival makes lands on the rival itself.
// No roll, so both sides can see it coming.
constexpr int kBackdoorMarks = 3;
constexpr int kTrojanTrapCap       = 3;

// --- Worm: Shared Resources and its replicas ----------------------------------
// It spreads by itself: a swarm with anything left alive at the start of its worm's turn makes one
// more, of the kind last cast (Combat::growSwarm). Attackers and defenders share the slots.
constexpr int kWormReplicaSlots = 5;

// SHARED RESOURCES: each attacker is on the rival, using up what the rival runs on. There is a
// ceiling, so a rival at the worst of it still takes more than half its turns.
constexpr int kWormClogPct = 9;
constexpr int kWormClogMaxPct = 45;

// An attacker's Health, in % of its parent's max. Enough that a hit clears a few and not the lot,
// since what one does not use goes on to the next (Combat::replicaAte).
constexpr int kWormAttackerHealthPct = 6;

// Who an incoming attack is aimed at (wormTargetWeights, worm_replicas.h). The more copies, the more
// often it is one of them, and a defender draws twice what an attacker does.
constexpr int kWormTargetWeightParent   = 4;
constexpr int kWormTargetWeightAttacker = 2;
constexpr int kWormTargetWeightDefender = 4;

// A defender returns this % of what it ate, through the attacker's own Defence. Without it a body
// of defend slots never hurts anything.
constexpr int kWormDefenderBitePctByStage[4] = {0, 35, 45, 100};

// How many copies a worm keeps at HOME: one more for each stage raised.
constexpr int kHabitatReplicas = 3;

// --- Metamorphic: Polymorph and the wildcard roll -----------------------------
// POLYMORPH: every move this pet has not yet cast THIS FIGHT pays one stat point's worth
// (tunables.h's kLevel*PerPoint): Power and Speed for an Attack, Defense and max-Health for a
// Defend. The payout has no cap and compounds on purpose. This cap bounds the ARRAY, so a gauntlet round cannot overrun it.
constexpr int kPolymorphAbsorbCap = 24;

// THE WILDCARD ROLL picks a SOURCE by weight, then a row evenly inside it. A flat pick would
// surface a line's rows about an eighth of the time, too few to string together. A pool missing one
// line hands its share back to generic.
constexpr int kWildSourceGenericPct = 50;
constexpr int kWildSourceLineAPct   = 25;
constexpr int kWildSourceLineBPct   = 25;

// The common moves a pet has to try in one fight, dealt at the bell. Out of the whole pool a
// repeat would almost never come, and Chimera Splice is made of repeats.
constexpr int kWildHandAttacks = 5;
constexpr int kWildHandDefends = 3;

// CHIMERA SPLICE: a wildcard that draws a common move it already knows may cast this instead. Its
// odds and its Power both climb with the moves learned this fight, and nothing else about it does:
// what each trait is worth is fixed (polymorph.cpp).
constexpr const char* kChimeraId = "chimera_splice";
constexpr int kChimeraPctPerMove = 7;
constexpr int kChimeraPowerPerMove = 2;

// What a learned attack adds to Speed, as a share of a stat point's. A lead buys whole extra turns, so
// at a full point a pet that learns every turn would outrun the fight it is learning from.
constexpr int kPolymorphSpeedPct = 25;

// Every line it copies counts on the same few pips, so a new disguise carries the count over.
constexpr int kDisguisePips = 3;

}  // namespace mal
