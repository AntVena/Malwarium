// save.h: the versioned, platform-agnostic save blob.
//
// SaveData is the engine-native snapshot of everything that must survive a reboot, and
// serializeSave()/deserializeSave() turn it into the byte blob an ISaveStore persists: a magic, a
// version, and a little-endian stream. A missing, foreign or cut-short save reads as empty, which
// boots into the first hatch.
#pragma once

#include <cstdint>
#include <vector>

#include "tunables.h"  // kHackerTagMax, kSaveReserveBytes

namespace mal {

// Max content-id length incl. the NUL terminator (longest live id today is
// "clock_speed_boost" = 17). Bump with a version if an id ever needs more.
constexpr int kSaveIdCap = 24;
constexpr int kSaveTextCap = 28;     // matches EventLog's LogEntry.text

// ADDING TO A SAVE. codec() (save.cpp) is the format: every field in wire order, under the version
// that added it.
//
//   A field is only ever APPENDED, behind its own `since(N)`, with this number raised. One added to
//   a stored pet goes on the end as a list parallel to the rack, never into the rack's records.
//   A field is NEVER removed: every later one is found by its position. One that stopped meaning
//   anything is still written and read.
//   The default here is what a save from before the field reads back as, so it has to be true of a
//   device that never had it.
//   A set that the content grows (achievements, chapters, quotes, recipes) is a length-prefixed
//   bitset over a number each row keeps for good, so the tables can be reordered and extended
//   without a version.
//
// Some versions put nothing on the wire, and exist for a rename row to retire against (v54, v70,
// v73).
constexpr uint16_t kSaveVersion = 86;

// The oldest blob deserialize will read, and the ONLY thing that retires a rename row (see
// `renamedIds`) or the code that reads an old save. Raising it strands every save older than it, so
// it moves on a deliberate call about what firmware is in the field, never as a side effect of a
// version bump.
constexpr uint16_t kOldestAcceptedVersion = 53;

// Content ids a blob may still carry under a name the tables no longer answer to. A rename is a
// FORMAT concern and lives here rather than as an alias in the content tables, where it would read
// as a second legitimate name and never be safe to remove.
//
// `sinceVersion` is the first kSaveVersion whose blobs never write `from`, so a row applies
// only to an older blob. Two rules keep the table finite:
//
//   RETIREMENT: a row goes exactly when `kOldestAcceptedVersion > sinceVersion`, since no blob the
//   codec will open can then carry the old id. The native gate fails on a dead row.
//
//   FLATTENING: every `from` is distinct and no `to` is ever also a `from`, so one
//   substitution per id is always enough. Renaming something already a `to` means editing
//   that row's `to` in place (its `sinceVersion` stays) AND adding a row for the
//   newly-retired name.
struct RenamedId {
    const char* from;
    const char* to;
    uint16_t sinceVersion;
};
const RenamedId* renamedIds(int& count);

// An area SPLICED INTO THE MIDDLE of the EXPL ladder (kAreaList, areas/area_defs.h). The EXPL
// fields are indexed by ladder rung and never by area id, so a blob from before the splice
// describes, from `atIndex` on, the area now one rung to its LEFT: read verbatim it would hand the
// player the new area already cleared and take the deepest one back. Appending to the END needs no
// row.
//
// `atIndex` is the rung the area landed on in the ladder AS IT WAS then. Rows apply oldest-first,
// so each reads against the ladder its predecessors built. `sinceVersion` and the RETIREMENT rule
// are `renamedIds`' exactly.
struct LadderInsert {
    int atIndex;
    uint16_t sinceVersion;
};
const LadderInsert* ladderInserts(int& count);

struct SaveData;
// What a row does: open one blank rung at `at` (0 or more) in every ladder-indexed field. A vector
// shorter than `at` never recorded that far, and stays as it is.
void openLadderRung(SaveData& d, int at);
// Every row a blob written at `version` is older than, in table order.
void applyLadderInserts(SaveData& d, uint16_t version, const LadderInsert* rows, int count);

// Max home-network display-name length incl. the NUL: matches the ledger's own
// Entry::name cell (core/net/network_ledger.h) and NetworkSightings::Sighting::name.
constexpr int kSaveNetNameCap = 33;

// A borrowed/owned content id, fixed cell (avoids per-entry heap on embedded).
struct SaveId {
    char id[kSaveIdCap] = {0};
};

struct SaveStack {
    char id[kSaveIdCap] = {0};
    int32_t qty = 0;
};

struct SaveLogEntry {
    uint8_t type = 0;                 // LogEventType
    char text[kSaveTextCap] = {0};
};

// One pet's save record (Pet::stored): each pet on the ARCH rack, and the active pet
// (SaveData::active). A pet in storage does not decay, so its vitals are kept verbatim
// and restored on Deploy.
struct SaveStoredPet {
    char id[kSaveIdCap] = {0};
    int32_t hunger = 0, frag = 0, happy = 0, mistakes = 0, debuffs = 0;
    uint8_t ghost = 0;
    int32_t generation = 0;
    int32_t defragCount = 0;
    int32_t combatLevel = 0;
    int32_t combatXp = 0;
    int32_t statPoints[kLevelStatCount] = {0};
    uint8_t slotKinds[kMaxMoveSlots] = {0};
    std::vector<SaveId> ownedMoves;
    SaveId equippedMoves[kMaxMoveSlots];
    SaveId equippedMods[kModSlots];
    uint32_t timeInStageMs = 0;
    // This pet's own records, one per zone because the zones are not the same fight.
    int32_t bestDeepWebDepth = 0;
    int32_t bestDarkWebDepth = 0;
    // The 5/5 recovery window already burned, in time AWAKE. The one clock a reboot does not
    // refund: it is the last step before PERMANENT loss, and power-cycling would opt out of it.
    uint32_t dyingElapsedMs = 0;
    // What Epic dishes granted for life. `statBonus` is not in `statPoints`, whose sum is the
    // pet's level: a granted point is not a level.
    int32_t bandwidthRegenBonusMin = 0;
    int32_t statBonus[kLevelStatCount] = {0};
    int32_t xpRateBonusPct = 0;
    std::vector<SaveId> foodsEaten;
    char favouriteFood[kSaveIdCap] = {0};   // empty = not rolled yet
    uint8_t favouriteFound = 0;
    char favouriteCabinet[kSaveIdCap] = {0};   // the same
    uint8_t cabinetFound = 0;
    uint16_t bondBp[kBondSources] = {0};
    uint8_t shieldActive = 0, shieldSpent = 0, yubiSpent = 0;
    // The USB port (UsbPatch). usbBranch is a UsbDevice up to Ambig, and usbSoak a multiplier, 1
    // for none. usbDivert is Ambig again, for the active pet, where an older build looks for it.
    uint8_t usbBranch = 0, usbSoak = 1, usbHold = 0;
    uint8_t usbDivert = 0;
    uint32_t bootHatchRemainMs = 0;
};

// The permanent status of an ARCH record: a greyed, read-only entry that
// does NOT consume a rack slot. Corrupted = lost to Critical System Failure;
// Retired = a Daemon sold at ARCH's SELL counter (game_arch_sale.cpp).
enum class RecordStatus : uint8_t { Retired = 0, Corrupted = 1 };

// The lasting trace of a pet that is gone.
struct SaveRecord {
    char id[kSaveIdCap] = {0};
    uint8_t status = 0;        // RecordStatus
    int32_t generation = 0;
};

// What a save keeps of the active pet's PetArmed. The rack clears all of PetArmed; the
// rest of it (the DeepWeb arming, the dive pay, a Lockout) is not saved and re-arms from
// scratch after a reboot. The deadlines are lifetimeUptimeMs().
struct SaveArmedPet {
    uint32_t backupShieldUntilMs = 0;   // Backup Drive
    uint32_t patchBuffUntilMs = 0;      // FRESH PATCH
};

// One flag lockout (OperatorCant::flagLocks).
struct SaveFlagLock {
    uint64_t bssid = 0;
    uint32_t untilMs = 0;
};

// One endless zone's loadout (GearLoadout). A kind this build has no value for, or an Item
// pick whose id no item answers to, reads as nothing armed.
struct SaveGear {
    uint8_t autoRestart = 0;
    uint8_t startKind = 0;
    SaveId startItem;
    uint8_t deviceKind = 0;
    SaveId deviceItem;
};

// What a save keeps of the Operator record (Operator::saved / Operator::loaded): every
// player-level field, which outlives any pet. Grouped here in memory only: on the wire each sits
// where its version put it (codec), so an older build under this blob after a rollback finds it.
struct SaveOperator {
    int32_t bits = 0;
    char hackerTag[kHackerTagMax + 1] = {0};
    uint32_t lifetimeUptimeMs = 0;
    uint32_t lifetimeSteps = 0;       // explore steps walked, all pets, all runs
    int32_t petsRaised = 0;
    int32_t networksSeen = 0;          // lifetime unique Wi-Fi networks
    int32_t hackerRank = 0;            // derived from it, persisted alongside

