// content_achievements.h: what the device recognises an operator for. It outlives any one pet. An
// unlock is told by a home-screen banner and kept on the web 'Pedia's map; there is no browser for
// it on the device.
// ADDING ONE IS ONE ROW: a `series`, where its progress comes from, and the `goal` it must reach. A
// new source is one AchSeries entry and its case in achievementProgress; a new reward is one
// AchievementReward::Kind and its case in Game::applyAchievementRewards.
// WIRE NUMBERS: the save is a bitset indexed by `wire`, so rows may be reordered or removed freely.
// Assign the next unused number, and never reuse or renumber one.
// When content_achievements.cpp stops being skimmable, split it by group into a folder, as the EXPL
// areas are.
#pragma once

#include <cstdint>

namespace mal {

// Where the progress comes from: {value, total}, the total being what kGoalAll compares against. A
// series with a SUBJECT takes it from the row, as `key` for an id or `param` for a number.
enum class AchSeries : uint8_t {
    // No count to test: fired by Game::unlockAchievement() as the thing happens.
    Event,
    DeepWebDepth,       // deepest DeepWeb Dive depth this device has ever reached
    DeepWebDepthLine,   // ... reached by a pet of line `key`
    SpeciesAtDepth,     // distinct species whose own deepest dive reached `param`
    BossWins,           // lifetime boss rounds won (a gauntlet round counts as one)
    AreasCleared,       // EXPL areas whose area boss is beaten (total = every area)
    SubAreasCleared,    // sub-areas cleared, summed across every area
    MalbeastsDefeated,  // distinct wild malbeast species defeated (total = the roster)
    SpeciesRaised,      // distinct species this device has raised
    LineRaised,         // creatures of line `key` raised (total = that line's roster)
    FoodsCollected,     // distinct Food items ever held (total = every food)
    RarityCollected,    // distinct items of rarity `param` ever held (total = all of them)
    ItemCollected,      // whether item `key` has ever been held: goal 1
    // MERGE HUB recipes known (total = every one). Holding a dish says somebody handed you one;
    // this says a Decryptogram taught you to make it.
    RecipesKnown,
    // The two PER-PET collections. Where FoodsCollected is the operator's shelf for good, these are
    // what ONE creature has got through, and an egg starts both over. The earned bit still never
    // falls: it records something done, not something still true.
    PetFoodsEaten,      // distinct Foods the active pet has been fed (total = every food)
    // Distinct moves the active pet holds. Fixed rungs and never kGoalAll: the total is the WHOLE
    // roster, and no pet can learn another line's.
    PetMovesKnown,
    RigRowsOwned,       // Rig Shop rows bought at least once (total = every row)
    // Levels on the CAPPED rows only. Bandwidth has no cap, so counting it would make this both
    // unreachable and farmable.
    RigCappedLevels,
    NetworksSeen,       // lifetime unique Wi-Fi networks resolved by a walk
    Handshakes,         // lifetime unique WPA handshakes captured
    BitsHeld,           // Bits held at once (a high-water check, never spent back down)
    PetsRaised,         // pets raised across lifecycles
    StackerWins,        // lifetime FIREWALL lines held in MAINT (core/model/stacker.h)
    // The GAMES arcade (content_arcade.h), summed across every cabinet.
    ArcadePlays,
    ArcadeWins,
    ArcadeLosses,
    ArcadeCabinetWins,  // ... wins on the one cabinet named by `key`
    // The best SCORE on cabinet `key`. For the endless cabinets, whose win only says a run cleared
    // the till's line. Nothing on a win-or-lose one, which reports no score.
    ArcadeCabinetBest,
    // ROCK THE DOCK (content_tournament.h): brackets TAKEN. Single elimination, so a run ends in
    // the title or just ends.
    TourneyWins,
    PvpWins,            // lifetime LINK duels won (AchSeries::Event's FIRST_DUEL counts the meeting)
    // The handshake CTF (link_play.h), one ladder per way to do well at it.
    FlagsTaken,         // flags won off their holder
    FlagsDefended,      // flags kept through a duel
    FlagsHeld,          // flags held for their whole window
    MergesCooked,       // dishes actually cooked at the MERGE HUB: see RecipesKnown
    QuotesSolved,       // distinct Decryptograms cracked (total = the whole quote roster)
    TitlesUnlocked,     // zone-completion Titles earned (total = every area)
    PeersMet,           // distinct operators this device has ever met over the radio
    // Distinct species ever LAID EYES ON (total = the roster): the only one of the species counts a
    // duel or an arena entrant can move.
    SpeciesSeen,
    // Pets in the ARCH rack at once. Fixed rungs: its ceiling is a rig upgrade, which is player
    // state, and achievementSeriesTotal is pure over content.
    RackHeld,
    // The rack as a COLLECTION, all of it "at once": a value falls when a pet leaves.
    RackSpecies,        // distinct species on the shelf at once (total = the roster)
    RackLines,          // distinct families represented on it (total = every line)
    RackLineHeld,       // creatures of line `key` on it at once (total = that line)
    // The biggest stack of ONE species. Its first rung is the Event SECOND_INSTANCE, which gates
    // the Worm egg line and so fires as the pair meets, not on the next sweep.
    RackTwins,
    StepsWalked,        // lifetime exploration steps
};

// `goal`: all of the series' TOTAL, and still all of them as content grows.
inline constexpr int kGoalAll = -1;

struct AchievementReward {
    enum class Kind : uint8_t {
        None = 0,
        Bits,   // +magnitude Bits
        Item,   // +magnitude copies of item `id` (a Commendation Cache, usually)
    };
    Kind kind = Kind::None;
    int magnitude = 0;
    const char* id = nullptr;
};

// Bits and a cache.
inline constexpr int kMaxAchievementRewards = 2;

struct AchievementDef {
    // The save bitset index: never reused, never renumbered.
    int wire;
    // UPPER_SNAKE: the 'Pedia's map key, and what Game::unlockAchievement is given.
    const char* id;
    const char* displayName;   // the home-screen banner line + the 'Pedia title
    // How it is earned, as a TEMPLATE: `{n}` is the goal and `{p}` is `param`
    // (core/content/effect_text.h). Never type the number.
    const char* trigger;
    // The asset's NAME, with no path or extension, for the 'Pedia (tools/gen_pedia_data.py). The
    // device never draws it.
    const char* icon;
    AchSeries series;
    int goal;                  // the threshold `series` must reach, or kGoalAll
    const char* key = nullptr; // the series' subject when it is an id
    int param = 0;             // the series' subject when it is a number
    AchievementReward rewards[kMaxAchievementRewards] = {};
    // The 'Pedia masks the trigger: for the ones whose fun is not knowing.
    bool hidden = false;
};

extern const AchievementDef kAchievements[];
extern const int kAchievementCount;

// How many wire numbers the save's masks hold. Raise it in multiples of 8: they are
// length-prefixed, so an older save loads as "not earned" and an older build reads what it can.
inline constexpr int kAchievementWireCap = 256;

// Or nullptr.
const AchievementDef* achievementById(const char* id);

// The ids the engine names, so a typo is a compile error and not an unlock that never happens. A
// row that GATES content is named by the content it gates (EggLineDef::gatedBy,
// CreatureDef::gatedBy).
namespace ach {
inline constexpr const char* kFirstBruteForce  = "FIRST_BRUTE_FORCE";
inline constexpr const char* kSurvivedLockout  = "SURVIVED_LOCKOUT";
inline constexpr const char* kFlawlessRun      = "FLAWLESS_RUN";
inline constexpr const char* kGoneRogue        = "GONE_ROGUE";
inline constexpr const char* kWormWhisperer    = "WORM_WHISPERER";
inline constexpr const char* kNeverSeen        = "NEVER_SEEN";
inline constexpr const char* kAirGapped        = "AIR_GAPPED";
inline constexpr const char* kDevtoolsIntruder = "DEVTOOLS_INTRUDER";
inline constexpr const char* kTrojanUnleashed  = "TROJAN_UNLEASHED";
inline constexpr const char* kFirstDuel        = "FIRST_DUEL";
inline constexpr const char* kSecondInstance   = "SECOND_INSTANCE";
// Your own species walking on as the opponent (Game::noteMirrorMatch), in a LINK duel or the arena.
// Gates the Metamorphic egg line.
inline constexpr const char* kHashCollision    = "HASH_COLLISION";
// A FIREWALL board's SHAPE and not its tally, wherever it is played: the hand's width when the line
// held (Game::finishStacker), and a breach over one course.
inline constexpr const char* kPerfectDefrag    = "PERFECT_DEFRAG";
inline constexpr const char* kHangingByABit    = "HANGING_BY_A_BIT";
inline constexpr const char* kStackOverflow    = "STACK_OVERFLOW";
// More files caught than fragments shot, once this many are shot (Game::finishFragger).
inline constexpr const char* kSafeHands        = "SAFE_HANDS";
inline constexpr int kSafeHandsMinHits = 10;
// The three ends of a spent Backup Drive (Game::settleBackupDrive).
inline constexpr const char* kBackUpAndDriven  = "BACK_UP_AND_DRIVEN";
inline constexpr const char* kNeededMoreBackup = "NEEDED_MORE_BACKUP";
inline constexpr const char* kShatteredPlatter = "SHATTERED_PLATTER";
// What a ROCK THE DOCK bracket was taken WITH (Game::awardTourneyPurse). There is no "without
// dropping a match": single elimination makes that every win.
inline constexpr const char* kDockUnderdog     = "DOCK_UNDERDOG";
inline constexpr const char* kDockPunchingUp   = "DOCK_PUNCHING_UP";
// An Event and not a count: crews may be switched freely.
inline constexpr const char* kCrewEnlisted     = "CREW_ENLISTED";
// The first time a pet is fed its secret favourite (Game::markFoodEaten).
inline constexpr const char* kFavouriteFood    = "FAVOURITE_FOOD";
// No free slot left (Game::archStoreActive). "Full" is against a ceiling the player bought, so it
// cannot be a rung.
inline constexpr const char* kNoVacancy        = "NO_VACANCY";
inline constexpr const char* kDeepWebDepth8    = "DEEPWEB_DEPTH_8";
inline constexpr const char* kDeepWebDepth64   = "DEEPWEB_DEPTH_64";
}  // namespace ach

}  // namespace mal
