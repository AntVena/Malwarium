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
// The window is decided up front and not per hit, so a linked duel's two devices agree whatever the
// speeds.
// Every ...ByStage array here is Boot, Process, Script, Daemon; an egg cannot fight.
constexpr int kRansomArmPctByStage[4] = {0, 35, 45, 50};
constexpr int kRansomHoldTurns = 3;   // also sizes the combat screen's blip row

// WORKED UP: while a pool is held, each brace turns this % of it into Power and each landed attack
// turns this % into DEF rating. Read off it, never spent. The Power is toughness too: a Cipher brace
// is measured by it (bracedBy, combat.cpp). The DEF is faint at Process, because the first area's apex
// is meant to stop a hatchling.
constexpr int kRansomBracePowerPctByStage[4] = {0, 40, 100, 100};
constexpr int kRansomStrikeDefensePctByStage[4] = {0, 10, 40, 30};

// How full the Cipher wall has to be, against the cap of the brace that built it, to seize the move
// that hits it. Half, so the cap can leave a long fight room to harden in.
constexpr int kRansomSeizeWallPct = 50;

// THE GRUDGE: Extortion Ledger's power bonus, scaled by the pool against the STAGE body (a levelled
// maxHealth would make a Health-steered pet worse at its own line). A modest scale on a bonus that
// pays at any size: the line is brute force from the first turn, not a ramp.
constexpr int kLedgerGrudgeFullPct = 100;   // ...at a pool the size of the stage's own body
constexpr int kLedgerGrudgeMaxPct = 100;    // ...and never more than doubling

// What a SEIZED move hits for: this % of the cut the pet's Cipher stack makes, as bonus damage. It
// is how the line SPENDS its wall. Without it the seizure measured as worth nothing.
constexpr int kRansomSeizedWallPct = 100;   // 100 = the stack's full cut, as bonus damage

// --- Phishing: steals and the Obfuscation bubble ------------------------------
// Floors a siphon cannot drag its target below. What a floor holds back is not stolen, so it pays
// the thief nothing.
constexpr int kStealPowerFloorPct = 20;
constexpr int kStealSpeedFloor = 1;
// % of what was taken. Over 100, so two siphoning kits ramp each other instead of trading the same
// Power forever.
constexpr int kStealPowerGainPct = 110;

// THE LURE: every attack a Phishing pet lands siphons this % of the target's Power. Small, since a
// steal row stacks its own on top and the bubble scales the bite.
constexpr int kPhishLureSiphonPctByStage[4] = {0, 1, 3, 5};

// A landed steal with the bubble up heals it by this permille of itself, and at least 1.
constexpr int kFrenzyHealPermille = 15;

// The bubble SCALES the bubble-gated steals: a pool the size of the stage body adds this much.
// CONTINUOUS and not a threshold: a seizure, which fills a bar first, was measured live 27% of the
// time over random kits, and this pays every turn the bubble is up.
constexpr int kPhishPoolSiphonFullPct = 100;   // ...at a pool the size of the stage's own body
constexpr int kPhishPoolSiphonMaxPct = 150;    // ...and never more than this

// Perfect Bite: the chance a landed bite doubles one of its bubble-gated steals (stealSpeedPct,
// stealCurrentHpPct).
constexpr int kPhishingBiteChancePctByStage[4] = {0, 32, 48, 64};

// Past the pet's own max Health, more bubble buys less than a bite does, so Defend picks start to
// be re-rolled into Attack ones. It reads the pool's HIGH-WATER mark (phishShieldPeak): a pet that
// banked a wall commits to spending it, until the bubble POPS.
constexpr int kPhishFrenzyLeanFullMult = 2;    // peak >= this x maxHealth -> full lean
constexpr int kPhishFrenzyLeanMaxPct = 100;

// --- Trojan: Backdoor ---------------------------------------------------------
// The rival lets it in: each trap a hit springs is a mark, and at this many the next attack the rival
// makes lands on the rival itself. No roll, so both sides can see it coming.
constexpr int kBackdoorMarks = 3;
constexpr int kTrojanTrapCap       = 3;

// --- Worm: Shared Resources and its replicas ----------------------------------
// It spreads by itself: a swarm with anything left alive at the start of its worm's turn makes one
// more, of the kind last cast (Combat::growSwarm). Attackers and defenders share the slots.
constexpr int kWormReplicaSlots = 5;

// SHARED RESOURCES: each attacker is on the rival, using up what the rival runs on. The slots are the
// ceiling, so a rival at the worst of it still takes more than half its turns.
constexpr int kWormClogPct = 8;

// An attacker's Health, in % of its parent's max. Enough that a hit clears a few and not the lot,
// since what one does not use goes on to the next (Combat::replicaAte).
constexpr int kWormAttackerHealthPct = 3;

// Who an incoming attack is aimed at (wormTargetWeights, worm_replicas.h). The more copies, the more
// often it is one of them, and a defender draws twice what an attacker does.
constexpr int kWormTargetWeightParent   = 4;
constexpr int kWormTargetWeightAttacker = 2;
constexpr int kWormTargetWeightDefender = 4;

// A defender returns this % of what it ate, through the attacker's own Defence. Without it a body
// of defend slots never hurts anything.
constexpr int kWormDefenderBitePctByStage[4] = {0, 20, 35, 60};

// How many copies a worm keeps at HOME: one more for each stage raised.
constexpr int kHabitatReplicas = 3;

// --- Metamorphic: Polymorph and the wildcard roll -----------------------------
// POLYMORPH: every move this pet has not yet cast THIS FIGHT pays one stat point's worth
// (tunables.h's kLevel*PerPoint): Power and Speed for an Attack, Defense and max-Health for a
// Defend. The payout has no cap and compounds on purpose, since the line has no plan to converge
// on. This cap bounds the ARRAY, so a gauntlet round cannot overrun it.
constexpr int kPolymorphAbsorbCap = 24;

// THE WILDCARD ROLL picks a SOURCE by weight, then a row evenly inside it. A flat pick would
// surface a line's rows about an eighth of the time, too few to string together. A pool missing one
// line hands its share back to generic.
constexpr int kWildSourceGenericPct = 50;
constexpr int kWildSourceLineAPct   = 25;
constexpr int kWildSourceLineBPct   = 25;

}  // namespace mal
