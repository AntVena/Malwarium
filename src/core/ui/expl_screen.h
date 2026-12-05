// expl_screen.h: EXPL submenu + the wild-encounter intro / event screens it
// launches. The list is the NESTED area/sub-area ladder: a linear
// ladder of AREAS (Citrus Circuit → The Pirate Bayou), each holding 5 numbered
// SUB-AREAS. Area gating is LINEAR complete-to-advance: area N
// unlocks once area N-1's 5-stage gauntlet is cleared (`sectorCleared[]`); area 0 is
// always open. Within an open area every sub-area is reachable: you arm one (→
// explore-mode on the idle habitat) and clear it via a 10-win streak → its
// boss; clearing all 5 unlocks the AREA boss. Hacker Rank gates nothing (reward-only,
// ). Selecting a row hands off to explore-mode or the shared combat core.
#pragma once

#include "core/content/areas/area_defs.h"
#include "core/render/canvas.h"   // kActiveW: the category row's own text budget
#include "core/ui/layout.h"     // kMargin / kRowIcon: ...and its two insets
#include "core/ui/ui_state.h"   // ExplCat: the activity the list is showing

namespace mal {

class ContentRegistry;
class Framebuffer;
struct SpriteData;

// Aliases of the canonical area-ladder constants (area_defs.h): kAreaCount there
// is derived from the area-folder list itself, so this is the only place the
// ladder's size is named; adding an area (see that header) grows both without a
// second count to keep in sync. kExplSubAreas is the per-area sub-area count (5,
// the named stretches now the unit of progress rather than flavour).
constexpr int kExplSectors = kAreaCount;
constexpr int kExplSubAreas = kSubAreasPerArea;

// Nested EXPL list --------------------------------------------
// The list is a fixed sequence of rows: for each area, one AREA header row followed
// by its kExplSubAreas numbered SUB-AREA rows. Row `row` decodes to an (area, sub)
// pair via the helpers below (sub == -1 → the area header / area-boss row). The
// count is `explRowCount()`. State/selectability is derived from three durable flag
// blocks the caller owns:
//   areaCleared:      [kExplSectors]                    (area's 5-stage gauntlet beaten)
//   subCleared:       [kExplSectors * kExplSubAreas]    (sub-area's boss beaten)
//   subBossUnlocked:  [kExplSectors * kExplSubAreas]    (10-win streak unlocked its boss)
// Any block may be null (treated as all-false). Row-major index = area*kExplSubAreas+sub.
constexpr int kExplRowsPerArea = 1 + kExplSubAreas;      // header + 5 sub rows
// The ladder is BRACKETED by three SPECIAL rows, none of them an AreaDef: the DEEPWEB
// DIVE and the DARKWEB CRAWL above it (which draw as kDeepWebSector / kDarkWebSector,
// area_defs.h: one and two past the real ladder, so they stay terminal even as the
// ladder grows) and ROCK THE DOCK below it, the operator bracket held in The Pirate
// Bayou (content_tournament.h). Each is a single row with no sub-areas, and while
// locked each shows as an inert "??????" teaser, so the player knows it is coming.
//
// THEIR POSITIONS IN THIS SPACE ARE NOT WHAT THE PLAYER SEES. The row space is the
// flat address every state lookup and every save flag is keyed by, and the screen is
// the ACTIVITY PICKER over it (ExplCat, below), so the two endless rows are reached
// through ENDLESS, the ladder through STORY, and the arena row is never drawn; the
// ARENA category is drawn from its state. What stays fixed here is the addressing,
// which is why adding a category costs no row and moving one costs no migration.
constexpr int kExplLeadRows = 2;   // the DeepWeb Dive, then the DarkWeb Crawl
// ROCK THE DOCK's row. It has no place in any drawn level (the arena is one press off
// the category picker), but it keeps its address so explRowState decides every zone's
// unlock, the arena's included.
constexpr int kExplTailRows = 1;
inline int explRowCount() {
    return kExplLeadRows + kExplSectors * kExplRowsPerArea + kExplTailRows;
}
inline bool explRowIsDeepWeb(int row) { return row == 0; }
inline bool explRowIsDarkWeb(int row) { return row == 1; }
inline bool explRowIsTourney(int row) { return row == explRowCount() - 1; }
inline bool explRowIsSpecial(int row) {
    return explRowIsDeepWeb(row) || explRowIsDarkWeb(row) || explRowIsTourney(row);
}
// Area/sub decode is offset by the leading row. Only meaningful for a LADDER row
// (callers gate on explRowIsSpecial first); a special row returns a harmless sentinel.
inline int explRowArea(int row) { return (row - kExplLeadRows) / kExplRowsPerArea; }
// -1 for a header row, else the sub-area index (0..kExplSubAreas-1).
inline int explRowSub(int row) {
    return ((row - kExplLeadRows) % kExplRowsPerArea) - 1;
}

// The rendered/navigable state of a row. The WORD carries the meaning
// (dual-coded, grayscale-safe); colour is only emphasis. Selectable states are the
// ones A-cycle lands on and B acts upon (explRowSelectable).
enum class ExplRowState {
    AreaLocked,     // area's predecessor not cleared → "??????" + LOCKED
    AreaProgress,   // area open, boss not yet reachable → "n/5" cleared-sub count
    AreaBossReady,  // all 5 sub-areas cleared, area not → "> AREA BOSS" (selectable)
    AreaCleared,    // area's gauntlet beaten → BEAT, or DONE once the area has nothing
                    // left to teach this pet (the tag is settled with the "?n" count:
                    // see ExplListView's move-to-learn blocks)
    SubLocked,      // its AREA is locked → "??????" + LOCKED (open areas' subs never lock)
    SubOpen,        // armable, not yet won → OPEN (selectable → arm explore)
    SubExploring,   // the armed/running sub, boss not yet unlocked → EXPLORING (selectable)
    SubBossReady,   // 10-win streak unlocked its boss → "> FIGHT BOSS" (selectable;
                    // takes priority over EXPLORING so the action stays reachable)
    SubCleared,     // its boss beaten → BEAT (DONE once learned out, as above), but
                    // still RE-FARMABLE: selectable to re-arm explore for full XP+Bits +
                    // diminishing loot, so a beaten rung stays a training ground for a
                    // fresh pet that has learned none of its moves.
    DeepWebLocked,  // DeepWeb Dive, not all areas cleared → "??????" + LOCKED
    DeepWebOpen,    // every area cleared → "> DIVE" (selectable → arm the endless dive)
    DeepWebDiving,  // the endless dive is armed → DIVING (selectable → re-arm)
    DarkWebLocked,  // DarkWeb Crawl, the Silk Lode not cleared → "??????" + LOCKED
    DarkWebOpen,    // the Lode's gauntlet beaten → "> CRAWL" (selectable → arm it)
    DarkWebCrawling,// the crawl is armed → CRAWLING (selectable → re-arm)
    TourneyLocked,  // the arena, its area not reached yet → "??????" + LOCKED
    TourneyOpen,    // no run in progress → "> ENTER" (selectable → draw a fresh bracket)
    TourneyRunning, // a bracket is part-fought → IN PLAY (selectable → resume it)
};
// `tourneyRunning` is the one piece of state not derivable from the flag blocks: The
// arena's UNLOCK is just "is its area open" (explSectorOpen over `areaCleared`), but
// whether a bracket is half-fought lives in the run, not the ladder.
ExplRowState explRowState(int row, const bool* areaCleared, const bool* subCleared,
                          const bool* subBossUnlocked, int exploringSector,
                          int exploringSub, bool tourneyRunning = false);
// A-cycle lands / B acts only on selectable rows (skips headers-that-aren't-boss and
// locked rows). Pure function of the state.
bool explRowSelectable(ExplRowState s);

// The word in a row's right-anchored state tag. It carries the meaning, because colour
// on this screen is only emphasis. `movesToLearn` is that row's "?n" count (see
// ExplListView), which is the whole of what separates BEAT from DONE on a beaten row.
// Public so a gate can assert what a row SAYS rather than read it out of pixels.
const char* explRowTagWord(ExplRowState s, int movesToLearn);

// The width a category row's own two dim lines are held to: the gap from the glyph
// column to the right margin. Public because the blurb below is AUTHORED copy and a
// native gate measures it against this: a line that overruns travels (drawTextMarquee)
// rather than being cut, which costs the reader a still line for nothing.
constexpr int kExplCatTextW = kActiveW - kMargin - (kMargin + kRowIcon + 2);

// What each category is CALLED and what it is FOR, in the two lines its row draws. The
// id itself is ui_state.h's (Game holds it as a member); these are the words this
// screen puts on it. Public so a gate can assert what the picker says rather than read
// it out of pixels.
const char* explCatName(ExplCat c);
const char* explCatBlurb(ExplCat c);

// THE LEVEL IS THE LIST: which rows are drawn inside category `cat` at nav level
// `navArea` (-1 = the category's own top). ENDLESS is its two zone rows; STORY is one
// row per AREA at its top and that area's own block (the area-boss row + its
// sub-areas) inside one. So the drawn list is never longer than kExplSectors or
// 1+kExplSubAreas rows, whatever explRowCount() grows to.
//
// `explRowLandable` (Game) is the further "does the cursor stop here" filter on top of
// this: every landable row is in-level, but not the reverse (a locked area is shown as
// "??????" and skipped by the cursor).
inline bool explRowInLevel(int row, ExplCat cat, int navArea) {
    if (cat == ExplCat::Endless)
        return explRowIsDeepWeb(row) || explRowIsDarkWeb(row);
    if (cat != ExplCat::Story || explRowIsSpecial(row)) return false;
    if (navArea < 0) return explRowSub(row) < 0;      // area headers only
    return explRowArea(row) == navArea;               // that area's header + subs
}

// The widest the "?n" move-to-learn lead ever draws, as the string a row budget is
// measured against. Two digits is the ceiling, because a zone's pool is the kits of a
// handful of enemies. The gate that budgets every EXPL name against this asserts no
// shipped zone outgrows it (test_expl_names_stay_scrollable). Public because the budget
// has two readers and they must not each guess.
constexpr const char* kExplLearnLeadMax = "?99";

// Everything drawExplList renders. A view struct rather than a parameter list because
// the screen reads a dozen unrelated facts and a positional call of that length is
// unreadable at both ends (same reason as ShopRowView, below).
struct ExplListView {
    int cursor = 0;                  // focused row, 0..explRowCount()-1
    // The durable flag blocks: see the contract above. Any may be null (all-false).
    const bool* areaCleared = nullptr;
    const bool* subCleared = nullptr;
    const bool* subBossUnlocked = nullptr;
    int exploringSector = -1;        // the armed/running sub-area (or -1) → EXPLORING
    int exploringSub = -1;
    ExplCat cat = ExplCat::None;     // which activity is open: None draws the picker
    int navArea = -1;                // the nav level: see explRowInLevel above
    // How many STORY chapters the walk has written so far. The CHAPTERS row's own
    // readout, and what locks it: an archive with nothing in it is not a place to go.
    int storyChapters = 0;
    // The armed sub-area's win streak and the count that unlocks its boss, so the
    // frontier row answers "how close am I" where the choice is made, instead of only
    // on the habitat badge (drawExploreBadge).
    int streakWins = 0;
    int winsToBoss = 0;
    int bestDeepWebDepth = 0;        // the DeepWeb row's own progress readout (0 = none)
    int bestDarkWebDepth = 0;        // ...and the Crawl's, the same job for the same reason
    // The arena row's own progress readout: how many entrants are still standing in the
    // run in progress (0 = no run), and which round it is on. Like bestDeepWebDepth for
    // the dive, it lets the frontier row show progress on the picker itself.
    bool tourneyRunning = false;
    int tourneyAlive = 0;
    int tourneyRound = 0;
    // HOW MANY MOVES ARE LEFT HERE, per row: the count of moves the current pet could
    // still learn in each zone (Game::areaMovesToLearn and friends). Drawn as a "?n"
    // lead just left of the state tag: n things in this place the pet does not know yet.
    // A question mark marks it, because locked rows already draw as "??????" and the
    // glyph means "not seen yet" across the list. A plus would read as a modifier, which
    // is what it is on every other number the device draws.
    //
    // It is the one thing a ladder of CLEARED rows could not say. A cleared area is
    // still the only place some of its moves are findable, so without this a player
    // re-farming for a kit has no way to tell the zone that still owes them something
    // from the one they have learned out.
    //
    // These also settle the STATE TAG on a beaten row: a zone with a count left reads
    // BEAT and one with none reads DONE, so the screen never claims a place is finished
    // while it is still holding something (ExplRowState::AreaCleared/SubCleared).
    //
    // Blocks are row-major and may be null (nothing marked, the honest default for a
    // caller that has no pet to ask about). A locked row is never marked, so the count
    // cannot spoil a zone the player cannot reach yet.
    const int* areaMovesToLearn = nullptr;      // [kExplSectors]:   the top-level zone row
    const int* gauntletMovesToLearn = nullptr;  // [kExplSectors]:   the AREA GAUNTLET row
    const int* subMovesToLearn = nullptr;       // [kExplSectors * kExplSubAreas]
    int deepWebMovesToLearn = 0;                // ...and the two endless rows' own
    int darkWebMovesToLearn = 0;
    // `beat` drives one thing: a focused ZONE title (an area, the area-boss row, the
    // DeepWeb row) pulses, so a heading-shaped row still reads as the armed selection.
    int beat = 0;
};

// EXPL's list, at whichever of its three levels `v` describes: the ACTIVITY PICKER
// when v.cat is None, else the open category's rows one LEVEL at a time
// (explRowInLevel). Areas carry their own sector glyph (ICON_SECTOR_<AREA_ID>,
// resolved through `reg`: a missing one draws as an empty frame so the row keeps its
// layout).
void drawExplList(Framebuffer& fb, const ContentRegistry& reg, const ExplListView& v);

// Is category `c` reachable at all? LOCKED categories still draw (as a "??????" row,
// the same promise a locked zone makes) but the cursor skips them. STORY is never
// locked (area 0 is always open), and CHAPTERS opens the moment the walk has written
// its first chapter. Derived from the same flag blocks a row state is, so the picker
// and the level behind it can never disagree about whether there is anything there.
bool explCatOpen(ExplCat c, const ExplListView& v);

// Explore-mode idle badge: a thin status line under the top track, drawn
// over the idle habitat while explore-mode is active. A pulsing cursor +
// "EXPL <label>" (the armed sub-area) and, right-anchored, the field of whichever
// mode the walk is in. Dual-coded (glyph + text + fraction), grayscale-safe.
// The badge's right-field state, dual-coded (a distinct WORD per mode so it reads in
// grayscale): WINS n/N (progress to the sub-boss) · BOSS READY · NEXT IN n (wins left
// before auto-progress steps off this rung) · FARM n/N | FARM LOW (a re-armed cleared
// sub. Bandwidth remaining) · DEPTH n (the DeepWeb Dive win count).
//
// AutoNext is what a CLEARED sub-area reads while auto-progress is armed, and it is the
// one mode that answers a question about the FUTURE: a re-farm has no boss left to
// unlock, so the streak is spent entirely on when the walk moves on, and the number the
// operator wants is how many wins are between them and the next rung. The Bandwidth pool
// FARM would show in that slot is already spelled out on the status line under the badge
// (Game::drawHabitat), so this costs nothing and stops the same number being drawn twice.
enum class ExploreBadgeMode { Wins, BossReady, AutoNext, Farming, DeepDive };
// `count`/`countMax` feed the numeric modes: Wins → "WINS count/countMax"; AutoNext →
// countMax-count wins remain ("NEXT IN n", or "NEXT NOW" at zero); DeepDive → "DEPTH
// count"; Farming → count is Bandwidth left / countMax the pool. BossReady ignores them.
void drawExploreBadge(Framebuffer& fb, const char* label, int count, int countMax,
                      ExploreBadgeMode mode);

// Explore-control overlay: the walk's own action list, opened by the A+C chord over the
// habitat. A cursor list, like combat's Exploit picker: the chord opens it and then
// plain A/B/C drive it (A next row, B do it, C back out). The chord itself is never a
// navigation key inside a screen it opened: that is not what the Exploit chord is for,
// and A+C is awkward to hit besides, since A registers on its own first. STOP stays
// last, where a thumb parked on the bottom row expects the way out.
enum class ExploreControlRow { Ping, Warp, AutoProgress, Sinkhole, Sound, Stop };
constexpr int kExploreControlRows = 6;

// What the SOUND row reads. OffInCfg is CFG's SOUND letting no Event cue through: the
// row says so, since a switch reading ON under a silent device lies.
enum class ExploreSound : uint8_t { On, Muted, OffInCfg };

// What the AUTO row switches: auto-progress on a ladder walk, AUTO-REDIVE on a DeepWeb Dive.
enum class ExploreAutoRow : uint8_t { Progress, Redive };

struct ExploreControlView {
    int cursor = 0;
    bool hasWarpKey = false;          // false dims the WARP row: B on it is inert
    ExploreAutoRow autoRow = ExploreAutoRow::Progress;
    bool autoOn = false;              // the AUTO row's ON/OFF, dual-coded by the word
    // The SINKHOLES row: whether a held trap is spent on each wild, and how many are
    // held. ON reads with its count, so a switch with nothing to spend says so.
    bool sinkholeOn = true;
    int sinkholesHeld = 0;
    ExploreSound sound = ExploreSound::On;
    // A FOOTER stat under the rows, not a row: what a wild win on the armed rung
    // actually pays as a percentage of the flat base (Game::exploreXpEfficiencyPct). It
    // belongs on this screen because this is where the two decisions it informs are
    // made: whether to leave a rung the pet has outgrown, and whether to let
    // auto-progress keep walking it.
    int xpEfficiencyPct = 100;
};
void drawExploreControl(Framebuffer& fb, const ExploreControlView& v);

// Sector accessors ("difficulty-scaled by sector tier"): sector identity
// is data owned by this file; Game reads it through these rather than duplicating
// the roster. `explSectorOpen` implements the linear gate: sector 0 is always open,
// sector N>0 opens once `sectorCleared[N-1]` is set (a null array = only sector 0).
// `explSubAreaName` returns sector `sector`'s sub-area `idx` (0..kExplSubAreas-1).
bool explSectorOpen(int idx, const bool* sectorCleared);
int explSectorTier(int idx);
const char* explSectorName(int idx);
// The area's SHORT name for the walk badge (AreaDef::badge): the display name whole when
// a row names none, which the badge-fit gate then measures like any other.
const char* explSectorBadge(int idx);
const char* explSubAreaName(int sector, int idx);

// Zone-completion Title: clearing sector `idx`'s boss/gauntlet grants
// this equippable, player-level Title (Citrus Circuit → "CERTIFIED DOWNLOADER",
// The Pirate Bayou → "LEECH LORD"). One Title per sector: the unlock/equip state
// lives in Game (persisted); the name string is sector-owned data. Out-of-range
// returns "".
const char* sectorTitle(int idx);

// Encounter intro: a wild malbeast + the Fight/Flee/Sinkhole choice.
struct EncounterIntroView {
    const char* enemyName = "";
    const SpriteData* enemySprite = nullptr;
    // The depth level: always set for a wild encounter (this screen never fires for Sim
    // dummies/bosses), so it's shown as a plain number.
    int level = 0;
    int diffPips = 0;
    // The held bypass item's name, which labels the third row; null hides the row.
    const char* bypassName = nullptr;
    int choice = 0;
    int beat = 0;
};
void drawEncounterIntro(Framebuffer& fb, const EncounterIntroView& v);

// How much of the network glyph the pet gets through on a Wi-Fi event: the picture of
// the discovery beat's reward, matched to NetDiscovery (core/model/wifi_event.h). Eaten
// whole for a network it has never seen, nibbled for one it is merely fond of, left
// standing for its own home turf, and absent entirely when the radio queued nothing to
// find.
enum class WifiAbsorb { None, Whole, Nibble, Untouched };

// Wi-Fi network event: a self-contained typed event that resolves in place: the banner +
// the rolled sub-outcome's flavor line + a B-continue hint band.
//
// The pet stands on this screen the way it does on the walk it was interrupted from, and
// takes the network in.
struct WifiEventView {
    const char* sectorName = "";
    // What the radio actually FOUND, in words. The caller derives it from the same
    // discovery state `absorb` is derived from (WifiScreen::draw), so the headline,
    // the sweep and the two lines below can never disagree about whether anything was
    // found.
    const char* banner = "";
    const char* outcomeLine = "";
    // The independent real-network-discovery beat (Game::resolveNetworkDiscovery), drawn
    // above the banner: a second, unrelated flavor line on the same screen. May be empty.
    const char* discoveryLine = "";
    const SpriteData* pet = nullptr;
    // How far the ICON_EVENT_WIFI glyph dissolves (FX_ABSORB, core/render/absorb.h) over
    // kAbsorbBeats. The sweep is a second channel for what `discoveryLine` already says
    // in words, so a grayscale screen still reads, and an untouched glyph is as much a
    // statement as an eaten one.
    WifiAbsorb absorb = WifiAbsorb::None;
    // The heartbeat (the marquee's own pace), and the faster dissolve clock
    // (FxClock) the absorb is paced on.
    int beat = 0;
    int fxBeat = 0;
};
void drawWifiEvent(Framebuffer& fb, const WifiEventView& v);

// Storefront name accessors: each sector has an item shop AND a mod shop.
// `shopName` is the item storefront's banner ("BYTE TO EAT" / "PIER-TO-PEER" /
// "MOOR-TO-MOOR"); `modShopName` is the mod storefront's ("CHIP SHOP" / "PLUNDER
// PORT" / "MOOR TO MODS"). Both fall back to sector 0's storefront for an
// out-of-range sector. A storefront's actual LISTINGS (arbitrary-length, priced in
// Bits + item costs) are resolved through Game's shopListing* accessors, which
// have the ContentRegistry to turn an id into a display name.
const char* shopName(int sector);
const char* modShopName(int sector);

// One rendered shop row for drawShop: resolved display strings/counts so the
// render layer stays registry-agnostic (Game resolves ids -> names via
// shopListingName/shopListingDescription/etc, ShopScreen::draw).
struct ShopRowView {
    const char* name = "";
    int bitsPrice = 0;
    int stock = 0;                                    // remaining THIS visit
    int costCount = 0;                                 // 0..kMaxShopCostItems
    const char* costName[kMaxShopCostItems] = {};
    int costQty[kMaxShopCostItems] = {};
    // What the SHOPPER already has of this row's goods, and the ceiling on it
    // (0 = uncapped). A mod row is the un-equipped spare pool against MOD STORAGE
    // (Game::shopListingHeld / shopListingHeldCap), drawn as the "HAVE n/cap" the mod
    // detail panel uses (mods_screen.h), and a full pool is what the STORAGE FULL buy
    // reason names, so the row carries the number that reason is derived from. An
    // uncapped row (an item stack) draws no HAVE column at all: with no ceiling to
    // measure against it would only cost the name the width it reads in.
    int held = 0;
    int heldCap = 0;
};

// The tightest description budget on any screen: a storefront squeezes the selected
// row's own prose between the last listing and the buy reason. This is the worst case,
// a storefront stocking the full kShopMaxRows. A shop with one or two listings leaves
// several times as much room. Public so a content row stocked by an area shop
// (content/areas/<id>/area.cpp) can be held to the worst case, since anything longer
// is truncated when the shop is full.
constexpr int kShopDescLines = 3;

// Shop event: a storefront explore event (item shop OR mod shop, same chrome): the
// storefront banner, an arbitrary-length list of rows (windowed + scrollable past
// kShopVisibleRows, mirroring the Rig Shop's list, game_rig_shop.h), the player's
// wallet, the selected row's description, and a hint band (A NEXT / B BUY / C LEAVE).
// Dual-coded (counts + text), grayscale-safe. No new art; reuses the event chrome.
struct StorefrontView {
    const char* storeName = "";
    int walletBits = 0;
    const ShopRowView* rows = nullptr;
    int rowCount = 0;
    int cursor = 0;                  // the SELECTED row
    const char* selectedDescription = "";
    const char* statusLine = "";     // why a buy is (un)available for the selected row
    int beat = 0;
};
void drawShop(Framebuffer& fb, const StorefrontView& v);

// The SHORTCUT picker: where a warp key can jump to in the armed area, one two-line row
// each. The header carries the verb ("SHORTCUT TO..."), so every row is a place. The
// destination's name with what it offers opposite (ITEMS / MODS / the rest's -n FRAG), and under it
// the key it spends, or NO <key> when the bag lacks it. A row with no key is dimmed and
// says so in words, so it reads in grayscale. No new art; reuses list chrome.
struct WarpPickerRow {
    const char* name = "";
    const char* kind = "";
    const char* keyName = "";
    bool held = false;
};
constexpr int kWarpPickerMaxRows = 4;
void drawWarpPicker(Framebuffer& fb, const WarpPickerRow* rows, int rowCount,
                    int cursor);

// Post-encounter status readout: after a WILD (non-boss,
// non-Sim) fight resolves win or loss, a brief ~2s overlay shows the persistent
// BANDWIDTH spend + FRAGMENTATION change it just caused, before returning to the
// habitat, so the player knows whether to keep exploring or go defrag. The
// fragmentation half is tri-state, dual-coded by word:
//   None:     frag wasn't in play this encounter (row omitted entirely).
// Shielded: 's Bandwidth shield covered the tax ("FRAG SHIELDED").
//   Rose:     the tax landed ("FRAG +n", `fragDelta` is that positive n).
enum class PostEncounterFragState { None, Shielded, Rose };
struct PostEncounterView {
    // This fight's Bandwidth before/after, against the cap. bwBefore==0 reads as
    // "BANDWIDTH x/max  LOW" (nothing was left to spend) instead of a numeric delta,
    // since 0 -> 0 would otherwise look like "nothing happened".
    int bwBefore = 0;
    int bwAfter = 0;
    int bwMax = 0;
    PostEncounterFragState fragState = PostEncounterFragState::None;
    int fragDelta = 0;               // the positive rise, read when fragState is Rose
    // The stat gained from a level-up (e.g. "LVL 5  POWER +1"), or nullptr for no
    // level-up this fight. The caller pre-formats it (it owns the stat labels); a gain is
    // drawn in the CALM zone, dual-coded by the WORD + signed number.
    const char* levelLine = nullptr;
};
void drawPostEncounter(Framebuffer& fb, const PostEncounterView& v);

} // namespace mal
