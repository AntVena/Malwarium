// game.h: top-level engine state machine + render entry point.
// The carousel frames the living area, always. A and C put the cursor on a slot, B enters its
// submenu (L2) and then a detail page (L3), and the modals preempt the whole tree. Each screen is a
// type of its own (core/app/game/*_screen.h) that asks for what it needs through a Host this
// implements.
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "tunables.h"
#include "core/app/game_rig_shop.h"
#include "core/app/nav.h"
#include "core/app/operator.h"
#include "core/app/player.h"
#include "core/app/settings.h"
#include "core/app/game/achievement_banner.h"
#include "core/app/game/arcade_screen.h"
#include "core/app/game/arch_screen.h"
#include "core/app/game/fx_clock.h"
#include "core/app/game/rank_up_notice.h"
#include "core/app/game/cfg_menu.h"
#include "core/app/game/arena_screen.h"
#include "core/app/game/away_digest_screen.h"
#include "core/app/game/chapters_screen.h"
#include "core/app/game/chroma_screen.h"
#include "core/app/game/crew_screen.h"
#include "core/app/game/decryption_screen.h"
#include "core/app/game/cryptogram_screen.h"
#include "core/app/game/csf_screen.h"
#include "core/app/game/device_status.h"
#include "core/app/game/egg_pick_screen.h"
#include "core/app/game/evolve_screen.h"
#include "core/app/game/expl_screen.h"
#include "core/app/game/explore_control_screen.h"
#include "core/app/game/feeding_screen.h"
#include "core/app/game/fight_screen.h"
#include "core/app/game/fragger_screen.h"
#include "core/app/game/game_brief_screen.h"
#include "core/app/game/hacker_screen.h"
#include "core/app/game/hatch_reveal_screen.h"
#include "core/app/game/held_buttons.h"
#include "core/app/game/home_habitat.h"
#include "core/app/game/inline_confirm.h"
#include "core/app/game/gear_prep_screen.h"
#include "core/app/game/item_offer_screen.h"
#include "core/app/game/isolation_screen.h"
#include "core/app/game/items_menu.h"
#include "core/app/game/line_select_screen.h"
#include "core/app/game/link_play.h"
#include "core/app/game/link_screen.h"
#include "core/app/game/lockout_screen.h"
#include "core/app/game/loadout_screen.h"
#include "core/app/game/maint_screen.h"
#include "core/app/game/merge_screen.h"
#include "core/app/game/post_encounter_screen.h"
#include "core/app/game/shiboleet_screen.h"
#include "core/app/game/peers_screen.h"
#include "core/app/game/shop_screen.h"
#include "core/app/game/rig_shop_screen.h"
#include "core/app/game/save_schedule.h"
#include "core/app/game/stat_picker_screen.h"
#include "core/app/game/stat_reader.h"
#include "core/app/game/stacker_screen.h"
#include "core/app/game/story_reader.h"
#include "core/app/game/warp_picker_screen.h"
#include "core/app/game/wifi_screen.h"
#include "core/app/game/tip_card_screen.h"
#include "core/app/game/update_job.h"
#include "core/app/game/vault_screen.h"
#include "core/device/net_status.h"
#include "core/net/airwaves.h"
#include "core/device/update_status.h"
#include "core/device/power_status.h"
#include "core/device/radio_status.h"
#include "core/device/sd_status.h"
#include "core/content/areas/area_defs.h"
#include "core/content/content_arcade.h"    // kArcadeMaxCabinets bounds the arcade tallies
#include "core/content/content_passives.h"
#include "core/content/content_quotes.h"    // QuoteReward: the Decryptogram prize
#include "core/content/content_riddles.h"   // kRiddleReplies sizes the shown reply order
#include "core/content/defs.h"
#include "core/content/effect_text.h"
#include "core/content/registry.h"
#include "core/model/cant.h"                // SigilSet / CantCipher: the guardian's tongue
#include "core/model/combat.h"
#include "core/model/combat_enemy.h"
#include "core/model/wild_roster.h"
#include "core/model/cryptogram.h"
#include "core/model/cryptogram_run.h"
#include "core/model/arcade_run.h"
#include "core/model/egg_pick.h"
#include "core/model/bandwidth_pool.h"
#include "core/model/explore_walk.h"
#include "core/model/feeding.h"
#include "core/model/maint_run.h"
#include "core/model/fight.h"
#include "core/model/gauntlet_run.h"
#include "core/model/tourney_run.h"
#include "core/model/disk_decryption.h"
#include "core/model/event_log.h"
#include "core/model/flock.h"          // the guardian's body: a boids swarm, not a sheet
#include "core/model/hacker_rank.h"
#include "core/model/idle_camo.h"
#include "core/model/idle_disguise.h"
#include "core/model/idle_feeding.h"
#include "core/model/idle_lure.h"
#include "core/model/idle_mimic.h"
#include "core/model/idle_vanish.h"
#include "core/model/idle_fork.h"
#include "core/model/idle_harvest.h"
#include "core/model/idle_relay.h"
#include "core/model/idle_wander.h"
#include "core/model/inventory.h"
#include "core/model/lcg.h"
#include "core/model/loadout.h"
#include "core/model/move_loadout.h"
#include "core/model/pet.h"
#include "core/model/shiboleet_meeting.h"
#include "core/model/pet_model.h"
#include "core/model/pet_upgrades.h"
#include "core/model/save.h"
#include "core/model/shop.h"
#include "core/model/chromatophore.h"
#include "core/model/isolation.h"
#include "core/model/fragger.h"
#include "core/model/stacker.h"
#include "core/model/story_run.h"
#include "core/model/tournament.h"
#include "core/model/wifi_event.h"
#include "core/net/audit_capture.h"
#include "core/net/handshake_ledger.h"
#include "core/net/network_ledger.h"
#include "core/net/link_watch.h"
#include "core/net/network_sightings.h"
#include "core/net/peer_sightings.h"
#include "core/net/peer_ledger.h"
#include "core/net/pvp_link.h"
#include "core/render/scene_id.h"
#include "core/render/camo.h"          // CamoTarget: the FX_CAMO state the tick keeps
#include "core/render/framebuffer.h"
// ui_state.h ONLY, never a core/ui/*_screen.h: every TU in the engine includes this header, and
// Game draws nothing itself.
#include "core/ui/achievement_plate.h"
#include "core/ui/buff_row.h"
#include "core/ui/ui_state.h"
#include "core/device/platform.h"