    // The mod spares: a count per mod, a nibble each over ModDef::wire (saveModCount below).
    std::vector<uint8_t> ownedModCounts;
    // On the wire and read by nothing: what the spares and the achievements were kept in once.
    std::vector<SaveId> ownedMods;
    std::vector<int32_t> ownedModReqLevels;
    uint32_t achievementsMask = 0;

    // The Rig Shop. A row below kRigRowExtBase has a named field, and rigLevelsExt[i] is the level
    // of row kRigRowExtBase + i.
    int32_t bwUpgradeCount = 0;
    uint8_t fragAmountTier = 0;
    uint8_t fragTriggerTier = 0;
    uint8_t itemTabsUnlocked = 0;
    uint8_t bulkOpenUnlocked = 0;
    int32_t rackSlotUpgradeCount = 0;
    int32_t scrapingClusterLevel = 0;
    int32_t dataMiningLevel = 0;
    uint8_t mergeHubUnlocked = 0;
    std::vector<uint16_t> rigLevelsExt;
    // A bit per rig row: the owned services STOPPED, and the askable ones set to ASK. The OFF half
    // is stored so that 0 is everything running (RigAccount::serviceMode).
    uint32_t rigServicesOff = 0;
    uint32_t rigServicesAsk = 0;

    // The recipes owned, a bit per MergeRecipe::wire. The u32 repeats the first 32 and is only
    // written.
    std::vector<uint8_t> recipeOwned;
    uint32_t recipesUnlocked = 0;

