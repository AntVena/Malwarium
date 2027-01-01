// tunables.h: the balance numbers more than one system reads. A number only one entity uses is
// on that entity's row (src/core/content/CONTENT_STANDARD.md), and a board's are in config.h.
#pragma once

#include <algorithm>
#include <cstdint>

namespace mal {

// --- Vitals ----------------------------------------------------------------
constexpr int kStartHunger = 80;
constexpr int kStartFragmentation = 50;
constexpr int kStartHappiness = 70;

// Fragmentation never drifts on its own.
constexpr int kHungerMinutesPerPoint = 15;
constexpr int kHappinessMinutesPerPoint = 30;

// Hunger and Happiness are healthier high, Fragmentation healthier low.
constexpr int kHungerCautionMax = 30;
constexpr int kHungerCriticalMax = 15;
constexpr int kFragCautionMin = 40;
constexpr int kFragCriticalMin = 75;
constexpr int kHappyCautionMin = 30;
constexpr int kHappyCriticalMax = 9;

constexpr int kCareGoodMax = 2;   // care mistakes up to here are Good, and past it Bad
constexpr int kCareDying = 5;

// --- MAINT -----------------------------------------------------------------
constexpr int kDefragReduction = 20;
constexpr int kAvReduction = 10;
constexpr int kMaintFailPenalty = 15;
// The opening price of a defrag, which climbs on RigCostCurve::kLogStep over the pet's own tally
// (Game::defragCount): cheap on a young pet, dear on a long-kept one. Charged pass or fail.
constexpr int kDefragCostStart = 8;

// --- Lockout ---------------------------------------------------------------
constexpr uint32_t kLockoutDurationMs = 2u * 60u * 1000u;
constexpr int kLockoutExpiryMistakes = 1;   // answered in time, going hungry costs none
constexpr int kLockoutHappyPenalty = 10;
constexpr int kLockoutRecoveryHunger = 30;   // paid off
// Run out. Half the above, so a pet nobody feeds is hungry again in under four hours: from full, it
// fails about 40 hours in.
constexpr int kLockoutMissedHunger = 15;
constexpr int kLockoutBitsCost = 50;
constexpr int kStartBits = 100;

// --- Achievements ----------------------------------------------------------
// More waiting than this and they share one banner: a firmware update can award 40 at once.
constexpr int kAchBannerBurstMax = 6;
constexpr uint32_t kAchSweepIntervalMs = 500;   // so the sweep stays off the repaint path

// --- Eggs ------------------------------------------------------------------
// An egg cannot explore, so a new network and its hatch minigame are all that shorten this.
constexpr uint32_t kBootHatchMs           = 30u * 60u * 1000u;
constexpr uint32_t kBootHatchNetworkAccelMs = 60u * 1000u;

// With this little left, any egg cracks on demand.
constexpr uint32_t kHatchRevealMs = 5u * 60u * 1000u;
constexpr int kHatchRevealHoldBeats = 2;

// Isolation Protocol. Thirty bytes eat the whole clock and leave the worm filling a third of the
// buffer. Its body is the difficulty ramp, so the step is flat.
constexpr uint32_t kIsolationDotMs = 60u * 1000u;
constexpr int kIsolationStepMs = 220;

// Chromatophore. A full run of passes is the whole of kBootHatchMs. The window shrinks from 4s to
// 1.75s over the ten, so the ramp lasts the run.
constexpr int kChromaRounds = 10;
constexpr uint32_t kChromaPassMs = 180u * 1000u;
constexpr int kChromaWindowMs = 4000;
constexpr int kChromaWindowStepMs = 250;

// --- Device settings -------------------------------------------------------
constexpr uint32_t kSdIconRevealMs = 4000;

// A setting picked as a level, 0 the lowest. The top one is the full 100%.
constexpr int levelPercent(int level, int levels) {
    return (std::clamp(level, 0, levels - 1) + 1) * (100 / levels);
}
constexpr int kBrightnessLevels  = 5;
// One down from the top. The backlight is the largest draw on a lit panel, and this saves a fifth
// of it without reading as dim indoors.
constexpr int kBrightnessDefault = kBrightnessLevels - 2;
constexpr int brightnessPercent(int level) { return levelPercent(level, kBrightnessLevels); }

constexpr int kVolumeLevels  = 5;
constexpr int kVolumeDefault = 2;
constexpr int volumePercent(int level) { return levelPercent(level, kVolumeLevels); }

constexpr uint32_t kLockoutReminderMs   = 30u * 1000u;   // before the Lockout runs out
constexpr uint32_t kFailingAlertEveryMs = 5u * 60u * 1000u;

// --- Evolution -------------------------------------------------------------
// The least time in a stage, in real elapsed time with the screen asleep or not.
constexpr uint32_t kEvolveProcessToScriptMs = 16u * 60u * 60u * 1000u;
constexpr uint32_t kEvolveScriptToDaemonMs  = 32u * 60u * 60u * 1000u;
constexpr int kEvoHoldBeats = 4;
constexpr int kEvoFlashBeats = 2;

// The two Daemon branches trade evenly, in opposite currencies: Bad deals about 1.7x the damage,
// and Good outlasts by as much. What the raise chooses between is the Fragmentation a loss costs.
// Good is paid partly in DEF and not all in Health, because pierce and rot can argue with DEF.
constexpr int kBranchGoodPowerPct = 80;
constexpr int kBranchGoodHealthPct = 145;
constexpr int kBranchGoodDefense = 30;
constexpr int kBranchGoodFragPct = 70;
constexpr int kBranchBadPowerPct = 135;
constexpr int kBranchBadHealthPct = 100;
constexpr int kBranchBadFragPct = 160;

// Critical System Failure is the only way a pet is lost. Half an hour, awake, is long enough to be
// caught by somebody checking in a few times a day.
constexpr uint32_t kCsfDyingGraceMs = 30u * 60u * 1000u;

// WHILE YOU WERE AWAY: no press for this long and the next one opens the summary. Long enough that
// checking in through the day is not interrupted each time.
constexpr uint32_t kAwayDigestMs = 60u * 60u * 1000u;
constexpr int kCsfHoldBeats = 3;

// Two long holds, one to reveal the Factory Reset and one to commit it, so no wipe is an accident.
constexpr uint32_t kFactoryRevealMs = 5000;
constexpr uint32_t kFactoryCommitMs = 5000;

constexpr int kModSlots = 3;
constexpr int kRackSlots = 4;
constexpr int kMaxMoveSlots = 4;
constexpr int kMoveSlotsByStage[4] = {1, 2, 3, 4};   // Boot, Process, Script, Daemon

// --- Combat ----------------------------------------------------------------
constexpr int kMaxHealthByStage[4] = {40, 60, 80, 100};
// Enemy Health climbs with the area and a move's power does not, so the later stages hit harder to
// keep a fight at 4 to 8 exchanges.
constexpr int kStagePowerScalePct[4] = {100, 100, 150, 230};
constexpr int kCombatBaseSpeed = 10;
// A fighter banks its speed until it reaches this, which buys one action.
constexpr int kSpeedActionThreshold = 100;
// The most turns the faster can take to the slower's one, or a slow enough pet would never act.
constexpr int kSpeedTurnsMax = 10;
// Turns, one actor's action each. A fight that reaches it goes to whoever holds the larger share
// of their Health, and a tie counts as a loss, so outlasting the clock never wins.
constexpr int kCombatTurnCap = 300;
constexpr int kFleeChancePct = 50;
constexpr int kExploitUsesPerBattle = 1;
// A stun banks a point of resistance for every turn it froze, and each turn spent acting sheds
// one. Read as rating on the DEFENCE curve: 1 point lands half of stuns, 2 a third, 3 a quarter.
constexpr int kLockResistRatingPerPoint = 100;
// A boss opens with this and never sheds below it, or a long lock could hold it for a whole fight.
constexpr int kBossLockResist = 1;
// EXPLORE's wilds alone, so that winning costs Health. The sub-area ramp climbs from here.
constexpr int kWildEnemyHealthPct = 120;
constexpr int kWildEnemyDamagePct = 175;
// Heartbeats between turns. Each turn in a row by one side takes a beat off, down to the least.
constexpr int kCombatBeatsPerTurn = 3;
constexpr int kCombatMinBeatsPerTurn = 1;

// How long an unwatched EXPLORE screen waits before it answers itself. Any press restarts it.
constexpr int kExploreRevealHoldBeats   = 12;   // ~3s, something to read
constexpr int kExploreDecisionHoldBeats = 40;   // ~10s, something to choose

constexpr uint32_t kPostEncounterMs = 2000;

// A full page is about 90 words, and this reads it twice over.
constexpr uint32_t kStoryPanelMs = 30000;

// Flat, against XP needs that grow, so Sim-Battle only matters early.
constexpr int kSimBitsReward = 12;
constexpr int kSimXpReward = 5;
constexpr int kSimHappyReward = 4;
constexpr int kWildLossFrag = 18;

// --- Mods ------------------------------------------------------------------
// The most a row's equipLevel may ask. The roster fills 0 to 60. XP costs nearly triple every ten
// levels, so no pet gets near 100, and the rest is room for more areas.
constexpr int kModEquipLevelMax = 100;
// Spare copies of one mod the pool holds. Equipping is the only sink, so without a cap they pile up
// for the life of the device. 15 is all the save's four bits can count.
constexpr int kModCopyCapBase = 2;
constexpr int kModCopyCapMax = 15;
constexpr int kModStorageMaxTier = 3;
constexpr int kModStorageCapByTier[kModStorageMaxTier] = {4, 6, 8};
constexpr int kModStorageStart = 512;
// The cap at a MOD STORAGE purchase level, 0 being never bought.
constexpr int modCopyCap(int tier) {
    if (tier <= 0) return kModCopyCapBase;
    const int t = tier < kModStorageMaxTier ? tier : kModStorageMaxTier;
    return kModStorageCapByTier[t - 1];
}
// A mod is kept for good, so an ordinary wild win never drops one.
constexpr int kModSubBossDropPct = 35;   // on the first clear
constexpr int kModDeepWebDropPct = 4;    // a Dive win, for a tier-4 mod
constexpr int kModRarityWeight[4] = {50, 30, 15, 5};  // Common, Uncommon, Rare, Epic

// --- Battle fatigue --------------------------------------------------------
// The brake on farming: a wild fight may fragment the pet, and a hands-off walk stops itself before
// that turns Critical. Bosses and Sim are exempt.
constexpr int kBattleFatigueChancePct = 90;
constexpr int kBattleFatigueFragMin   = 1;
constexpr int kBattleFatigueFragMax   = 5;
constexpr int kBattleFatigueAutoPauseFrag = 80;
constexpr int kFragTriggerReducedPct[6] = {80,70,60,50,45,40};   // the chance at shop tiers 1..6

// --- Levels ----------------------------------------------------------------
// Each level gives one point to a stat picked at random, and costs a tenth more XP than the last.
constexpr int kLevelXpBase = 100;
constexpr int kLevelXpGrowthPct = 110;
constexpr int kLevelStatCount = 4;         // power, defense, speed, max-Health
constexpr int kBondSources = 3;            // food, games, adventure

// The investment ladder. All four stats have their tiers at the same points, so a player who has
// learned one has learned them all. Around 15 points in a stat is an ordinary raise, and the top
// rung is for a pet that was built.
constexpr int kStatTierCount = 3;
constexpr int kStatTier1Points = 8;
constexpr int kStatTier2Points = 16;
constexpr int kStatTier3Points = 32;

constexpr int kLevelPowerPctPerPoint = 4;
// Defence is a rating: a hit lands at 100 / (100 + DEF), so a point is always worth 1% more
// effective Health and the stat needs no cap. Below zero, which only a flat reduction reaches, the
// curve mirrors and approaches double damage. At less than 7 a point past the first rung is worth
// less than spreading it.
constexpr int kLevelDefensePerPoint = 7;
constexpr int kLevelSpeedPerPoint = 1;
// Of the pet's own body. A flat amount would be worth less at every stage.
constexpr int kLevelHealthPctPerPoint = 3;
// What Defence adds to a Defend move's brace, a flat amount and so capped: uncapped, a turtle in an
// endless zone could spend each turn becoming unkillable for the next.
constexpr int kLevelDefenseBracePctPerPoint = 3;
constexpr int kLevelDefenseBraceCapPct = 200;

// Past the first rung a point of Power or Health is worth more. A level picks its stat at random,
// so at a flat rate every raise would average out into the weakest build.
constexpr int kLevelPowerSpecPoints = kStatTier1Points;
constexpr int kLevelPowerPctPerSpecPoint = 10;
constexpr int kLevelHealthSpecPoints = kStatTier1Points;
constexpr int kLevelHealthPctPerSpecPoint = 10;

// Each tier below answers a way its stat gets routed around, and is never just more of the number.

// Defence: T1 blunts pierce, T2 carries more of an unspent brace over (kBraceRetainBasePct), and T3
// deals back a share of what the wall absorbed. That share is of damage already eaten, so it stays
// clear of Ransomware, whose line turns a wall into offence on purpose.
constexpr int kLevelDefensePierceResistPoints = kStatTier1Points;
constexpr int kLevelDefensePierceResistPct = 40;
constexpr int kLevelDefenseBraceRetainPoints = kStatTier2Points;
constexpr int kLevelDefenseBraceRetainPct = 25;
constexpr int kLevelDefenseBackscatterPoints = kStatTier3Points;
constexpr int kLevelDefenseBackscatterPct = 8;

// Any fighter's. Most braces outsize the hit they meet, and the rest would be wasted.
constexpr int kBraceRetainBasePct = 25;

// Power: two ways through a wall, T2 its rating and T3 its brace. Pierce comes off a rating whose
// last points are worth least, so it buys about half what its number says.
constexpr int kLevelPowerPiercePct = 40;
constexpr int kLevelPowerGuardSmashPct = 50;

// Speed: tempo, each rung for a different fight. T1 multiplies the first hit landed, T2 raises
// initiative per point while behind the rival's, and T3 adds more as Health runs out.
constexpr int kLevelSpeedFirstStrikeMult = 2;
constexpr int kLevelSpeedUnderdogPerPoint = 2;     // in place of kLevelSpeedPerPoint
constexpr int kLevelSpeedAdrenalineStepPct = 10;   // for each this much of max Health missing...
constexpr int kLevelSpeedAdrenalinePerStep = 1;    // ...this much initiative

// Health: T2 adds a share of max Health to each hit, so one heavy body can get through another's
// healing. T3 heals a share of BASE Health each turn, so it does not compound with the points that
// bought it. Priced against builds with 24 points in one stat, which is what a Health build meets.
constexpr int kLevelHealthOwnDamagePct = 7;
constexpr int kLevelHealthScrubPct = 7;
// Rating against stuns, on kLockResistRatingPerPoint's curve: 32 points turns away half.
constexpr int kLevelHealthStunResistPerPoint = 3;

constexpr int kTrojanDivertPct     = 10;   // a pet whose row names a Trojan becomes it

// --- Walking ---------------------------------------------------------------
constexpr int kWalkAutoStepBeats = 12;  // ~3s
// Bandwidth: a wild fight spends one to skip its fatigue. Running out stops nothing, it only lets
// Fragmentation start. This is the unupgraded pool; Game::bandwidthMax is the live one.
constexpr int kBandwidthMax = 10;
constexpr uint32_t kBandwidthRegenMinutesPerPoint = 2;
constexpr uint32_t kBandwidthRegenMinutesFloor = 1;   // however many dishes shorten it

// --- Held buttons ----------------------------------------------------------
// B held does what the SCREEN can do, where a tap acts on the row. One dwell for all of them.
constexpr uint32_t kScreenHoldMs = 800;
// A held steps on down a list and C held steps back up it, at about nine rows a second: fast enough
// to cross a full bag, slow enough to stop on the row you meant.
constexpr uint32_t kListRepeatDelayMs = 400;
constexpr uint32_t kListRepeatMs = 110;
// The DECRYPTOGRAM steps one letter at a time over thirty-odd, so it goes faster. Just inside
// kStackerStepMs, the fastest repaint the panel is known to sustain.
constexpr uint32_t kCryptogramRepeatDelayMs = 350;
constexpr uint32_t kCryptogramRepeatMs = 80;

// What SELL pays for a Daemon up to the par level (daemonSaleBits). Past it the price climbs.
constexpr int kDaemonSaleBits = 512;
constexpr int kDaemonSaleParLevel = 20;

// --- What a step finds -----------------------------------------------------
constexpr int kExploreLootPct  = 12;
constexpr int kExploreWifiPct  = 8;    // low, so the sighting queue can refill between them
constexpr int kExploreShopPct  = 8;
constexpr int kExploreModShopPct = 6;
constexpr int kExploreCachePct = 8;
constexpr int kExploreKeyPct   = 6;
constexpr int kExploreEncounterPct = 100 - kExploreLootPct - kExploreWifiPct -
                                     kExploreShopPct - kExploreModShopPct -
                                     kExploreCachePct - kExploreKeyPct;
constexpr int kExploreStreakToBoss = 10;   // wins in a row
constexpr int kLootBitsReward = 10;
constexpr int kLootItemChancePct = 30;

constexpr int kWildWinXpReward = 15;   // against a wild of the pet's own level
// Per level between them. Fighting up pays more than fighting down costs, and the cost bottoms out
// early, so a cleared sub-area still trains the next pet.
constexpr int kWildXpOverLevelPct  = 20;
constexpr int kWildXpUnderLevelPct = 10;
constexpr int kWildXpDiffMinPct    = 40;
constexpr int kWildXpDiffMaxPct    = 1024;

// --- Enemies ---------------------------------------------------------------
// Level bands. A rung is authored at the level a pet is expected to reach it, kBandLevelsPerArea to
// an area. An enemy closes kBandTrackPct of the gap to the pet's own, by kBandHalfWidth at most, so
// levelling past a wall still eases it.
constexpr int kBandLevelsPerArea = 12;
constexpr int kBandTrackPct = 50;
constexpr int kBandHalfWidth = 5;
// Across an area a wild's stats grow by kWildClimbLastPct, and how far one meeting may reshape them
// shrinks: the first sub-area's are loose builds of the creature, the last's bigger and closer to
// how it was authored.
constexpr int kWildClimbLastPct = 40;
constexpr int kWildSpreadFirstPct = 30;
constexpr int kWildSpreadStepPct = 5;
// By place on the ladder, the last for any deeper: how much of its authored Health and Power a wild
// brings. It steps up where pets reach their last stage, whose own body outgrows a level's worth of
// points.
constexpr int kWildAreaBodyPct[] = {100, 110, 130, 210, 220, 220};
// The frame every wild of the top roster tier is a zero-sum reshaping of, at the pet's own rates
// per point. A soaker and a glass cannon cost the same.
constexpr int kWildBodyFrameHealth = 82;
constexpr int kWildBodyFrameSpeed = 13;
constexpr int kWildBodyHealthPerPoint = 6;
// The sub-area from which a wild also carries its area's Defend. The ladder's own kits thin out
// here, so there is room for it, and it makes the deep end worth walking to.
constexpr int kWildAreaDefendSub = 3;
// The depth ladder's moves, the area's two and the creature's own. One more than a pet holds, since
// making room would thin the deep kits, which are ordered by damage. At most one brace in a kit, or
// a wild spends half the fight holding.
constexpr int kWildKitMax = kMaxMoveSlots + 1;
constexpr int kWildItemDropPct = 35;
constexpr int kWildMoveDropPct = 20;   // a move the pet lacks, off the loser's kit
// The same for each round of a boss, the only thing that carries its area's marquee move.
constexpr int kBossMoveDropPct = 35;

constexpr int kSimDummyHealthPerLevel = 8;
constexpr int kSimDummySpeedPerNLevels = 8;  // one speed for every this many levels

// A sub-area boss, before its area's tier is added.
constexpr int kSubBossHealthBase = 40;
constexpr int kSubBossHealthStep = 8;    // for each sub-area in
constexpr int kSubBossSpeedBase  = 8;

constexpr int kShopStock = 5;   // of each listing, refilled every visit

// --- The Wi-Fi event -------------------------------------------------------
// What a sighted network turns out to be beside. The rest is a friendly visit, an ally buff.
constexpr int kWifiSleepingPct = 30;    // a sleeping guardian, for free loot
constexpr int kWifiAwakenedPct = 25;    // an awake one, for a fight
constexpr int kWifiOpenCachePct = 25;
constexpr int kAllyBuffBattles = 3;
constexpr int kAllyBuffPowerPct = 20;

// FRESH PATCH. Updating restarts the device and ends any walk, and the escort or dive arming with
// it, so this gives the escort's bonus back for longer than a walk.
constexpr int kPatchBuffPowerPct = kAllyBuffPowerPct;
constexpr uint32_t kPatchBuffMs = 30u * 60u * 1000u;

// THE SHIBOLEET. Both ends are chances, scaled by how much of the Cant the pet reads: a threshold
// would refuse a pet until it was fluent, and being asked is how it gets fluent.
constexpr int kShiboleetAffrontBasePct = 25;   // turned away, at no fluency; none at full
constexpr int kShiboleetBoonMaxPct = 60;       // received unasked, at full fluency. Under 100, so
                                               // the riddles never retire
constexpr int kShiboleetHailHoldBeats = 20;
constexpr int kShiboleetVerdictHoldBeats = 24;   // the one place a wrong reply is explained
constexpr int kShiboleetReplyHoldBeats = 60;     // ~15s: there is a riddle to read. Then silence is
                                                 // a wrong answer
constexpr int kShiboleetWinHappy = 6;
constexpr int kShiboleetWinFragCut = 4;
constexpr int kShiboleetLoseHappy = 4;           // under the win, since a fight follows
constexpr int kShiboleetLoseFrag = 5;
constexpr int kShiboleetBoonHappy = 10;
constexpr int kShiboleetBoonFragCut = 12;
constexpr int kShiboleetBoonEscortPct = 34;      // an escort in place of the two above
constexpr int kShiboleetEscortBattles = 5;

// The Health, as a share of its own, at which a guardian's swarm stops appraising and fights, and
// at which it draws into a knot.
constexpr int kGuardianSwarmPressedPct = 60;
constexpr int kGuardianSwarmFailingPct = 25;

// A guardian over its area's deepest sub-boss, the same step in every area.
constexpr int kGuardianHealthBonusPct = 25;
constexpr int kGuardianPowerMultPct = 125;
constexpr int kGuardianDefense = 18;
constexpr int kGuardianSpeedBonus = 2;

// --- Networks and peers ----------------------------------------------------
// Sightings waiting for the Wi-Fi event. A full queue drops its oldest, so a backlog never leaves
// the radio deaf.
constexpr int kPendingNetworkQueueCap = 64;

// What is in range now, for the home-network picker. Fresh for longer than a sweep takes to come
// round (NET_SNIFF_SCAN_INTERVAL_MS), so one missed sweep loses nothing.
constexpr int kNetVisibleCap = 48;
constexpr uint32_t kNetVisibleFreshMs = 90u * 1000u;
// The same for other devices, against PEER_BEACON_INTERVAL_MS. The cap counts people in a room.
// Out of range for this long, and the next frame is a new meeting.
constexpr int kPeerVisibleCap = 12;
constexpr uint32_t kPeerVisibleFreshMs = 20u * 1000u;

// The duel handshake. A frame may be lost, so the one holding the session open repeats until its
// answer comes. The wait is long because it can be on a person pressing accept.
constexpr uint32_t kPvpRetryMs = 400;
constexpr uint32_t kPvpInviteTimeoutMs = 20u * 1000u;
// Frames waiting to go: the session's own, and room for a BUSY or a BYE to somebody else.
constexpr int kPvpOutboxCap = 4;

constexpr int kNetDiscoveryTopFavoritesCount = 8;   // home turf, whose repeats pay nothing
constexpr int kNetDiscoveryFoundHappyBonus = 1;
constexpr int kNetDiscoveryFondXpAmount = 8;        // for a repeat from anywhere else
// A guardian every Nth empty queue in a row. Never the first: a walk starts the count again, so
// re-arming one would farm them.
constexpr int kNetDiscoveryEmptyGuardianStrikes = 3;

constexpr int kHackerRankXpPerNetwork = 10;
constexpr int kHackerRankXpPerRank    = 100;
constexpr int kHackerRankUpBitsReward = 128;

// The versus card a duel opens on, in kCombatAnimMs ticks. A press skips it, but a caught holder's
// only after kDuelIntroCaughtSteps: theirs was meant for the screen the fight cut into.
constexpr int kDuelIntroSteps = 24;
constexpr int kDuelIntroCaughtSteps = 12;
constexpr int kDuelVerdictSteps = 8;

// The handshake flag. A loser is locked out for longer than any flag can still be held, so each
// loss takes one operator out of the contest.
constexpr uint32_t kFlagLockoutMs = 10u * 60u * 1000u;
constexpr int kFlagLostSightSweeps = 2;   // missed in a row, and the holder banks early
constexpr int kFlagLockCap = 8;
constexpr uint32_t kFlagSweepMs = 30u * 1000u;   // off LINK this often, to prove still in range
constexpr uint32_t kFlagVerdictHoldMs = 6000;

// LINK's RESPONSIVE mode. The listen outlasts one beacon (PEER_BEACON_INTERVAL_MS) and the radio
// coming up. The period fits several times into kAuditHotBroadcastMs, or a flag could go unheard.
constexpr uint32_t kLinkWatchListenMs = 1500;
constexpr uint32_t kLinkWatchPeriodMs = 30u * 1000u;
constexpr uint32_t kLinkWatchAwakePeriodMs = 10u * 1000u;   // while somebody is playing
constexpr uint32_t kLinkWatchAwakeMs = 10u * 60u * 1000u;   // quiet this long, and nobody is

// --- Audit capture ---------------------------------------------------------
// Passive listening for handshakes. The radio stays hot throughout, so each number here also limits
// what it can drain.
constexpr uint32_t kAuditHotBroadcastMs   = 2u * 60u * 1000u;
constexpr uint32_t kAuditRearmCooldownMs  = 15u * 1000u;
constexpr uint32_t kAuditArmWindowMs      = 10u * 60u * 1000u;  // none heard, and it rests
constexpr uint32_t kAuditChannelDwellMs   = 300;
// The three channels that do not overlap. A network on any other is not heard.
constexpr int kAuditChannels[] = {1, 6, 11};
constexpr int kAuditChannelCount = 3;
constexpr int kAuditMinBatteryPct = 20;
// A handshake is over in ~100ms, faster than the hop, so hearing any part of one parks the radio on
// its channel for the rest.
constexpr uint32_t kAuditEapolHoldMs      = 3000;

// The cache a new network or handshake pays. The last share of each is what is left over, so
// nothing reads it: the asserts keep retuning one from silently moving it.
constexpr int kNetDiscoveryCacheCommonPct     = 70;
constexpr int kNetDiscoveryCacheUncommonPct   = 30;
constexpr int kHandshakeCaptureCacheUncommonPct = 50;
constexpr int kHandshakeCaptureCacheRarePct     = 30;
constexpr int kHandshakeCaptureCacheEpicPct     = 20;
static_assert(kNetDiscoveryCacheCommonPct + kNetDiscoveryCacheUncommonPct == 100,
              "new-network cache weights must sum to 100");
static_assert(kHandshakeCaptureCacheUncommonPct + kHandshakeCaptureCacheRarePct +
                  kHandshakeCaptureCacheEpicPct == 100,
              "new-handshake cache weights must sum to 100");

// --- Saving ----------------------------------------------------------------
constexpr uint32_t kSaveDebounceMs = 2000;    // several changes, one write
constexpr int kTravelSaveTries = 5;           // refusals before travel sleep is given up
constexpr uint32_t kSaveAutosaveMs = 30000;   // for what drifts without a press
// The buffer Game keeps to write every save into, so its one large allocation is made once. A
// well-played save is about 6.6KB. A bigger one costs a resize and not a failure.
constexpr size_t kSaveReserveBytes = 24576;
// Room kept above the last save. Coming within it counts as a resize.
constexpr size_t kSaveBlobHeadroomBytes = 4096;
// The largest free block a save needs, and the more it needs when it must size that buffer. With
// less, it waits for the next tick: the device build cannot catch bad_alloc, so trying and failing
// is a reset.
constexpr uint32_t kSaveHeapFloorBytes = 12288;
constexpr uint32_t kSaveGrowHeapFloorBytes = 32768;

constexpr int kHackerTagMax = 12;

// --- Pacing ----------------------------------------------------------------
// The absorb and shred dissolve, in Game::fxBeat's beats (kFxAnimMs). The glyph stands whole for
// the lead, then comes apart. It fits inside every host screen's own hold.
constexpr int kAbsorbBeats = 32;
constexpr int kAbsorbLeadBeats = 4;
constexpr int kAbsorbTotalBeats = kAbsorbLeadBeats + kAbsorbBeats;
constexpr int kProcessBeats = 8;
// A rolled defrag or scan fails this often, and one point more for every kMaintFailFragPerPct of
// Fragmentation.
constexpr int kMaintFailBasePct = 15;
constexpr int kMaintFailFragPerPct = 4;
// A played one cannot fail. It is paid for each block or fragment, and in Bits for each file caught
// on a defrag, times the difficulty's own multiplier (arcadeRewardMult).
constexpr int kPlayFragPerUnit = 1;
constexpr int kPlayBitsPerUnit = 2;
constexpr int kStackerStepMs = 110;   // at the heartbeat's pace the timing is trivial

// --- The arcade ------------------------------------------------------------
// A flat half for playing, and a skill half that climbs with the dial: a harder board at the same
// pay would leave EASY the only sensible setting.
constexpr int kArcadePlayBits = 32;
constexpr int kArcadePlayHappy = 10;
constexpr int kArcadeFavouriteHappy = 5;   // on top, at the pet's favourite cabinet
constexpr int kArcadeScoreBitsEasy = 32;
constexpr int kArcadeScoreBitsMedium = 48;
constexpr int kArcadeScoreBitsHard = 64;
// The step of a paced game, as a share of its own. Medium has to be 100: it is the hatch's board.
constexpr int kArcadeSpeedPctEasy = 160;
constexpr int kArcadeSpeedPctMedium = 100;
constexpr int kArcadeSpeedPctHard = 65;
// The Clutch's dial is how often the raft halves, and Medium is again the hatch's.
constexpr int kArcadeClutchRoundsEasy = 2;
constexpr int kArcadeClutchRoundsMedium = 3;
constexpr int kArcadeClutchRoundsHard = 4;
// The endless games are paid in full, and count as won, at a complete board's worth. Past it the
// score is the reward. FRAGGER's is kFraggerWinScore.
constexpr int kArcadeIsolationWinBytes = 30;
constexpr int kArcadeChromaWinPasses = kChromaRounds;
constexpr int kArcadeKnockWinLength = 8;
// From one of PORT KNOCK's knocks to the next.
constexpr int kKnockStepMs = 440;

// --- Idle ------------------------------------------------------------------
// No press for this long closes every menu. Three times what a list row needs, for the pages of
// text.
constexpr uint32_t kAutoDefocusMs = 15000;
// A screen that listens (Game::radioScreenOpen) is watched and not pressed, and being open is what
// arms its radio, so closing it early would starve it.
constexpr uint32_t kRadioScreenDefocusMs = 600u * 1000u;

} // namespace mal