namespace mal {

enum class ExploreBadgeMode;   // core/ui/walk_screens.h

struct SpriteData;
struct ProseRow;
struct PlayHud;

// How a Game starts: at the first boot's Decryption Hatch, or on a raised pet (tests and dev).
enum class StartMode { FreshHatch, Hatched };

class Game : private RigShopHost, private ItemsHost, private StatReaderHost,
             private FightScreenHost, private VaultHost,
             private ArcadeHost, private CrewHost, public ArenaHost,
             private MergeHost, private PeersHost, private ChaptersHost,
             private MaintHost, private ShopHost, private TipCardHost, private ArchHost,
             private CfgHost, private LoadoutHost, public LinkHost,
             private StoryReaderHost, private ExplHost,
             private ExploreControlHost, private WifiHost,
             private PostEncounterHost, private AwayDigestHost,
             private ShiboleetHost, private WarpPickerHost,
             private StatPickerHost, private ItemOfferHost, private GearPrepHost,
             private FeedingHost,
             private LineSelectHost, private EggPickHost, private HatchRevealHost,
             private EvolveHost, private CsfHost, private StackerHost, private HomeHost,
             private FraggerHost, private IsolationHost, private ChromaHost,
             private DecryptionHost, private CryptogramHost, private LockoutHost,
             private HackerHost {
public:
    // `hatchedCreature` is the pet a Hatched start installs. `store` keeps the save: a non-empty
    // one boots onto what it holds, ignoring `mode`, and nullptr keeps nothing.
    // `seed` starts every roll the game makes, the first egg's board included. A platform passes
    // true randomness, or every device would roll the same luck on every boot; the default is for
    // gates, which need a run to repeat.
    explicit Game(StartMode mode = StartMode::FreshHatch,
                  const char* hatchedCreature = "paypup",
                  ISaveStore* store = nullptr,
                  uint32_t seed = 0x9e3779b9u);

    using Nav = mal::Nav;   // core/app/nav.h

    // Which slice of the DECRYPTOGRAM pool a roll may land in. The VAULT wants an unsolved quote
    // or, once there are none, a solved one to re-run; the arcade cabinet only ever a solved one.
    enum class QuotePick : uint8_t { Unsolved, SolvedOnly, Any };

    bool tick(uint32_t nowMs);
    void onButton(const ButtonEvent& ev);
    void render(Framebuffer& fb) const;

    // --- Inspection (tests / debug / host) ---------------------------------
    // A gesture over the resting pet (core/ui/emote.h), `beat` heartbeats in.
    void playEmote(Emote e, int beat = 0) { home_.emote(e, beat); }
    void cueEmote(Emote e) { home_.cue(e); }
    // Seat any creature as the pet, so a look can be judged across the whole roster.
    void wearCreature(const char* id) {
        if (const CreatureDef* c = registry_.creature(id)) installPet(c);
    }
    PetModel& model() { return player_.pet.model; }
    const PetModel& model() const { return player_.pet.model; }
    Inventory& inventory() { return player_.bag; }
    const Inventory& inventory() const override { return player_.bag; }
    const EventLog& log() const { return log_; }
    // The two halves the MODS screen reads together.
    ModHoldings modHoldings() const override { return {player_.pet.mods, player_.op.modPool}; }
    // The kind this slot was stamped with when it unlocked (Pet::settleSlots), or Unset.
    SlotKind slotKind(int slot) const {
        return (slot >= 0 && slot < kMaxMoveSlots) ? player_.pet.slotKinds[slot] : SlotKind::Unset;
    }
    MoveDef::Kind slotRequiredKind(int slot) const override { return player_.pet.slotTakes(slot); }
    const ContentRegistry& content() const override { return registry_; }
    const Combat& combat() const { return fight_.combat; }
    // The current fight, or the last one after it ends (core/model/fight.h).
    const Fight& fight() const { return fight_; }
    // The boss gauntlet in play, or nullptr between gauntlets.
    const GauntletRun* gauntlet() const { return gauntlet_ ? &*gauntlet_ : nullptr; }
    // Earned points in a LevelStat. They sum to the pet's level.
    int levelStatPoint(int i) const override {
        return (i >= 0 && i < kLevelStatCount) ? player_.pet.statPoints[i] : 0;
    }
    int bandwidth() const override { return bandwidth_.level(); }   // core/model/bandwidth_pool.h
    int bandwidthMax() const override {
        return kBandwidthMax + player_.op.rig.level[kRigRowBandwidth] * kBandwidthUpgradeStep;
    }
    // Minutes awake per +1 Bandwidth: the shared interval less what this pet has been fed
    // (Tiramisudo).
    uint32_t bandwidthRegenMinutes() const {
        const uint32_t bonus = static_cast<uint32_t>(player_.pet.upgrades.bandwidthRegenMin);
        return bonus >= kBandwidthRegenMinutesPerPoint - kBandwidthRegenMinutesFloor
                   ? kBandwidthRegenMinutesFloor
                   : kBandwidthRegenMinutesPerPoint - bonus;
    }
    // The Link Aggregator: a regen tick pays a PERCENTAGE of the hole instead of a flat point
    // (BandwidthPool::tickAmount).
    bool linkAggregatorUnlocked() const {
        return player_.op.rig.level[kRigRowLinkAggregator] > 0;
    }
    PetLifetimeGates petLifetimeGates() const override {
        const PetGrants& grants = player_.pet.grants;
        return {player_.pet.upgrades, grants.yubiSpent,
                grants.restorePoint != RestorePoint::Unused};
    }
    // Has THIS pet already spent `d`'s once-per-lifetime effect (itemIsOncePerPetLifetime)? False
    // for a row that has none.
    bool lifetimeItemSpent(const ItemDef& d) const;
    // Shaves the most a fight can add in fatigue (Game::applyBattleFatigue)...
    uint8_t fragAmountTier() const {
        return static_cast<uint8_t>(player_.op.rig.level[kRigRowFragReduce]);
    }
    // ...and this one, the chance that it adds any.
    uint8_t fragTriggerTier() const {
        return static_cast<uint8_t>(player_.op.rig.level[kRigRowFragTrigger]);
    }
    // The ITEMS hold-B filter cycle, and the VAULT's hold-B bulk open.
    bool itemTabsUnlocked() const override { return player_.op.rig.level[kRigRowItemTabs] > 0; }
    bool bulkOpenUnlocked() const override { return player_.op.rig.level[kRigRowBulkOpen] > 0; }
    // ITEMS opens on the category tiles (ItemsView::Picker), and hold-B's cycle steps up to the
    // finer category axis.
    bool itemPickerUnlocked() const override { return player_.op.rig.level[kRigRowItemPicker] > 0; }
    // The MRG carousel slot. Each recipe is still won off a Decryptogram.
    bool mergeHubUnlocked() const { return player_.op.rig.level[kRigRowMergeHub] > 0; }

    // --- SERVICES: the owned rows that run on their own, and their switches ---------
    // Which are owned, running and at ASK is RigAccount's to say (core/app/operator.h).
    // Flip one owned service, or step an askable one YES -> ASK -> NO -> YES. Inert on any other
    // row.
    void toggleRigService(int row) override;
    // How many spare copies of ONE mod the pool holds. Every grant runs through it.
    int modStorageCap() const override {
        return modCopyCap(player_.op.rig.level[kRigRowModStorage]);
    }
    const Operator& operatorRecord() const override { return player_.op; }
    // The two records, mutable, for a gate or a dump staging what play reaches only over many
    // sessions. Game's own code writes player_ directly.
    Operator& liveOperator() { return player_.op; }
    Pet& livePet() { return player_.pet; }
    const Settings& settingsRecord() const override { return settings_; }
    int rackSlots() const override { return kRackSlots + player_.op.rig.level[kRigRowRackSlot]; }
    int combatBitsBonusPct() const {
        return player_.op.rig.level[kRigRowScraping] * kScrapingClusterPctPerLevel;
    }
    int cacheBitsBonusPct() const {
        return player_.op.rig.level[kRigRowDataMining] * kDataMiningPctPerLevel;
    }
    int applyCombatBitsBonus(int bits) const {
        return applyBonusPct(bits, combatBitsBonusPct());
    }
    int applyCacheBitsBonus(int bits) const {
        return applyBonusPct(bits, cacheBitsBonusPct());
    }
    // The Hunger that Passive XP Farming still counts above.
    int hungerXpThreshold() const {
        return kHungerXpBaseThreshold -
            player_.op.rig.level[kRigRowHungerXpWindow] * kHungerXpWindowStepPct;
    }
    // Well-Fed XP Boost: a fed pet fights sharper. 0 below combatXpWindowThreshold().
    int combatXpBonusPct() const {
        if (!player_.pet.creature || player_.pet.model.hunger() < combatXpWindowThreshold())
            return 0;
        return player_.op.rig.level[kRigRowCombatXpPct] * kCombatXpPctPerLevel;
    }
    int combatXpWindowThreshold() const {
        return kCombatXpBaseThreshold -
            player_.op.rig.level[kRigRowCombatXpWindow] * kCombatXpWindowStepPct;
    }
    // For real fights only: a Sinkhole bypass and a Wi-Fi discovery pay their XP without it.
    int applyCombatXpBonus(int xp) const {
        return applyBonusPct(xp, combatXpBonusPct());
    }
    // Which top-level face is showing. A+C flips them.
    enum class Face { Pet, Hacker };
    Face face() const { return face_; }
    // The walk (core/model/explore_walk.h): in play, or the last one, inactive.
    const ExploreWalk& exploreWalk() const override { return walk_; }
    // What a WILD WIN on the armed rung pays right now, as a percentage of the flat base
    // (kWildWinXpReward), with everything that scales it folded in: 100 is a level-matched fight,
    // and under it the pet has outgrown the rung. The walk's A+C overlay shows it.
    int exploreXpEfficiencyPct() const override;
    // What ONE wild win in `sector` pays before the level difference scales it: the flat base, or
    // an endless zone's own share of it (EndlessPay::xpPct).
    static int wildWinXpBase(int sector);
    // The name of the area or zone last walked: a Wi-Fi event's banner.
    const char* walkSectorName() const override;
    ExploreBadgeMode exploreBadgeMode() const;
    // The ROCK THE DOCK bracket in play (core/model/tourney_run.h), verdict included, or null.
    const TourneyRun* tourneyRun() const override { return tourney_ ? &*tourney_ : nullptr; }
    // Is a game's mid-play RULES overlay open?
    bool gameBriefOpen() const override { return gameBrief_.isOpen(); }
    const GameBriefScreen& gameBrief() const { return gameBrief_; }
    std::vector<ProseRow> gameBriefRows() const;

    // --- One-time onboarding tips (game_onboard.cpp) ---------------------------
    // Taught once per operator, so a new egg does not repeat the button lesson.
    bool tipSeen(Tip t) const;
    void markTipSeen(Tip t);
    // Which carousel slots the pet needs visited right now, as drawCarousel's masks (bit i =
    // carouselSlots()[i]): ITEMS for Hunger, MAINT for Fragmentation or a Replication Ghost, GAMES
    // for Happiness. `urgent` is the subset in the Critical band. An egg needs nothing.
    void careAttention(unsigned& attention, unsigned& urgent) const;
    // Does the bag hold anything that resolves a Lockout (itemResolvesLockout)?
    bool lockoutFoodHeld() const override;
    // How much of a failing pet's kCsfDyingGraceMs window is left, or -1 when it is not failing
    // (5/5 errors).
    int32_t failingLeftMs() const override;
    // Is there a Yubi-Cookie in the bag this pet can still eat (once per pet)?
    bool yubiReady() const override;
    // Would eating it SAVE this pet right now? Offered only then: anywhere else the one cookie a
    // pet gets would be spent on an error it can live with.
    bool yubiWouldSave() const { return failingLeftMs() >= 0 && yubiReady(); }
    // Feed it, through the real Use path. Callers ask yubiWouldSave first.
    void feedYubiToSave();
    std::vector<ProseRow> tipCardRows() const;
    // CFG > DEVICE > TIPS: the cards this device has shown, to read again. One not yet shown is not
    // listed, so the list never spoils it.
    std::vector<Tip> replayableTips() const override;
    static const char* tipTitle(Tip t);
    // WHILE YOU WERE AWAY (game/away_digest_screen.h): what happened since the last press, shown on
    // the first one after kAwayDigestMs of powered-on quiet if anything did.
    const AwayTally& awayTally() const override { return away_; }
    std::vector<AwayRow> awayRows() const {
        return AwayDigestScreen::rows(away_, player_.pet.model.careMistakes());
    }
    // The chance, 0..100, that a QUICK defrag or an AV scan fails at the current Fragmentation.
    int maintFailPct() const override;
    // Whether `method` would run `kind` now, or what stops it (core/model/maint_rules.h).
    MaintAnswer maintAnswer(MaintKind kind, MaintMethod method) const override;
    // --- STORY (game_story.cpp) ---
    // The chapter the reader is showing, or nullptr. Not named storyChapter: that is the content
    // lookup by sector and beat (core/content/story.h).
    const StoryChapterDef* currentStoryChapter() const {
        return story_ ? story_->chapter : nullptr;
    }
    // The chapter being read (core/model/story_run.h), or null with none open.
    const StoryRun* storyRun() const override { return story_ ? &*story_ : nullptr; }
    // Kept per device, so a new egg does not replay the premise.
    bool storyRead(const StoryChapterDef* chapter) const;
    // How many chapters the walk has written so far.
    int storyChapterCount() const override;
    // Which of the rival's moves beating it could teach this pet, a bit per index into its kit: the
    // KIT page's marks and the outro both read it. Empty in any fight that cannot teach.
    uint32_t rivalTeachableMoveMask() const;
    bool rivalFieldsUnknownMove() const { return rivalTeachableMoveMask() != 0; }
    // Whether the fight on screen closes with a dissolve over the beaten rival (CombatOutro).
    bool combatOutroEligible() const override;
    // How many moves this pet could still learn in a zone: its move pool (core/model/move_pools.h)
    // under the drop roll's own filter (moveIsTeachable), so it never promises a move the roll
    // would refuse. 0 with no pet. The EXPL list shows it, or a cleared area would look like one
    // with nothing left to give.
    int areaMovesToLearn(int area) const override;
    // What the GAUNTLET can teach, not its area: five boss rounds and the area boss's own move.
    int areaGauntletMovesToLearn(int area) const override;
    int subAreaMovesToLearn(int area, int sub) const override;
    int endlessMovesToLearn(int zone) const override;
    // The open Wi-Fi event (core/model/wifi_event.h), or null with none.
    const WifiEvent* wifiEvent() const override { return wifi_ ? &*wifi_ : nullptr; }
    const NetworkSightings& networkSightings() const override { return air_.networks(); }
    // The shop the player is in (core/model/shop.h), or null with none.
    const Shop* shop() const override { return openShop_.get(); }
    ShopperHoldings shopperHoldings() const override {
        return {player_.op.bits, player_.bag, player_.op.modPool, modStorageCap()};
    }
    // The shop's answer for the SELECTED row, in the words the screen prints.
    const char* shopStatusLine() const { return shop_.statusLine(*this); }

    // What the device tier last reported about the hardware, and the requests the CFG
    // pages leave for it (game/device_status.h).
    const DeviceStatus& deviceStatus() const override { return device_; }

    // Pushed from the platform tier: the ADC and CHG_STAT.
    void setPowerStatus(const PowerStatus& p) {
        if (device_.setPower(p, nowMs_)) dirty_ = true;
    }

    // The largest single allocation the platform could satisfy right now; 0 means nobody said, and
    // never blocks a save.
    // A save is the biggest allocation the engine makes and fires off a timer, so it can land while
    // the audit capture holds ~70KB. With exceptions off, a bad_alloc RESETS THE DEVICE, so it can
    // only be avoided. A probe rather than a pushed reading because a save allocates in two stages,
    // and a sample is stale by the second.
    using HeapProbe = uint32_t (*)();
    void setHeapProbe(HeapProbe p) { heapProbe_ = p; }
    uint32_t heapHeadroom() const { return heapProbe_ ? heapProbe_() : 0; }

    bool saveHasHeadroom() const {
        const uint32_t h = heapHeadroom();
        return h == 0 || h >= saveHeapFloor();
    }

    // A save into the buffer Game already owns only needs working room for the SaveData; one that
    // still has to size it needs the whole reservation in one piece.
    uint32_t saveHeapFloor() const {
        return save_.bufferReady() ? kSaveHeapFloorBytes : kSaveGrowHeapFloorBytes;
    }

    const SaveSchedule& saveSchedule() const { return save_; }

    // Pushed at boot and after a re-check or a format.
    void setSdStatus(const SdStatus& s) {
        device_.setSd(s, nowMs_);
        dirty_ = true;
    }
    // The idle screen's transient "card mounted" flash.
    bool sdIconVisible() const { return device_.sdIconVisible(nowMs_); }

    // The idle screen's capture badge, or false with capture off: "ARM" (listening), "HOT <s>s"
    // (the broadcast window), "COOL <s>s" (the re-arm cooldown, radio off).
    bool captureBadge(char* out, unsigned n) const;

    // How many text lines the explore status takes in the idle screen's top-left corner. Not a
    // fixed three: a flavor line that names an item can need a second line. The SD flash and the
    // armed-buff row start below it.
    int exploreStatusLines() const;
    int habitatStatusTop() const;

    // The device tier sees each request in deviceStatus(), acts, and clears it.
    void requestSdRecheck() override { device_.requestSdRecheck(); }
    void clearSdRecheck() { device_.clearSdRecheck(); }

    // FORMAT SD: the device tier stands down everything with a file open, formats the card FAT32,
    // remounts it, pushes setSdStatus() and answers finishSdFormat(). A tier with no card answers
    // false. Refused here while something writes to the card, whoever asks.
    void requestSdFormat() override {
        if (sdCardUse() == SdCardUse::Busy) return;
        device_.requestSdFormat();
        dirty_ = true;
    }
    // An update job writes its download to the card.
    SdCardUse sdCardUse() const override {
        return update_.live() ? SdCardUse::Busy : SdCardUse::Free;
    }
    void finishSdFormat(bool ok) {
        device_.finishSdFormat(ok);
        dirty_ = true;
    }

    // TRAVEL MODE: the device tier powers the radio down, lands a save and deep-sleeps until the
    // wake chord. That wake is a reset, and every engine clock is reboot-safe already: rebased on
    // load, kept as a REMAINING count, or anchored on lifetimeUptimeMs(), so time asleep is never
    // credited.
    // Latched, since the device tier may have to hold it: an OTA image on trial commits first.
    void requestTravelSleep() override {
        device_.requestTravelSleep();
        dirty_ = true;
    }
    void clearTravelSleep() {
        device_.clearTravelSleep();
        dirty_ = true;
    }

    // Write the current state now, dirty or not: passive decay moves the model without marking it,
    // and this is asked when RAM is about to go (a deep sleep is a reset). False means the write
    // did not land, and the caller must stay awake and ask again.
    bool saveNow() override;

    // Which consent holds the radio, from the arbiter.
    void setRadioOwner(RadioOwner o) {
        if (device_.setRadioOwner(o)) dirty_ = true;
    }

    // The screens that arm a radio by being open. Derived from nav rather than latched, so none can
    // be left stuck on.
    bool crewScreenOpen() const {
        return face_ == Face::Hacker && nav_ == Nav::Submenu &&
               enteredHackerId() == HackerSlotId::Crew;
    }
    // Either home for the home-network picker: CREW, or CFG's LINK MODE.
    bool netPickerOpen() const { return crewScreenOpen() || cfgPageUp(CfgScreen::HomeNet); }
    // What the scan should do right now, as opposed to the player's persisted opt-in: it also runs
    // while the picker is up, so choosing a network needs no detour to arm it. The handshake
    // CAPTURE opt-in stays strictly explicit, and the RadioArbiter still decides who owns the
    // radio.
    bool radioScanWanted() const { return settings_.netScan || netPickerOpen(); }

    bool peersScreenOpen() const {
        return face_ == Face::Hacker && nav_ == Nav::Submenu &&
               enteredHackerId() == HackerSlotId::Peers;
    }
    bool linkScreenOpen() const override {
        return face_ == Face::Hacker && nav_ == Nav::Submenu &&
               enteredHackerId() == HackerSlotId::Link;
    }
    // What LINK should do right now, as opposed to its persisted opt-in: PEERS and LINK announce
    // while open, since two people are holding their devices together, and so does a duel in
    // flight, whose handshake and BYE both need the air. Consenting to the scan is consenting to
    // listen; this BROADCASTS the operator's tag, pet and crew.
    bool linkWanted() const {
        return linkOn() || peersScreenOpen() || linkScreenOpen() || linkPlay_.live() ||
               linkPlay_.catchable(*this);
    }
    // LINK announcing in the background: switched on, or a RESPONSIVE watch that has woken.
    bool linkOn() const {
        return settings_.link == LinkMode::On ||
               (settings_.link == LinkMode::Responsive && air_.watch().awake());
    }
    // Whether LINK should hold the radio in the FOREGROUND (the arbiter's Link owner) rather than
    // ride the scan's ambient window: something is waiting on frames right now, or RESPONSIVE is
    // taking a listen (silent: linkWanted stays false).
    bool linkForegroundWanted() const {
        return peersScreenOpen() || linkScreenOpen() || linkPlay_.live() ||
               linkPlay_.catchable(*this) || air_.watch().listening();
    }
    // The menu's idle collapse and the device's panel sleep both wait on this: on these the usual
    // timers would power down the radio the operator is watching. A live duel counts, since neither
    // screen may sleep mid-round, and so does a running update job.
    bool radioScreenOpen() const {
        return netPickerOpen() || peersScreenOpen() || linkScreenOpen() ||
               linkPlay_.live() || netConnectWanted();
    }
    void setLinkMode(LinkMode m) override;

    // Whether a home network is STORED. Just a bool: the engine must never hold, render or
    // serialise the credentials (platform/esp32/net_credentials.h).
    void setNetProvisioned(bool on) {
        if (device_.setNetProvisioned(on)) dirty_ = true;
    }

    // The setup portal has just stored a network. The portal goes on presenting itself
    // while the last join stands as failed (setupWanted), and that one was the old network's.
    void networkStored() {
        update_.forgetNet();
        setNetProvisioned(true);
    }

    // The device joins a network for exactly as long as an operator-started job needs it, with no
    // permission that outlives the job. Latched rather than derived from nav: a fetch that died
    // when the menu collapsed could never finish.
    bool netConnectWanted() const override { return device_.netProvisioned() && update_.live(); }
    void setNetStatus(const NetStatus& s) {
        update_.reportNet(s);
        dirty_ = true;
    }

    // Whether this device knows WHERE to check (platform/esp32/update_source.h).
    void setUpdateSourceKnown(bool on) {
        if (update_.setSourceKnown(on)) dirty_ = true;
    }

    // The address itself, for display only: the engine never fetches.
    void setUpdateManifestUrl(const char* url) {
        if (update_.setManifestUrl(url)) dirty_ = true;
    }

    void setFirmwareVersion(const char* v) { device_.setFirmwareVersion(v); }
    // The web bundle the platform tier read off the card (DeviceStatus::setWebBundleVersion).
    void setWebBundleVersion(const char* v) {
        if (device_.setWebBundleVersion(v)) dirty_ = true;
    }

    // A network to reach through and somewhere to look. Pressing the button is the consent, so
    // there is no other to arm first.
    bool updateCheckReady() const override {
        return device_.netProvisioned() && update_.sourceKnown();
    }

    // Ask what is published. The radio comes up for the job alone.
    void requestUpdateCheck() override {
        if (!updateCheckReady() || !update_.startCheck()) return;
        dirty_ = true;
    }

    // THE SECOND YES. A check only fills in what is available; this is the separate, explicit act
    // that writes something.
    void requestUpdateInstall(UpdateTarget t) override {
        if (!updateCheckReady() || !update_.startInstall(t)) return;
        dirty_ = true;
    }

    const UpdateJob& updateJob() const override { return update_; }

    // The device tier's reports on the live job. A terminal state ends it and hands the radio back.
    void setUpdateStatus(const UpdateStatus& s) {
        update_.report(s);
        dirty_ = true;
    }
    void setInstallStatus(const InstallStatus& s) {
        update_.report(s);
        dirty_ = true;
    }

    // LINK is on with no ambient airtime to use: it borrows the scan's radio-up window
    // (platform/esp32/net_link.h). REPORTED, never silently fixed: arming the scan from here would
    // grant a listening consent the operator didn't give.
    bool linkAmbientStarved() const override { return linkOn() && !settings_.netScan; }

    // What this device broadcasts about itself.
    PeerHello peerHello() const;

    // Note a HELLO heard from `mac`; a malformed one is dropped. A meeting is counted only where a
    // peer ARRIVES, so an hour beside someone is one meeting. True when a genuinely NEW operator
    // was met.
    bool registerPeer(const uint8_t* mac, const uint8_t* payload, size_t len);

    // Every known operator, the live ones first. Returns how many were written.
    int peerRows(PeerRow* rows, int max) const override {
        return air_.peerRows(rows, max, nowMs_);
    }

    // Duels and the handshake flag (game/link_play.h).
    LinkPlay& linkPlay() override { return linkPlay_; }
    const LinkPlay& linkPlay() const override { return linkPlay_; }
    // The device tier finished a sweep. One that failed proves nothing about what is in
    // range, so it only clears the ask (NetworkSightings::clearSweepAsk).
    void noteScanSweepDone();

    // This device's own radio MAC, which decides who hosts (pvpHostIsLocal). 0 on a host build,
    // where duels are inert.
    void setLocalRadioMac(const uint8_t* mac);

    // The 'Pedia's Access Point: while on it is the radio's TOP owner.
    void setApEnabled(bool on) override;

    bool captureEnabled() const override { return air_.capture().enabled(); }

    // The audit dial, off the two persisted opt-ins and the only way to move either.
    AuditMode auditMode() const override {
        return air_.capture().enabled() ? AuditMode::ScanCapture
             : settings_.netScan       ? AuditMode::Scan
                                       : AuditMode::Off;
    }
    void setAuditMode(AuditMode m) override;
    // Note a network the passive scan heard (every one, every sweep). It refreshes what is in range
    // and queues a reward for the walk's Wi-Fi event: nothing is credited until that pops it. One
    // newly ARRIVING also nudges an egg's hatch clock, since an egg cannot explore.
    // True if newly queued. `bssid` is 6 bytes, and an empty `ssid` falls back to a label made from
    // it.
    bool registerNetwork(const uint8_t* bssid, const char* ssid);
    // What the radio has heard, and who and what it knows (core/net/airwaves.h). Anything heard
    // comes in through the register* calls, which are what it is worth.
    Airwaves& airwaves() override { return air_; }
    const Airwaves& airwaves() const override { return air_; }
    // How many letters of the Cant this device can read (core/model/cant.h).
    int sigilsKnown() const { return sigilCount(player_.op.cant.sigils); }
    // The guardian meeting in progress, or the last one (core/model/shiboleet_meeting.h).
    const ShiboleetMeeting& shiboleetMeeting() const override { return shib_; }
    // What the guardian's body (FX_SWARM, core/render/swarm.h) is DOING, folded from where the
    // meeting has got to and how it came out.
    FlockMood guardianFlockMood() const;
    // Register a handshake the PASSIVE capture just wrote to the .pcap (no deauth, no inject). It
    // counts once per distinct BSSID: true if newly credited.
    bool registerHandshake(const uint8_t* bssid);
    Nav nav() const { return nav_; }
    CfgScreen cfgScreen() const { return cfg_.page(); }  // active CFG L3 (tests/inspection)

    // True while either QR page is up. A phone takes longer to read a code than the idle window, so
    // the panel's sleep and the menu's auto-defocus both wait.
    bool qrScreenActive() const {
        return cfgPageUp(CfgScreen::PediaQr) || cfgPageUp(CfgScreen::UpdateQr);
    }
    // True while the current screen animates FASTER than the ~4fps heartbeat, for which the device
    // raises the CPU clock. tickAnimClocks sets it from the gates that drive those cadences, so
    // there is no list of screens to keep in step.
    bool highFrameRate() const { return fastCadenceActive_; }
    // The CFG slot must be the one entered: CfgMenu keeps the page it last showed after the slot is
    // left.
    bool cfgPageUp(CfgScreen p) const {
        return nav_ == Nav::Detail && enteredId() == SubmenuId::Cfg && cfg_.page() == p;
    }
    // Bits cost of a Defrag now. An egg has nothing to defragment.
    int defragCost() const override {
        if (!player_.pet.creature || player_.pet.creature->stage == Stage::BootSector) return 0;
        return rigUpgradeCost(kDefragCostStart, player_.pet.defragCount, RigCostCurve::kLogStep);
    }
    // Null while there is no pet (hatch, or a Store-vacated save).
    const CreatureDef* pet() const { return player_.pet.creature; }
    const Pet& petRecord() const override { return player_.pet; }
    // What the home habitat animates around the resting pet (game/home_habitat.h).
    const HomeHabitat& home() const { return home_; }
    // How many ambient copies walk the habitat beside the pet: a raised worm's, and 0 for
    // everything else. Display only.
    int idleCompanionCount() const;
    // The hatch minigames, one per egg line, each played once as the egg is laid for a bonus off
    // its incubation clock: DISK DECRYPTION (Ransomware), the Clutch Pick (Phishing), the Isolation
    // Protocol (Worm) and the CHROMATOPHORE (Metamorphic). The rules are core/model's, the payouts
    // game_<name>.cpp's. None is saved: a reboot forfeits the bonus and leaves a normal egg.
    bool inDecryption() const { return nav_ == Nav::Decryption; }
    const DiskDecryption& decryption() const override { return decryption_; }
    // THE DECRYPTOGRAM (game_cryptogram.cpp): the quote board, launched by cashing one in at the
    // VAULT or, after kQuoteArcadeUnlockWins solves, from its own cabinet. Null with none in play.
    const CryptogramRun* cryptogramRun() const override {
        return cryptogramRun_ ? &*cryptogramRun_ : nullptr;
    }
    // An unsolved quote is left whose gate is met. Without one a cashed Decryptogram replays a
    // solved quote for Bits only.
    bool quotesLeftToWin() const;
    // The achievement gate and the solved standing together, so the VAULT and the cabinet agree
    // about the pool.
    bool quoteEligible(int i, QuotePick pick) const;
    bool inLineSelect() const { return nav_ == Nav::ModalLineSelect; }
    // What line-select may offer (EggLineDef::gatedBy)...
    std::vector<const EggLineDef*> availableEggLines() const override;
    bool eggLineUnlocked(const EggLineDef* line) const;
    // ...and which Process pets are in an egg's random hatch pool (CreatureDef::gatedBy).
    bool hatchProcessUnlocked(const CreatureDef* proc) const;
    // The last stretch of any incubation, where the chord cracks the shell so the player sees it
    // hatch.
    bool hatchRevealReady() const {
        return player_.pet.inEggPhase() && player_.pet.bootHatchRemainMs <= kHatchRevealMs;
    }
    int hatchRevealFrame() const { return hatchReveal_.frame(*this); }   // (tests)
    // Shave `ms` off the incubation clock (Pet::cutIncubation); a no-op with no egg.
    void accelerateEggHatch(uint32_t ms);

    // --- Clutch Pick (core/model/egg_pick.h) ---
    // With no pick on screen these read 0 / false.
    bool inEggPick() const { return nav_ == Nav::ModalEggPick; }
    int eggPickRound() const { return eggPick_ ? eggPick_->round : 0; }   // halvings committed
    int eggPickTargetSlot() const { return eggPick_ ? eggPick_->target : 0; }  // (tests)
    bool eggPickResolved() const { return eggPick_ && eggPick_->resolved; }   // reveal is up
    bool eggPickWon() const { return eggPick_ && eggPick_->won; }
    // False is a pick already lost: a miss resolves it on the turn it happens.
    bool eggPickTargetInSpan() const { return eggPick_ && eggPick_->targetInSpan(); }

    // --- GAMES (game_arcade.cpp) ---
    // The hatches' and the Defrag's minigames off their stakes, for a flat reward plus a skill
    // bonus (content_arcade.h). A live ArcadeRun changes only a board's payout and pacing.
    void startArcadeRun(int cabinet, ArcadeDifficulty dial) override;
    bool inArcadeRun() const override { return arcade_.has_value(); }
    // Lifetime tallies per roster row.
    int arcadePlays(int i) const override {
        return (i >= 0 && i < kArcadeMaxCabinets) ? player_.op.tallies.arcadePlays[i] : 0;
    }
    int arcadeWins(int i) const override {
        return (i >= 0 && i < kArcadeMaxCabinets) ? player_.op.tallies.arcadeWins[i] : 0;
    }
    // The best score ever. 0 forever at a win-or-lose cabinet.
    int arcadeBest(int i) const override {
        return (i >= 0 && i < kArcadeMaxCabinets) ? player_.op.tallies.arcadeBest[i] : 0;
    }
    // The MAINT process in play, on its board or its process screen, or nullptr.
    const MaintRun* maintRun() const override { return maint_ ? &*maint_ : nullptr; }
    ArcadeGameKind maintPlayedGame(MaintKind k) const override {
        return k == MaintKind::Defrag ? seams_.defragPlayedGame : seams_.avPlayedGame;
    }
    // A locked cabinet is absent from the GAMES list, not greyed.
    bool arcadeCabinetOffered(int i) const override;
    // The offered cabinets, in table order. Returns the count.
    int arcadeOfferedRows(int* out, int max) const override;

    const Isolation& isolation() const override { return isolation_; }

    const Chromatophore& chroma() const override { return chroma_; }
    // Who the CHROMATOPHORE paints: the pet if its family wears borrowed colours, else the
    // Metamorphic egg, so a cabinet has a plausible subject.
    const CreatureDef* chromaSubject() const override;

    int cursor() const { return cursor_; }      // focused carousel slot 0..7
    // How the carousel draws its slots: icons and label, icons, or text.
    void setUiMode(UiMode m) override;
    void cycleUiMode();
    // CFG > DEVICE > CARE ALERTS. Off hides the carousel's "!" marks and nothing else.
    void setCareAlerts(bool on) override;
    // Clamped to 0..kBrightnessLevels-1. The device tier drives the backlight off it.
    void setBrightness(int level) override;
    void setSoundMode(SoundMode m) override;
    void setVolume(int level) override;
    // The walk's A+C SOUND row: false mutes every Event cue an explore fight would play.
    void setExploreSound(bool on) override;
    void setSoundOut(ISoundOut* out) { soundOut_ = out; }
    void playSound(Sound s) override;
    // Ignores the SOUND mode on purpose: the VOLUME picker's sample.
    void previewVolume(int level) override;
    // The PAL_CORE colour set the interface is drawn in: an index into the generated theme table (0
    // = base), saved by NAME. setThemePick is the ONLY caller of setPalTheme, so the applied theme
    // and the stored one move together. It refuses a set this device has not unlocked.
    const char* themeName() const override;
    bool setThemePick(int index) override;
    // Whether a row of kThemes is unlocked. Derived, never stored (content_themes.h).
    bool themeRowUnlocked(int row) const;
    int themeRow() const override;
    // One bit per kThemes row.
    uint32_t themesUnlockedMask() const override;
    // STAT's countdown to the next boundary (Pet::nextStageInMs).
    bool hasNextEvolution() const { return player_.pet.hasNextStage(registry_); }
    uint32_t evolveRemainMs() const { return player_.pet.nextStageInMs(registry_, nowMs_); }
    int recordCount() const { return static_cast<int>(player_.op.arch.records.size()); }

    uint32_t nowMs() const override { return nowMs_; }
    uint32_t lifetimeUptimeMs() const override { return player_.op.uptimeBase + nowMs_; }
    // What a save right now would weigh, for the boot log to set against the partition's room.
    size_t saveBlobSizeBytes() const { return serializeSave(captureSave()).size(); }
    // 1 to kHackerTagMax of [A-Z0-9_]. False, changing nothing, on any other.
    bool setHackerTag(const char* s) override;
    int rackCount() const { return static_cast<int>(player_.op.arch.rack.size()); }
    // ArchScreen's reads that need the game to answer them, for the gates that drive ARCH.
    int archPickRowCount() const { return arch_.pickRowCount(*this); }
    int archRowCount() const { return arch_.rowCount(*this); }
    const char* archFocusedPetId() const { return arch_.focusedPetId(*this); }
    ArchSaleSheet archSaleSheet() const;

    // "NONE" with none equipped.
    const char* equippedTitleName() const override;

    // --- Crew + home network (game_crew.cpp) ---
    // The HOME NETWORK is the one the operator has designated as theirs to defend, and joinCrew
    // refuses without it.
    const CrewDef* activeCrew() const override { return crew(player_.op.crewIndex); }
    // `key` is a packed 48-bit BSSID; 0 clears it, and any crew that depended on it.
    void setHomeNetwork(uint64_t key, const char* name) override;
    // False, changing nothing, without a home network or for a row out of range.
    bool joinCrew(int index) override;
    void leaveCrew() override;

    // Every network the radio can hear RIGHT NOW, most-sighted first. Returns the count.
    int crewNetworkRows(CrewNetRow* rows, int max) const override {
        return air_.networkRows(rows, max, nowMs_);
    }

    // --- Achievements (game_achievements.cpp) ---
    // The catalogue is data (content_achievements.cpp), and a per-tick sweep compares each row's
    // progress against its goal. Only AchSeries::Event rows, whose event leaves no counter behind,
    // are fired by hand, through the `ach::` constants. Idempotent. Unlocking pays the row's
    // `rewards` and queues the home-screen banner.
    void unlockAchievement(const char* id);
    // The MIRROR: the pet facing its own species, over the LINK or in the arena.
    void noteMirrorMatch(const char* opponentCreatureId);
    bool hasAchievement(const char* id) const;
    bool hasAchievement(const AchievementDef& d) const {
        return player_.op.reveals.achEarned.has(d.wire);
    }
    // The player's live progress toward `d`. Its goal is achievementGoal (app/achievement_goals.h).
    int achValue(const AchievementDef& d) const;

    // The row whose banner is on screen right now, or nullptr. Only ever set while the pet face is
    // idle, so an announcement counts as seen only on the home screen.
    const AchievementDef* achBanner() const;
    const AchievementBanner& achievementBanner() const { return achBanner_; }
    // The egg line `d` unlocks, or nullptr. Asked of the roster (EggLineDef::gatedBy), so no
    // achievement row can be marked wrong. A new kind of egg is the one announcement with something
    // for the player to go and DO...
    const EggLineDef* achEggLineUnlocked(const AchievementDef& d) const;
    // ...so its banner holds until a button clears it, where any other retires itself.
    bool achBannerHeld() const;
    // The draw and the dwell both read the copy: how long it stays up depends on what it says.
    AchPlateCopy achBannerCopy() const;
    // Take the banner down and mark what it spoke for announced, and nothing earned since: that has
    // a banner of its own coming.
    void dismissAchievementBanner();
    // The rows earned but not yet announced, by wire.
    WireSet<kAchievementWireCap> achUnannounced() const;
    // A creature FACED IN COMBAT and never raised: a duel opponent or an arena rival. Wilds and
    // bosses are not on this roster (OperatorReveals::malbeastsSeen).
    void markCreatureSeen(const char* id);
    bool creatureSeen(const char* id) const;
    // A species RAISED, at every point a creature becomes this device's pet, and for good: one
    // evolved past leaves nothing holding it.
    void markCreatureRaised(const char* id);
    int speciesRaised() const {
        return static_cast<int>(player_.op.shelves.raisedCreatures.size());
    }

    int itemsCollected() const {
        return static_cast<int>(player_.op.shelves.collectedItems.size());
    }
    // The PET's palate, beside the operator's collection above. Each new pet starts it empty.
    bool petAteFood(const char* id) const;
    int petFoodsEaten() const { return static_cast<int>(player_.pet.foodsEaten.size()); }
    // Has the METHOD for this dish been won? Meeting a dish and knowing how to cook it are
    // independent.
    bool recipeKnown(const char* outputId) const;

    // --- Resets (CFG's Factory Reset; the host key and device dev gesture) ---
    // RESET PET: a fresh egg in place of the Pet record, over the same Operator.
    void resetToHatch() override;
    void executeFactoryReset(FactoryScope scope) override;
    // WIPE EVERYTHING's other half: what every pet reset leaves standing.
    void wipeDeviceProgress();
    // Each screen, read-only, for the gates: a screen answers for its own state.
    const StatReader& statReader() const { return stat_; }
    const FightScreen& fightScreen() const { return fightScreen_; }
    const RigShopScreen& rigShopScreen() const { return rigShop_; }
    const ShopScreen& shopScreen() const { return shop_; }
    const ArenaScreen& arenaScreen() const { return arena_; }
    const TipCardScreen& tipCardScreen() const { return tipCardScreen_; }
    const ShiboleetScreen& shiboleetScreen() const { return shiboleet_; }
    const CfgMenu& cfgMenu() const { return cfg_; }
    const LineSelectScreen& lineSelectScreen() const { return lineSelect_; }
    const ArcadeScreen& arcadeScreen() const { return arcadeScreen_; }
    const MaintScreen& maintScreen() const { return maintScreen_; }
    const ArchScreen& archScreen() const { return arch_; }
    const CrewScreen& crewScreen() const { return crew_; }
    const ItemsMenu& itemsMenu() const { return items_; }
    const ExplScreen& explScreen() const { return expl_; }
    const LoadoutScreen& loadoutScreen() const { return loadout_; }
    const VaultScreen& vaultScreen() const { return vault_; }
    StatSources statSources() const override;
    const Stacker& stacker() const override { return stacker_; }
    // Mutable so a gate can stage a lane (Fragger::place).
    Fragger& fragger() { return fragger_; }
    const Fragger& fragger() const override { return fragger_; }

    // On the awake-time clock, like the Backup Drive.
    bool patchBuffArmed() const {
        return player_.pet.armed.patchBuff.pending(lifetimeUptimeMs());
    }
    bool backupShieldArmed() const {
        return player_.pet.armed.backupShield.pending(lifetimeUptimeMs());
    }

    // A LOCKING device is in the port: a soak stretches the evolution boundary and a hold refuses
    // to reach it, and either takes nothing but an Eject-USB. The rest of the family never locks,
    // so there the most recently plugged in wins.
    bool usbPortLocked() const { return player_.pet.usb.soakFactor > 1 || player_.pet.usb.hold; }

    // An Eject-USB is refused on an empty port rather than thrown away.
    bool usbPortOccupied() const {
        return usbPortLocked() || player_.pet.armed.trojanDivert ||
               player_.pet.usb.branch != BranchOverride::None;
    }

    // The Eject-USB. Every slot is listed here, and nowhere else.
    void clearUsbPort() {
        player_.pet.armed.trojanDivert = false;
        player_.pet.usb.branch = BranchOverride::None;
        player_.pet.usb.soakFactor = 1;
        player_.pet.usb.hold = false;
    }

    // WHERE THE PET IS (core/render/scenes.h): where its occupant lives, and where this fight is
    // happening. SceneId::None is a real answer, a plain `paper` field.
    SceneId habitatScene() const;
    SceneId stageScene() const;

    // THE BACKGROUND AN OPERATOR CHOOSES (content/content_backgrounds.h). Owning one is DERIVED
    // from what the save already records.
    bool backgroundOwned(SceneId s) const override;
    // SceneId::None is AUTO: the pet decides. A pick the operator does not own is refused.
    bool setBackgroundPick(SceneId s) override;

    // --- Test seams: what play cannot reach in test time ---
    // A gate takes every other step the way play does, and stages a record through liveOperator() /
    // livePet(). These stand in for a world event, a roll or a clock a gate cannot wait out. The
    // host build's dev keys use them too.
    // Rolls: the shared LCG, a Stacker deal, a walk's flavor line and its win streak.
    void seedRng(uint32_t seed) { rng_ = seed; }
    // Re-deal at the dial's ground calls, so a gate can aim at known intruders.
    void dealStacker(uint32_t seed) { stacker_.reset(seed, stacker_.calls()); }
    // The longest line a walk step can roll, for a frame that must fit it. Explore mode
    // still has to be armed for anything to draw.
    void setWalkFlavor(const char* s);
    void setWalkStreak(int v) { walk_.streak = v < 0 ? 0 : v; }
    // A Defrag's success roll decided, through the real resolveMaint(): a failure
    // carries the frag penalty and the shielded care mistake.
    void forceDefragSuccess() { forceDefragOutcome(true); }
    void forceDefragFailure() { forceDefragOutcome(false); }
    // A fight against the Sim-Battle dummy, an unbeatable rival (a loss is certain, for
    // the stakes gates) or a chosen spec (a walk rolls whichever wild it meets).
    void startDummyFight(Combat::Stakes stakes);
    void startLethalFight(Combat::Stakes stakes);
    void startFightVs(const CombatEnemy& spec, Combat::Stakes stakes = Combat::Stakes::Safe);
    // The open bracket at a verdict, without the fights: every bout left won, or the next
    // one lost.
    void crownTourneyChampion();
    void eliminateFromTourney();
    //
    // Clocks: the stage timer, a pet raised to a level, meals, a full kit, the pool.
    // The Evolution boundary now, past the time/care gate. No-op without a successor.
    void forceEvolution();
    // A frozen pet on the ARCH rack. `combatLevel` lands as that many Power points, the
    // level == earned-points invariant a thawed pet is held to. No-op when full.
    void stockRack(const char* creatureId, int combatLevel = 0);
    // `n` dishes on the palate in roster order, the mark a meal makes.
    void tasteFoods(int n);
    // Every unlocked move and mod slot filled from the pet's own line: the kit only a
    // pet at the end of its line carries. Places mods without spending a spare.
    void fillLoadout();
    // The Bandwidth pool, clamped to [0, bandwidthMax()]; it otherwise moves by fights
    // and regeneration.
    void setBandwidth(int n) { bandwidth_.set(n, bandwidthMax()); }
    // `k`'s played run at difficulty `d`, unpaid and before it is due. onButton drives
    // the real board from here, and a finished run settles in settlePlayedRun.
    void startPlayedMaint(MaintKind k, ArcadeDifficulty d) {
        maintScreen_.setKind(k);
        maintScreen_.setDifficulty(d);
        maint_ = MaintRun::onBoard(k, d);
        if (!beginPlayedGame(maintPlayedGame(k))) maint_.reset();
    }
    // Which engine a process's played run uses, swapped without editing content.
    void setMaintPlayedGame(MaintKind k, ArcadeGameKind g) {
        (k == MaintKind::Defrag ? seams_.defragPlayedGame : seams_.avPlayedGame) = g;
    }
    // The away summary, which the Hatched constructor turns off so a gate that ticks
    // hours and then presses a button means the press.
    void enableAwayDigest() { seams_.awayDigestOn = true; }
    //
    // World events without a radio. The LEDGER is everyone ever met (an absent peer is
    // a ledger-only row) and the LIVE snapshot is who is in range now, which LINK duels.
    void meetPeer(uint64_t key, const PeerHello& hello);

    // --- Steps play takes through a screen or a walk, public so a gate can take ---
    // --- the same step directly -------------------------------------------------
    // Buy one level of a rig row: every row, whatever it does (game_rig_shop.h).
    void buyRigUpgrade(int row) override;
    // Cooking, by kMergeRecipes row.
    bool recipeOwned(int recipeIndex) const;   // won off a Decryptogram, never bought
    void grantRecipe(int recipeIndex);             // the win: light the bit, persist
    // May the prize ladder hand this one over right now? Not owned, MERGE HUB built, and any dish
    // the recipe wants MET has been held.
    bool recipeGrantable(int recipeIndex) const;
    bool recipeCraftable(int recipeIndex) const override;   // owned + every ingredient in the bag
    void craftRecipe(int recipeIndex) override;    // consume the ingredients, grant the output
    void addCombatXp(int xp);                       // bank XP → level-up (+1 random stat)
    // A FIGHT's XP: the same award with the Well-Fed boost, and the pet's adventure Bond with it.
    // Farming, Sinkholes and Wi-Fi finds build none. Returns what the pet banked.
    int addFightXp(int xp);
    // A fight's Bits, with the Scraping Cluster's bonus. Returns what was paid.
    int earnFightBits(int bits);
    void gainBond(BondSource s, int bp);             // and a heart over the pet if it rose
    void startExplore(int sector, int sub) override;
    // Start a run of `zone`, if it is open: it takes over the gear the pet armed for it.
    void startEndlessZone(int zone);
    // The prep screen first, or straight in where the rig's auto-gear service answers it.
    void enterEndlessZone(int zone) override;
    void returnToExplore() override;                // event/fight → back to idle, mode continues
    void toggleAutoRestart(int zone) override;
    void startSubAreaBoss(int area, int sub) override;
    // The armed area's first word and the sub number, e.g. "CITRUS 3".
    void exploreBadgeLabel(char* out, size_t n) const;
    // What an endless win pays on top for its gear, in percent. Zero on the ladder.
    int gearPayPct() const {
        return walk_.zone() ? walk_.startBonusPct + walk_.arming.stepBonusPct : 0;
    }
    // The arming a depth item reaches right now: the run's own while one is under way in
    // `zone`, so a device used mid-run applies at once, else the pet's, for its next run.
    const DepthArming& depthArming(int zone) const {
        return inZone(zone) ? walk_.arming : player_.pet.armed.gear[zone].next;
    }
    DepthArming& depthArming(int zone) {
        return inZone(zone) ? walk_.arming : player_.pet.armed.gear[zone].next;
    }
    bool inZone(int zone) const { return walk_.zone() == kEndlessZones[zone]; }
    // The depth a run of `zone` would START at right now (-1 = nothing armed). Anything COMPARING
    // start gear reads this: the best-depth sentinel is negative, so a raw compare lets a shallower
    // item overwrite it.
    int armedStartDepth(int zone) const {
        const int depth = player_.pet.armed.gear[zone].startDepth;
        return depth == ZoneGear::kUseBest ? player_.pet.bestDepth[zone] : depth;
    }
    void startShiboleet();
    void unlockTitle(int sector);
    // Bank a drawn mod's spare, logged either way: false when the storage already held its cap of
    // it. An id that names no mod grants nothing.
    bool grantMod(const char* id);
    bool grantAreaMod(int area);   // one drawn out of that area's pool
    // `quote` is a roster row and `extraReveals` the opening gift, off the quote's own tier or the
    // arcade's dial.
    void startCryptogram(int quote, int extraReveals);
    void setQuoteTier(int i, CryptogramTier t) { player_.op.tallies.setQuoteTier(i, t); }
    // One beat of a board's fall.
    void stepStacker();
    void stepFragger();         // one row of fall, with its sound
    // Hunger decay, and the Passive XP Farming it pays above hungerXpThreshold().
    void tickHungerAndAwardXp(uint32_t elapsedMs);
    // Open one Sealed Cache...
    void openSealedCache(const ItemDef& d);
    // ...or every held copy at once, behind one tallied reveal.
    void openWholeStack(const ItemDef& cache) override;
    // Why `d` cannot be used from `from` right now, or nullptr when it can (game_item_gates.cpp).
    // Asked of the row's Use and effects, never of an id: a new arming mechanic adds its case to
    // effectRefusal.
    const char* itemGate(const ItemDef& d, ItemUseFrom from) const override;
    void useItem(const ItemDef& d, ItemUseFrom from) override;
    void openStoryChapter(const StoryChapterDef* chapter, const StoryChapterDef* next,
                          StoryThen then, int thenArea);
    void markStoryRead(const StoryChapterDef* chapter);
    void toggleAutoProgress() override {   // the overlay's A+C
        player_.op.autoProgress = !player_.op.autoProgress;
        markSaveDirty();
    }
    int encounterBypassHeld() const override;
    void toggleEncounterBypass() override {
        player_.op.useEncounterBypass = !player_.op.useEncounterBypass;
        markSaveDirty();
    }

private:
    // What only the test seams above set.
    struct Seams {
        bool awayDigestOn = true;
        ArcadeGameKind defragPlayedGame = kDefragPlayedGame;
        ArcadeGameKind avPlayedGame = kAvPlayedGame;
    };
    Seams seams_;

    void leaveToCarousel() override;
    void armHoldB() override;
    void markDirty() override;
    void returnToLockout() override;
    Fight& liveFight() override { return fight_; }
    const SpriteData* petSprite() const override;   // also WifiHost's
    int fxBeat() const override { return fx_.beat(); }
    int screenBeat() const override { return beat_; }
    void stepGuardianFlock() override;
    void openExploitPicker() override;
    // --- Drawing (game_render.cpp) ---
    void drawHabitat(Framebuffer& fb, int cursor) const override;
    // drawHabitat's steps, in the order it draws them (back to front).
    void drawEggPrompt(Framebuffer& fb, const SpriteData* egg) const;
    void drawHungerAlert(Framebuffer& fb) const;
    // A plate across the habitat for something with a clock on it: what is happening, and
    // the way out. Clear of the hunger alert's slot, and of the explore readout.
    void drawUrgentPlate(Framebuffer& fb, const char* head, const char* act) const;
    bool homeFlagBannerUp() const;
    void drawHabitatStatusColumn(Framebuffer& fb) const;
    // What is armed on the pet, and the row of it as the habitat shows it.
    std::vector<BuffMark> armedMarks() const;
    std::vector<BuffMark> buffMarks() const;
    // Where the words and marks at the top of the habitat stop: what the pet gets up to stays under
    // them.
    int habitatTextBottom() const;
    void drawAuditBadge(Framebuffer& fb) const;
    void drawExploreStatus(Framebuffer& fb) const;
    void drawFailingBanner(Framebuffer& fb) const;
    void drawHomeFlagBanner(Framebuffer& fb) const;
    void drawHabitatCarousel(Framebuffer& fb, int cursor) const;
    HabitatBeat habitatBeat() const;
    bool petReplicates() const;
    // Say that a background has just been come into, after the state that grants it has moved.
    void announceBackground(SceneId s);
    void drawHome(Framebuffer& fb, int cursor) const;
    void drawSubmenu(Framebuffer& fb) const;
    void drawDetail(Framebuffer& fb) const;
    // HomeHost: the art the resting pet's `slot`-th colour drift reaches for (camo_art.h).
    const SpriteData* idleCamoSprite(int slot) const override;

    // Navigation. Every change of screen is a show(): the clocks a screen starts at zero are
    // zeroed there, and it repaints. openBoard is show() for a played engine.
    void show(Nav to);
    void openBoard(Nav board);
    void summonCursor(int slot);
    void enterSubmenu();
    SubmenuId enteredId() const;                   // the slot table's id for cursor_
    // Whether a pet-face slot is inert: an egg has nothing for GAMES, EXPL, MAINT or MODS to act
    // on, and a demo build has no device for CFG to configure (demo_config.h). Greys the slot and
    // blocks it.
    bool slotLocked(SubmenuId id) const;

    // --- List navigation (game_listnav.cpp) ---
    // Every list on the device takes the same gestures: A steps forward (held, it repeats) and C
    // steps BACK (held, it leaves). ListTarget is what they drive: how the cursor steps by `dir`,
    // wrapping and skipping the unselectable, and what leaving means. A screen with an empty one
    // keeps the plain contract, where C cancels at once.
    struct ListTarget {
        void (*step)(Game&, int dir) = nullptr;
        void (*leave)(Game&) = nullptr;
        explicit operator bool() const { return step != nullptr; }
    };
    ListTarget listTarget() const;
    // For a screen type that owns its list: its stepList(host, dir), and its own onButton for C.
    template <auto Screen>
    static ListTarget screenList();
    // The menu tree's two levels, answered by the entered slot.
    ListTarget submenuListTarget() const;
    ListTarget detailListTarget() const;
    // The A-repeat and the C-hold. True if either fired.
    bool tickListNav();
    // C's press on a list, which waits for its release. False on a screen with no list, where C
    // cancels on the press.
    bool listBackStep(const ButtonEvent& ev);
    void onRelease(Button button);
    void listBackRelease();

    // --- Hold-B (game_holds.cpp) ---
    // Routed the way the lists are: a screen's second action, true once its own dwell has passed
    // and it landed, and the tap under a hold that never did.
    struct HoldTarget {
        bool (*hold)(Game&, uint32_t heldMs) = nullptr;
        void (*release)(Game&) = nullptr;
        explicit operator bool() const { return hold != nullptr; }
    };
    HoldTarget holdTarget() const;
    // For a screen type that owns its hold: its holdB(host, ms) and releaseB(host).
    template <auto Screen>
    static HoldTarget screenHold();
    // The menu tree's two levels, answered by the entered slot.
    HoldTarget submenuHoldTarget() const;
    HoldTarget detailHoldTarget() const;
    // True if it landed, which disarms B.
    bool tickHoldB();
    void releaseHoldB();

    uint32_t uptimeMs() const override { return nowMs_; }
    int32_t heldBMs() const override {
        return held_.held(Button::B) ? static_cast<int32_t>(held_.heldMs(Button::B, nowMs_)) : -1;
    }
    void equipTitle(int sector) override;
    void clearSdFormatResult() override { device_.clearSdFormatResult(); }
    void clearInstallReport() override { update_.clearInstallReport(); }
    void openTip(Tip t) override { openTipCard(t, Nav::Detail); }
    void disarmHoldB() override { held_.disarm(Button::B); }
    void archStoreActive() override;                  // active pet → rack → new egg
    // With no active pet (a Store whose line-select was backed out of) the slot is freed.
    void archDeployStored(int storedIdx) override;
    void archReleaseStored(int storedIdx) override;   // stored pet → gone (no reward)
    // The SELL counter (game_arch_sale.cpp): a stored Daemon is traded for ONE offer and leaves a
    // RETIRED record. The sheet and the commit both ask archSaleBlocker.
    const char* archSaleBlocker(SaleOffer offer, const SaveStoredPet& sold) const override;
    void archSellStored(int storedIdx, SaleOffer offer) override;
    void reimageActivePet();                       // Reimage's effect on the active twin
    bool daemonOnRack() const;                     // anything for the SELL counter to take
    // Two of one species on the shelf earn SECOND_INSTANCE for good. Asked after each change that
    // can make a pair.
    void noteRackDuplicates();
    void archHatchNewEgg() override;
    void reopenLineSelect() override { startHatch(); }
    // The Script whose evolution reaches this Daemon, by its care branch or a Trojan divert, or
    // null.
    const CreatureDef* reimageScript(const CreatureDef* daemon) const override;
    void archReturnFromLineSelect() override;
    void openDetail() override;
    void closeDetail() override;
    // Bank a finished run and open the payout. `scoreMax` 0 is a win-or-lose cabinet.
    void finishArcadeRun(bool won, int score, int scoreMax);
    // A paced minigame's step under the dial, in a cabinet or a played MAINT run. A hatch game has
    // no dial and runs at `baseMs`.
    int playStepMs(int baseMs) const;
    ArcadeDifficulty runDifficulty() const {
        return arcade_  ? arcade_->difficulty
               : maint_ ? maint_->difficulty
                        : maintScreen_.difficulty();
    }

    // The mid-play RULES overlay: the only way to the rules on a board that launches straight out
    // of an egg.
    GameBriefScreen gameBrief_;
    TipCardScreen tipCardScreen_;
    void openTipCard(Tip t, Nav returnTo);
    void closeTipCard(Nav returnTo) override;
    // On a carousel summon: open the one-time card that is due, most urgent first. True if it did.
    bool openCareTipIfDue();
    std::optional<Tip> careTipDue() const;
    bool holdsVaultItem() const;
    AwayTally away_;
    AwayDigestScreen awayDigest_;
    void resetAwayTally();
    // On a press: open the summary if the quiet before it was long enough and something happened.
    // True if it did, and the press is spent on it.
    bool openAwayDigestIfDue(uint32_t quietMs);
    void closeAwayDigest() override;
    // Is the board being played for an egg's hatch bonus? The briefing leads with what it stakes.
    bool hatchGameLive() const;
    ProseRow hatchBriefLeadRow() const;
    const ArcadeGameDef* gameBriefDef() const;   // the board nav_ is on, or null off one
    void openGameBrief() override;
    void closeGameBrief();
    void toggleGameBrief();   // the chord's job when it isn't Cryptogram's drop-letter
    // True while the overlay is open: the press is its own, and the game underneath never sees it.
    bool onGameBriefInput(const ButtonEvent& ev) override;
    void drawGameBrief(Framebuffer& fb) const override;

    bool modEquippable(int slot, const char* id) const override;
    void installMod(int slot, const char* id) override;
    void equipMove(int slot, const char* id) override;
    void unequipMove(int slot) override;
    // Back to the LOADOUT hub from the Sim Battle PRACTISE started.
    void leaveLoadoutTab();
    void startSimBattle(int tier) override;          // build combat (safe stakes) + enter
    void finishCombat();                            // apply result, return to caller
    // A wild or boss fight of the walk's: hands-off, governed by its SOUND row, with no per-swing
    // cues.
    bool exploreFightLive() const override;
    bool verdictHandsOff() const override;
    // Every fight but a duel opens here; a duel seats its own (beginPvpBattle). The cue is the
    // caller's.
    void openFight(FightCaller caller, const Combatant& p, const Combatant& e,
                   Combat::Terms terms);
    void showFight();
    void settleWildFight();
    // One more win in a row: the armed boss, and an endless zone's depth and sigils.
    void advanceWalkStreak();
    void noteMalbeast(WireSet<kWildMalbeastCap>& set, const char* name);
    void applyCombatResult();                       // rewards (win) / +Frag (live loss)
    void paySimWin();
    void payWildWin();
    // What a wild win pays on the armed walk before the pet's own rates: the zone's base on the
    // level-difference curve, and DIVE PAY on top.
    int wildWinXpOver(int enemyLevel) const;
    void rollWildWinDrops();
    void chargeWildLoss();
    void applyLossFrag();
    // Every percentage chance the game takes.
    bool chance(int pct) { return rollsPct(rng_, pct); }
    int rollD100() { return static_cast<int>((lcgAdvance(rng_) >> 16) % 100); }
    void clearSubArea(int sector, int sub);
    void clearArea(int sector);
    // Burn what is left of a spent Backup Drive, and award what the ending earned.
    void settleBackupDrive();
    void applyBattleFatigue();                      // per-wild-fight frag tax
    // A fought WILD battle parks on its readout first, until a press or kPostEncounterMs.
    const FightResult& lastFightResult() const override { return fight_.result; }
    void dismissPostEncounter() override;
    PostEncounterScreen postEncounter_;
    int exploitUsesPerBattle() const { return kExploitUsesPerBattle; }
    std::vector<ExploitItem> combatItemOptions() const;
    void consumeCombatItem(const char* id);         // decrement + out-of-combat effect

    // --- EXPL and the walk (game_explore.cpp) ---
    void openExplList();
    void explainFirstWalk() override;
    // AUTO-PROGRESS: once the armed sub-area has met its win target, the ladder's next step
    // (OperatorWorld::nextStep).
    void autoProgressStep();
    void armWalk(ExploreWalk walk);                 // start `walk` on the idle habitat
    void doExploreStep();                           // one guaranteed-event step
    // Re-arm the Backup Drive for free if `gateRow` is owned: Auto Backup as a walk starts,
    // Continuous Auto-Backup on each return to it.
    void autoArmBackupShield(int gateRow);
    // Disk Maintenance: between explore events, a silent and always clean defrag once Fragmentation
    // reaches the owned tier's threshold, at that tier's multiple of defragCost().
    void maybeAutoDefrag();
    bool hasWarpKey() const override { return !heldWarpKeys().empty(); }
    void pingWalk() override;
    void openWarpPicker() override;
    void stopWalk() override;
    void leaveToIdle() override { show(Nav::Idle); }
    void resolveCacheEvent();                       // drop a Sealed Cache (non-interrupting)
    // The walk's find: flat Bits and a chance of one item. A loot event pays it, and so does a
    // network whose guardian is asleep.
    void grantLootReward();
    // MOVES are learned by BEATING something that knows one: at `dropPct`, one move off `from`'s
    // whole kit that this pet lacks and could field. True if anything was learned.
    bool rollEnemyMoveDrop(const Combatant& from, int dropPct);
    // What the roll can give, asked by everything that PROMISES it too: the outro and every
    // movesToLearn count.
    bool moveIsTeachable(const MoveDef* m) const;
    int movesToLearnIn(const std::vector<const char*>& pool) const;
    void startEncounter();                          // a wild: sinkholed, or fought
    CombatEnemy rollWild();                         // the wild for this zone, scaled
    const ItemDef* heldEncounterBypass() const;
    void resolveSinkhole(const ItemDef& bypass);    // spend it for its XP
    void startWildCombat(const CombatEnemy& wild);
    void beginStagedFight(const Combatant& p, const CombatEnemy& spec, Combat::Stakes stakes);
    void forceDefragOutcome(bool success);
    Combatant buildPlayerCombatant();               // + the ally-buff, if active

    // --- Bosses (game_bosses.cpp) ---
    // A SUB-AREA boss is one malbeast, unlocked by a win streak; the AREA boss is a gauntlet of the
    // area's five, reachable once all are cleared, with no heal between rounds. A full clear marks
    // the ladder, and the area's grants its Title.
    void startAreaBoss(int area) override;
    void startBossRound(int carryHealth);
    void finishBossRound();

    // --- THE STORY (game_story.cpp) ---
    // A chapter fires ONCE, on the walk's own milestone, and is re-read from EXPL's CHAPTERS list.
    // Every beat goes through these. False when the beat is unauthored or already read, and the
    // caller carries straight on; true when they took the screen, and `then` is what happens once
    // the reader is done.
    bool fireStory(int sector, StoryBeat beat, StoryThen then, int thenArea = -1);
    bool fireStoryPair(int sector, StoryBeat first, StoryBeat second, StoryThen then);
    void turnStoryPage() override;
    void skipStory() override;
    void finishStoryChapter();     // the queued second chapter, or hand back to `then`
    void openStoryArchive() override;
    // The one place the archive's order and membership are decided.
    std::vector<StoryEntry> storyArchiveEntries() const override;
    void rereadChapter(const StoryChapterDef* chapter) override;
    void leaveChapters() override;

    // --- THE SHIBOLEET (game_shiboleet.cpp) ---
    // startShiboleet() is reached from the Wi-Fi event when nothing real was heard and a guardian
    // is due. It grades the pet's fluency: an AFFRONT goes into the guardian's fight, a BOON back
    // to the walk, and otherwise it asks a riddle. Silence is an answer to one, by C or by the hold
    // running out.
    void openShiboleetWelcome() override;
    void answerShiboleet(int row) override;
    void leaveShiboleetUnanswered() override { settleShiboleet(ShiboleetReply::Unanswered); }
    void settleShiboleet(ShiboleetReply reply);
    void finishShiboleet() override;
    int eventHoldBeat() const override { return walk_.eventBeat; }
    void grantBoon();
    // Move Happiness and Fragmentation by what a meeting did, and word the verdict from what
    // actually moved. Returns the Fragmentation move.
    int movePetMood(int happy, int frag);
    void startGuardianCombat();
    // Pay one unspent SHAKE for the next sigil of the Cant. False with an empty purse or a complete
    // Cant.
    bool buySigil();

    // --- The Wi-Fi event (game_net.cpp) ---
    // Opening one credits what the radio really heard, then rolls what the pet meets; B plays that
    // outcome out, which ends the event.
    void startWifiEvent();
    void resolveWifiOutcome();
    void restartEventHold() override { walk_.eventBeat = 0; }
    void playOutWifiEvent() override { resolveWifiOutcome(); }
    // The sole place a real network is credited.
    void resolveNetworkDiscovery(WifiEvent& ev);

    // --- Shops (game_shop.cpp) ---
    // The armed area's item shop or its mod shop (AreaStorefrontDef).
    void startShopEvent();
    void startModShopEvent();
    void openShop(std::unique_ptr<Shop> shop, Nav nav);
    void buyShopItem(int i) override;
    void leaveShop() override;
    void holdShopOpen() override { walk_.eventBeat = 0; }

    // Warp keys: a walk event finds one, and the overlay's WARP spends one to jump to the area's
    // shops (Access Token) or to a safe rest (Safe-Mode Key).
    void resolveKeyItemEvent();
    std::vector<const ItemDef*> heldWarpKeys() const;
    std::vector<WarpDestination> warpDestinations() const override;
    void warpTo(const WarpDestination& d) override;
    void resolveSafeRestEvent(const ItemDef& d);

    // --- The ITEM OFFER and gear (game_offer.cpp) ---
    // An item that only matters at one rare moment is put in front of the player AT that moment: an
    // egg that starts incubating offers the Boot Accelerator. With nothing held that would help,
    // the moment passes unasked.
    std::vector<const ItemDef*> usableHeldItems() const;   // what ITEMS would let a pet use now
    std::vector<const ItemDef*> eggOfferItems() const override;
    void openItemOffer();
    void leaveItemOffer() override;
    void useOfferedItem(const ItemDef& d) override { spendAndApply(d); }

    // The standing loadout an endless run arms as it starts (Operator::gear). A run started with no
    // prep screen in front of it is geared by startGeared.
    void openGearPrep(int zone);
    const ItemDef* gearPickItem(int zone, GearSlot s) const override {
        return resolveGearPick(zone, s);
    }
    const ItemDef* resolveGearPick(int zone, GearSlot s) const;
    const ItemDef* bestGearItem(int zone, GearSlot s) const;   // deepest start, strongest device
    // What `e` is worth to `zone`'s slot `s`: a start depth, a multiplier, else 0.
    int gearValue(const ItemEffect& e, int zone, GearSlot s) const;
    std::vector<const ItemDef*> gearItems(int zone, GearSlot s) const;
    void cycleGearPick(int zone, GearSlot s) override;
    void goWithLoadout(int zone) override;
    void leaveGearPrep(Nav backTo) override;
    void armGearItem(const ItemDef* d) { if (d) spendAndApply(*d); }
    void startGeared(int zone);

    // A new network can cross a Hacker Rank. The celebration waits for the walk, which both the
    // Wi-Fi event and the fight it may start come back to.
    void checkHackerRankUp();
    void applyPendingRankUp();

    // --- Hacker face ---
    // The operator's side, reached by A+C at the top level. It shares the pet side's cursor and
    // navigation; only the canvas and the slots differ. B is inert on a slot not yet usable.
    void toggleFace();
    HackerSlotId enteredHackerId() const;          // hacker slot under the cursor (L2 subject)
    bool hackerSlotAccessible(int slot) const override;   // false = inaccessible (B inert)
    void enterHackerSubmenu();                      // Cursor B → the focused hacker slot's L2
    void onHackerSubmenu(const ButtonEvent& ev);   // L2 dispatch (PROFILE viewer / SHOP / VAULT)
    void onIdle(const ButtonEvent& ev);
    void onCursor(const ButtonEvent& ev);
    void onHomeChord();                             // A+C on Idle or Cursor
    void onSubmenu(const ButtonEvent& ev);          // L2 dispatch, one case per slot
    void onDetail(const ButtonEvent& ev);           // L3 dispatch, likewise
    // Which effect the dissolve clock steps while the screen is up (tickFxSweep).
    enum class FxSweep : uint8_t {
        None,
        Dissolve,     // a dissolve host (FX_ABSORB / FX_SHRED), for as long as it is up
        Swarm,        // the guardian's flock, which rides the dissolve clock
        FightOutro,   // the fight's dissolve, once the fight has an outcome
    };
    // Whether the egg's incubation clock drains while the screen is up (tickModelClocks).
    enum class Incubation : uint8_t { Runs, Holds };
    // Whether a Lockout crisis may fire over the screen, or waits until it is left.
    enum class LockoutCrisis : uint8_t { Fires, Waits };
    // Whether a chaser may pull a flag holder off the screen and into the fight
    // (LinkPlay::tickCaught), which hands it back afterwards. Waits where the pet cannot fight or
    // the egg's clock is held.
    enum class Caught : uint8_t { Interrupts, Waits };
    // THE PER-SCREEN TABLE (game_screens.cpp): one row per Nav, in its order. A row is its screen,
    // its press and its draw, then what is unusual about it, by name:
    //     page<&Game::shop_>(Nav::Shop).steps(...).walksList(...)
    struct ScreenRow {
        Nav nav;
        void (*press)(Game& g, const ButtonEvent& ev);
        void (*draw)(const Game& g, Framebuffer& fb);
        // On the heartbeat. What runs faster has its own way in (tickAnimClocks), because it must
        // also be told when its screen is not up.
        void (*beat)(Game& g) = nullptr;
        void (*chord)(Game& g, const ButtonEvent& ev) = nullptr;
        FxSweep fx = FxSweep::None;
        Incubation incubation = Incubation::Runs;
        MenuIdle idle = MenuIdle::Holds;   // most screens are read or played
        LockoutCrisis crisis = LockoutCrisis::Fires;
        ListTarget (*list)(const Game& g) = nullptr;
        HoldTarget (*hold)(const Game& g) = nullptr;
        Caught caught = Caught::Interrupts;

        constexpr ScreenRow& steps(void (*f)(Game&)) { beat = f; return *this; }
        constexpr ScreenRow& onChord(void (*f)(Game&, const ButtonEvent&)) {
            chord = f;
            return *this;
        }
        constexpr ScreenRow& sweeps(FxSweep f) { fx = f; return *this; }
        constexpr ScreenRow& holdsEgg() { incubation = Incubation::Holds; return *this; }
        constexpr ScreenRow& idles(MenuIdle i) { idle = i; return *this; }
        constexpr ScreenRow& keepsLockoutOut() { crisis = LockoutCrisis::Waits; return *this; }
        constexpr ScreenRow& walksList(ListTarget (*f)(const Game&)) { list = f; return *this; }
        constexpr ScreenRow& holdsB(HoldTarget (*f)(const Game&)) { hold = f; return *this; }
        constexpr ScreenRow& keepsChaserOut() { caught = Caught::Waits; return *this; }
    };
    static const ScreenRow& screenRow(Nav n);
    MenuIdle screenIdle() const;   // the idle budget of the screen that is up
    MenuIdle slotIdle() const;     // ...answered by the entered slot (MenuIdle::BySlot)
    // For a screen type that owns its whole page: onButton(host, ev), draw(fb, host).
    template <auto Screen>
    static constexpr ScreenRow page(Nav nav);
    template <auto Screen>
    static void pressScreen(Game& g, const ButtonEvent& ev);
    template <auto Screen>
    static void drawScreen(const Game& g, Framebuffer& fb);
    template <auto Screen>
    static ListTarget screenListOf(const Game&);
    // A rig level bought or won: count, effect, log, save. Inert out of range.
    void grantRigLevel(int row, int levels);

    // Armed only: a Hot device hands the radio back to the scan (platform/esp32/net_capture.h).
    bool captureHoldsRadio() const override { return air_.capture().armed(); }
    // A null label when the player belongs to no crew.
    CrewExploit crewExploitOption() const;
    // Floored at +1 while active: a small value at a low percentage would truncate to nothing and
    // make the purchase look inert.
    static int applyBonusPct(int value, int pct) {
        if (pct <= 0 || value <= 0) return value;
        int bonus = value * pct / 100;
        if (bonus < 1) bonus = 1;
        return value + bonus;
    }
    void drawHackerSubmenu(Framebuffer& fb) const;  // L2 dispatch, one case per HackerSlotId
    // The one place a VAULT row resolves, for the tap and the bulk hold alike.
    void cashVaultRow(const ItemDef& d) override;

    // Persistence ------------------------------------
    SaveData captureSave() const;                  // snapshot all persisted state
    void applySave(const SaveData& d);             // restore from a loaded snapshot
    // FRESH PATCH: an update has just ended any walk with its escort or dive arming, so the pet
    // gets a timed power bonus in their place.
    void grantPatchBuff();
    // captureSave's sections, each the mirror of the restore* of the same name.
    void captureBag(SaveData& d) const;
    void captureHistory(SaveData& d) const;
    void captureRadio(SaveData& d) const;
    void captureOperator(SaveData& d) const;
    void captureTourneyRun(SaveData& d) const;
    void captureActivePet(SaveData& d) const;
    void captureSettings(SaveData& d) const;
    void restoreBag(const SaveData& d);
    void restoreHistory(const SaveData& d);
    void restoreRadio(const SaveData& d);
    void restoreOperator(const SaveData& d);
    void restoreTourneyRun(const SaveData& d);
    void restoreActivePet(const SaveData& d);
    void restoreSettings(const SaveData& d);
    void settleBackgroundPick();
    void persistSave();                            // serialize + write via store_
    void markSaveDirty() { save_.markDirty(); }    // schedule a debounced write

    // Raising-loop actions.
    const char* elsewhereGate(const ItemDef& d) const;   // the use belongs to another screen
    const char* usbPortGate(const ItemDef& d) const;
    // Would consuming this row change nothing?
    const char* inertGate(const ItemDef& d) const;
    // What one effect says about that, or nullptr. An effect that can refuse has its row to itself,
    // or shares it only with the bonus that rides on it.
    const char* effectRefusal(const ItemEffect& e) const;
    void startFeeding(const ItemDef& d, ItemUseFrom from);
    // Roll every held perishable (ItemDef::spoil) once, on the beats that already disturb the bag.
    void rollPantrySpoilage();
    void endFeeding() override;
    const Feeding* feeding() const override { return feeding_ ? &*feeding_ : nullptr; }
    const SpriteData* itemSprite(const char* itemId) const override;
    void spendItem(const ItemDef& d);          // one off the stack, and its USED log line
    // Everything an item does to the pet (game_item_effects.cpp).
    void applyItemEffects(const ItemDef& d);
    void applyEffect(const ItemEffect& e);
    void plugIntoUsbPort(const ItemEffect& e);
    void armGear(const ItemEffect& e);
    // Take a once-per-pet upgrade (core/model/pet_upgrades.h) unless the pet has it, and
    // log it as "<what> <how much> FOR LIFE".
    struct LifetimeGrantWords {
        const char* what;
        const char* valueFmt;
    };
    void grantForLife(int& upgrade, int magnitude, const LifetimeGrantWords& words);
    // Pay out one `d` and say what it gave. Consuming the container, its OPENED line and the reveal
    // are the caller's, so one open and a whole stack share it.
    CacheReveal payCache(const ItemDef& d);
    // One item drawn out of a pool (drawLoot, core/app/loot.h) and taken, or nullptr.
    const ItemDef* takeDrawn(const LootEntry* pool, int poolSize);
    void takeFound(const ItemDef& d);   // into the bag, onto the shelf, and logged
    void takeFoundCache(const char* cacheId);   // the same for a rolled Sealed Cache
    void spendAndApply(const ItemDef& d);   // one off the stack, its effects on the pet
    // ROLLBACK and REPARTITION (game_stat_pickers.cpp): a stat can give up a point only if it has
    // one.
    void openRollbackPicker(const ItemDef& item);
    void openRepartitionPicker(const ItemDef& item);
    void rollBackStat(const ItemDef& item, int stat) override;
    void moveStatPoint(const ItemDef& item, int from, int to) override;
    StatPickerScreen statPicker_;
    void startMaint(MaintKind kind, MaintMethod method, ArcadeDifficulty dial) override;
    void dismissMaint() override;
    // Open `g`'s board for the run that is armed. False for an engine that cannot be played outside
    // its own context.
    bool beginPlayedGame(ArcadeGameKind g);
    // To the arcade till, or to the MAINT process.
    void settlePlayedRun(const PlayOutcome& o);
    void settleMaintPlay(const PlayOutcome& o);
    void finishMaintBoard();   // end a played MAINT run on its board as it stands
    // What cleaning so much is worth on the current process and dial.
    int playedFragWorth(int units) const;
    int playedBitsWorth(int bitsUnits) const;
    // The footer a played board shows, for a run worth this much so far.
    PlayHud playHud(const PlayOutcome& sofar) const override;
    void beginStackerBoard();   // reset the board + enter it, whoever is paying for it
    void finishStacker() override;
    Stacker& liveStacker() override { return stacker_; }
    Fragger& liveFragger() override { return fragger_; }
    void beginFraggerRun();     // the same, for FRAGGER
    void finishFragger() override;
    void resolveMaint();
    void payForFailedMaint(MaintKind kind, int fragBefore);
    bool rollMaintSuccess();

    // Every mistake the game charges comes through here: an armed Restore Point takes it instead.
    void addCareMistakeShielded(int n);

    // --- The parts of Game::tick, in the order it runs them ---
    // Each returns whether the screen needs a repaint, and all of them run every tick: they are
    // separate because they run on separate CLOCKS, and the order is load-bearing.
    bool tickModelClocks();    // decay, bandwidth, the egg clock, sweeps
    bool tickHeartbeat();      // the shared ~4fps beat and what rides it
    bool tickAnimClocks();     // the faster per-screen cadences
    bool tickLifecycle();      // the five below, in modal priority
    bool tickReaders();
    bool tickDying();
    bool tickPetMilestones();
    bool tickLockout();
    void tickAutosave();
    bool tickHeldGestures();   // every hold-B second action, and A/C repeat
    bool tickIdleDefocus();    // the menu tree collapsing back to Idle
    // What rides the heartbeat.
    void stepScreenBeat();
    void stepEventHold(int beats, void (Game::*then)());
    void stepFeedingBeat();
    void stepProcessBeat();
    void stepHomeBeat();
    void stepWalkPacer();
    // Closed: the screen is not up, and its clock is primed. Open: the cadence is live, so the
    // frame rate stays high. Fired: it stepped, and the screen needs a repaint.
    enum class Cadence : uint8_t { Closed, Open, Fired };
    Cadence tickCombatAnim();
    Cadence tickFxSweep();
    Cadence tickCryptogramRepeat();
    Cadence boardCadence(Nav board, bool running, RunClock& clock, int stepMs);
    Cadence tickStackerSlide();
    Cadence tickFraggerFall();
    Cadence tickIsolationCrawl();
    Cadence tickChromaSweep();

    // --- Lockout ---
    void fireLockout();
    void cashDecidedBoard();
    void settleCutRun();       // end the cabinet or MAINT run a Lockout is cutting into
    void expireLockout();
    void resolveLockout();
    uint32_t lockoutMsLeft() const override;
    bool canPayLockout() const override;
    void payLockout() override;
    void feedLockout() override;
    // The carousel slot that routes to `id`, for a path that parks the cursor somewhere it was not
    // navigated to. 0 if none does.
    int carouselSlotOf(SubmenuId id) const;

    // --- The hatch and its boards ---
    void endEveryRun();
    void startHatch();       // empty save -> line-select (>1 line) or lay the egg
    void layEgg(const EggLineDef* line) override;  // commit a chosen line: lay its Boot-Sector egg
    const CreatureDef* rollHatchProcess();
    // A board SETTLES the instant it stops, so its verdict can say what it banked, and FINISHES
    // when the player leaves it: to the egg, to what it hatched into, or to the till.
    void startDecryption(ArcadeDifficulty dial);
    void settleDecryption() override;   // the board has stopped: bank a crack on the clock
    void finishDecryption() override;   // leave, or to the till
    void leaveHatchBoard();             // to the egg, or to what it hatched into
    DiskDecryption& liveDecryption() override { return decryption_; }

    // The tier and the prize land here, before the verdict screen names them. An arcade run has no
    // standing to settle.
    void settleCryptogram() override;
    void finishCryptogram() override;   // leave the board: to the arcade's till, or to the VAULT
    CryptogramRun* liveCryptogram() override { return cryptogramRun_ ? &*cryptogramRun_ : nullptr; }
    void armHoldRepeat(Button b) override;
    // A roster row to play, or -1 when none is eligible.
    int pickQuote(QuotePick pick);
    // What a FIRST solve is playing for: the first recipe on the prize ladder whose gates are met
    // and which isn't owned, or the Bandwidth fallback. Read as the board STARTS, so it can say its
    // stake.
    QuoteReward quoteFirstSolvePrize() const;
    void applyQuoteReward();   // the win: Bits + the one account unlock
    // The unlock's name for the prize line, or nullptr.
    const char* cryptogramPrizeLabel() const override;
    void completeHatch() override;    // decrypt done -> hatch straight to Process, return to idle
    const SpriteData* hatchEggSprite() const override;
    void startHatchGame(const EggLineDef* line);  // route a freshly laid egg to its HatchGame

    // `rounds` is how many halvings: kEggPickRounds for a hatch, the dial's in the arcade.
    void startEggPick(int rounds);       // hide the live egg in the clutch, open the modal
    void eggPickAim(EggHalf half) override;
    void eggPickCommit() override;               // B: halve, or dismiss the reveal
    const EggPick* eggPick() const override { return eggPick_ ? &*eggPick_ : nullptr; }

    void openHatchReveal();

    // `goalDots` is how many bytes make a CLEAN run: what is left of the incubation clock, or the
    // arcade's flat target.
    void startIsolation(int goalDots);   // turn the worm loose in the buffer, open the screen
    void settleIsolation();              // the board has stopped: spend the bytes on the clock
    void finishIsolation() override;     // leave, or to the till
    Isolation& liveIsolation() override { return isolation_; }

    // `windowMs` is the opening window before the sweep arrives, and `water` whether a round can
    // change it mid-window.
    void startChroma(int rounds, int windowMs, ChromaWater water);
    void settleChroma();                 // the board has stopped: spend the passes on the clock
    void finishChroma() override;        // leave, or to the till
    Chromatophore& liveChroma() override { return chroma_; }

    // --- Evolution (game_evolve.cpp) ---
    void fireEvolution();          // enter the modal toward the successor
    void awardDaemon();            // the achievements a Daemon's care earns
    void completeEvolution(const CreatureDef* to) override;
    const SpriteData* creatureSprite(const CreatureDef& c) const {
        return registry_.creatureSprite(c);
    }

    // --- Critical System Failure: the ONLY death path ---
    // The dying window has run out: the pet becomes a [CORRUPTED] ARCH record, and the active save
    // vacates to the hatch.
    void fireCSF();                // enter the terminal modal
    void acknowledgeCSF() override;   // B: archive the corpse -> record + new-egg Hatch

    ContentRegistry registry_;
    Player player_;
    HomeHabitat home_;
    EventLog log_;
    Settings settings_;
    // Repaint and schedule a save after a setting changed.
    void settingChanged() {
        dirty_ = true;
        markSaveDirty();
    }

    Nav nav_ = Nav::Idle;
    int cursor_ = 0;            // focused carousel slot (also the entered slot)

    ExplScreen expl_;
    ExploreControlScreen exploreControl_;
    MaintScreen maintScreen_;
    std::optional<MaintRun> maint_;
    Stacker stacker_;
    Fragger fragger_;
    StackerScreen stackerScreen_;
    FraggerScreen fraggerScreen_;

    HeldButtons held_;
    CfgMenu cfg_;
    ArchScreen arch_;
    LoadoutScreen loadout_;
    // The fight on screen, or the last one.
    Fight fight_;
    FightScreen fightScreen_;

    ExploreWalk walk_;

    BandwidthPool bandwidth_{kBandwidthMax};   // core/model/bandwidth_pool.h
    FxClock fx_;
    bool fastCadenceActive_ = false;

    std::optional<GauntletRun> gauntlet_;

    // The next Title after `cur`: NONE (-1), then each UNLOCKED one, wrapping.
    int nextSelectableTitle(int cur) const override;

    // Unlock what has landed, every kAchSweepIntervalMs.
    void sweepAchievements();
    uint32_t lastAchSweepMs_ = 0;
    // One switch over AchievementReward::Kind: a new kind of reward lands here, never as a new
    // field on the row.
    void applyAchievementRewards(const AchievementDef& d);
    // Retire an expired banner, and raise the next one while the pet face sits idle.
    void tickAchievementBanner();
    AchievementBanner achBanner_;

    // Record a dish on the pet's palate. Also where a favourite is found.
    void markFoodEaten(const ItemDef& d);
    // Roll the pet's favourite dish if it has none yet.
    void ensureFavouriteFood();
    // Swept rather than wired into each grant site: whatever adds an item leaves it in the bag for
    // a tick.
    void sweepCollectedItems();
    void recordSpeciesDive(const CreatureDef* c, int depth) {
        if (player_.op.shelves.recordDive(c, depth)) markSaveDirty();
    }
    // Seat `c` as the active pet, or nullptr for none. THE one place the creature is assigned, so
    // becoming this device's pet and being tallied as raised cannot come apart.
    void installPet(const CreatureDef* c) {
        player_.pet.creature = c;
        if (c) markCreatureRaised(c->id);
    }

    std::optional<WifiEvent> wifi_;
    WifiScreen wifiScreen_;

    ShiboleetMeeting shib_;
    ShiboleetScreen shiboleet_;

    Airwaves air_;
    HeapProbe heapProbe_ = nullptr;
    ISoundOut* soundOut_ = nullptr;
    UpdateJob update_;

    PeersScreen peers_;

    // --- LINK (game_link.cpp) ---
    LinkPlay linkPlay_;
    Player& player() override { return player_; }
    uint32_t drawRandom() override { return lcgAdvance(rng_); }
    void note(LogEventType type, const char* line) override { log_.push(type, line); }
    void payHeldFlag() override;
    DuelRoom duelRoom() const override;
    bool fightOnScreen() const override { return nav_ == Nav::Combat; }
    void showDuel(const PvpSession& s) override;
    void finishDuel();   // the shared fight ended here: its verdict goes up on LINK
    // A chaser reached this device: the screen that was up, held until the duel's verdict
    // has been read.
    struct CaughtFrom {
        Face face;
        Nav nav;
        int cursor;
        Fight fight;   // the walk's or the gauntlet's, when the chaser cut into one
    };
    std::unique_ptr<CaughtFrom> caughtFrom_;
    void cutInForDuel() override;
    void duelClosed() override;
    void openLinkScreen(uint64_t focus = 0);   // straight there, on that operator's row

    // --- ROCK THE DOCK (game_tourney.cpp) ---
    std::optional<TourneyRun> tourney_;
    ArenaScreen arena_;

    std::optional<StoryRun> story_;
    StoryReader storyReader_;
    ChaptersScreen chapters_;

    LinkScreen link_;

    // Draws a fresh bracket when no run is in play, else resumes the one that is.
    void openTourney() override;
    void startTourneyMatch() override;             // the operator's own match, live
    void leaveArena() override;
    void abandonArena() override;
    void finishTourneyMatch();                     // the bout is over: back to the bracket
    void settleTourneyBout(bool won);              // what it did to the run, and what it pays
    void awardTourneyPurse(int finalistLevel);     // the title's one lump
    std::unique_ptr<Shop> openShop_;
    ShopScreen shop_;

    // A reboot always boots PET.
    Face face_ = Face::Pet;
    VaultScreen vault_;
    RigShopScreen rigShop_;
    ItemsMenu items_;
    StatReader stat_;
    MergeScreen merge_;
    CrewScreen crew_;
    WarpPickerScreen warpPicker_;

    // Declining is an answer: Pet::eggOfferMade keeps an egg from being asked again.
    ItemOfferScreen itemOffer_;
    GearPrepScreen gearPrep_;

    RankUpNotice rankUp_;

    DeviceStatus device_;

    std::optional<Feeding> feeding_;
    FeedingScreen feedingScreen_;

    HackerScreen hacker_;

    LockoutScreen lockoutScreen_;

    DiskDecryption decryption_;
    DecryptionScreen decryptionScreen_;

    std::optional<CryptogramRun> cryptogramRun_;
    CryptogramScreen cryptogramScreen_;

    std::optional<ArcadeRun> arcade_;
    ArcadeScreen arcadeScreen_;

    std::optional<EggPick> eggPick_;
    EggPickScreen eggPickScreen_;

    Isolation isolation_;
    IsolationScreen isolationScreen_;

    Chromatophore chroma_;
    ChromaScreen chromaScreen_;

    HatchRevealScreen hatchReveal_;
    LineSelectScreen lineSelect_;

    EvolveScreen evolve_;

    CsfScreen csf_;

    ISaveStore* store_ = nullptr;
    SaveSchedule save_;

    uint32_t nowMs_ = 0;
    uint32_t lastInputMs_ = 0;
    uint32_t lastBeatMs_ = 0;
    uint32_t lastModelMs_ = 0;
    int beat_ = 0;
    bool dirty_ = true;
    uint32_t rng_;
};

} // namespace mal