    // By crew id, empty = unaffiliated. The key is a packed 48-bit BSSID (0 = none), and the name
    // its cached label, so the UI reads right with no SD ledger.
    char crewId[kSaveIdCap] = {0};
    uint64_t homeNetworkKey = 0;
    char homeNetworkName[kSaveNetNameCap] = {0};

    // Species faced and never raised (Game::markCreatureSeen).
    std::vector<SaveId> seenCreatures;
    // A bit per wild roster row (wild_roster.h). codec() writes the first 32 a second time, where
    // older versions kept them.
    std::vector<uint8_t> malbeastSeen;
    std::vector<uint8_t> malbeastDefeated;
    std::vector<uint8_t> achievementEarned;     // AchievementDef::wire
    std::vector<uint8_t> achievementNotified;   // ...whose banner has been shown
    std::vector<uint8_t> storyRead;             // StoryChapterDef::wire
    // A bit per Tip. Empty is a device from before tips were kept, already in use: loadedReveals
    // counts the ones its operator must have met.
    std::vector<uint8_t> tipsSeen;

    // Lifetime tallies.
    int32_t bossWins = 0;       // boss ROUNDS: a gauntlet's each count
    int32_t stackerWins = 0;    // Stacker boards cleared by hand in MAINT
    int32_t tourneyWins = 0;    // ROCK THE DOCK brackets taken
    int32_t pvpWins = 0;        // LINK duels won
    int32_t mergesCooked = 0;   // dishes cooked at the MERGE HUB
    int32_t flagsTaken = 0;     // handshake flags won off their holder
    int32_t flagsDefended = 0;  // flags kept through a duel
    int32_t flagsHeld = 0;      // flags held for their whole window
    // Parallel runs, by cabinet id, so the roster can be reordered. arcadeBest came later and may
    // be shorter: 0 for the rest.
    std::vector<SaveId> arcadeIds;
    std::vector<int32_t> arcadePlays;
    std::vector<int32_t> arcadeWins;
    std::vector<int32_t> arcadeBest;
    SaveId arcadeHot;                // the HOT cabinet's id, empty for the first
    // Two bits per QuoteDef::wire, low pair first (OperatorTallies::quoteTier).
    std::vector<uint8_t> quoteStates;

    uint8_t backgroundPick = 0;       // BackgroundDef::wire, 0 = AUTO: the pet decides
    uint8_t autoProgress = 1;         // the walk's AUTO switch
    uint8_t useEncounterBypass = 1;   // ...and its SINKHOLES switch
    SaveGear diveGear;
    SaveGear crawlGear;

    // The ARCH rack, each pet as Pet::stored writes it, and the RETIRED/CORRUPTED records, which
    // hold no rack slot.
    std::vector<SaveStoredPet> rack;
    std::vector<SaveRecord> records;

    // The EXPL ladder: a byte per area, and in the two sub-area ones bit s is sub-area s.
    // bossUnlocked is written and read by nothing: the sub-area flags replaced it.
    std::vector<uint8_t> sectorCleared;
    std::vector<uint8_t> bossUnlocked;
    std::vector<uint8_t> subCleared;
    std::vector<uint8_t> subBossUnlocked;
    uint32_t titlesUnlocked = 0;      // bit i = area i's Title
    int32_t equippedTitle = -1;       // an area, or -1

    // Every species ever raised, whether or not anything still points at it: a Script has several
    // possible Process ancestors, so it cannot be worked out from the pets there are.
    std::vector<SaveId> raisedCreatures;
    // Every item ever held. Spending one does not un-collect it.
    std::vector<SaveId> collectedItems;
    // Each SPECIES' deepest Dive, as parallel runs, where bestDeepWebDepth is one pet's own.
    std::vector<SaveId> speciesDiveIds;
    std::vector<int32_t> speciesDiveDepths;

    // The CANT. Spendable is captured less spent, so there is no third number to keep in step.
    int32_t handshakesSeen = 0;       // lifetime unique handshakes captured (SHAKES)
    int32_t shakesSpent = 0;
    uint32_t cantSigils = 0;          // bit i = the letter 'A'+i reads plain
    std::vector<SaveFlagLock> flagLocks;
};

// What a save keeps of the Settings record (Settings::saved / Settings::loaded): the
// device's preferences. Grouped here in memory only, as SaveOperator is.
struct SaveSettings {
    int32_t brightness = kBrightnessDefault;   // 0..kBrightnessLevels-1
    // The colour set's NAME (kPalThemeNames), empty for the base set. Its index is the JSON's row
    // order, and a set inserted above would restyle every device that chose the one below.
    char theme[kSaveIdCap] = {0};
    uint8_t uiMode = 0;        // UiMode
    uint8_t careAlerts = 1;    // the carousel's "!" marks
    uint8_t soundMode = 2;     // SoundMode::Off
    uint8_t volume = kVolumeDefault;
    uint8_t exploreSound = 1;  // the walk's SOUND row

    // The radio consents, each its own: listening, serving the 'Pedia, and BROADCASTING who the
    // operator is are not the same thing to agree to.
    uint8_t netScanEnabled = 0;
    uint8_t auditCaptureEnabled = 0;   // written after the log, where it has always been
    uint8_t apEnabled = 0;
    uint8_t linkMode = 0;      // LinkMode (core/net/link_watch.h)
};

// What a save keeps of the arena run (TourneyRun::saved / TourneyRun::loaded): the whole bracket,
// because every entrant is derived from the seed (core/model/tournament.h).
struct SaveTourney {
    uint32_t seed = 0;     // 0 = no run
    uint8_t alive = 0;     // a bit per original slot
    uint8_t round = 0;     // 0-based
    uint8_t phase = 0;     // TourneyPhase
};

// The full snapshot. Defaults describe an empty save (no active pet).
struct SaveData {
    // The active pet, in the rack's record (Pet::stored / Pet::thawed), so the Pet has
    // one save mapping. An empty id is a save vacated by an ARCH Store.
    SaveStoredPet active;
    SaveArmedPet activeArmed;
    SaveOperator op;
    SaveSettings settings;
    // kFirmwareVersionCode of the build that wrote this blob; 0 = one from before it was kept. A
    // boot that reads a lower code than its own has just been updated.
    uint32_t firmwareCode = 0;

    std::vector<SaveStack> items;
    std::vector<SaveLogEntry> log;    // chronological, oldest first

    // The newest kHandshakeDedupSaveCap of the 48-bit BSSIDs SHAKES has already counted: the
    // fallback for a device with no card, which holds them all (core/net/handshake_ledger.h).
    std::vector<uint64_t> seenHandshakeBssids;

    SaveTourney tourney;
    uint64_t heldFlag = 0;   // the held handshake flag's BSSID, 0 = none
};

// One mod's spares in SaveOperator::ownedModCounts, by ModDef::wire: a nibble each, even wires in
// the low one, so 0 to kModCopyCapMax. A wire past the end is none held.
inline int saveModCount(const std::vector<uint8_t>& packed, int wire) {
    if (wire < 0) return 0;
    const size_t byte = static_cast<size_t>(wire) / 2;
    if (byte >= packed.size()) return 0;
    return (wire & 1) ? (packed[byte] >> 4) : (packed[byte] & 0x0F);
}

// Set one mod's count, growing `packed` to reach it. A count above 15 clamps, so it cannot spill
// into the neighbouring mod's nibble.
inline void saveSetModCount(std::vector<uint8_t>& packed, int wire, int count) {
    if (wire < 0 || count <= 0) return;
    if (count > 15) count = 15;
    const size_t byte = static_cast<size_t>(wire) / 2;
    if (byte >= packed.size()) packed.resize(byte + 1, 0);
    if (wire & 1) packed[byte] = static_cast<uint8_t>((packed[byte] & 0x0F) | (count << 4));
    else          packed[byte] = static_cast<uint8_t>((packed[byte] & 0xF0) | count);
}

// Encode `data` into the on-disk blob, replacing whatever `out` held and keeping the capacity it
// already has, so the device allocates a blob's room once (Game::persistSave).
void serializeSaveInto(const SaveData& data, std::vector<uint8_t>& out);

std::vector<uint8_t> serializeSave(const SaveData& data);

// False, and `out` left at its defaults, for a blob that is empty, foreign, too old or cut short.
// One from a newer build is read as far as this one knows.
bool deserializeSave(const std::vector<uint8_t>& blob, SaveData& out);

} // namespace mal
