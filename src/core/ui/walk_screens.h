// walk_screens.h: what an explore walk draws: its badge and control list, its Wi-Fi events, the
// SHORTCUT picker, and the readout a wild fight leaves. The list it is armed from is expl_screen.h,
// and its shops storefront_screen.h.
#pragma once

#include <cstdint>

namespace mal {

class Framebuffer;
struct SpriteData;

// The badge over the habitat on a walk: "EXPL <label>", and on the right one WORD per mode, so it
// reads in grayscale.
enum class ExploreBadgeMode {
    Wins,       // "WINS count/of", toward the sub-boss
    BossReady,  // "BOSS READY"
    AutoNext,   // "NEXT IN count", the wins until the walk moves on, or "NEXT NOW" at 0
    Farming,    // "FARM count/of", the Bandwidth left, or "FARM LOW" at 0
    Depth,      // "DEPTH count"
};
struct ExploreBadge {
    ExploreBadgeMode mode = ExploreBadgeMode::Wins;
    int count = 0;
    int of = 0;
};
void drawExploreBadge(Framebuffer& fb, const char* label, const ExploreBadge& badge);

// The walk's action list, opened by A+C and then driven by plain A/B/C. STOP stays last, where a
// thumb looks for the way out.
enum class ExploreControlRow { Ping, Warp, AutoProgress, Sinkhole, Sound, Stop };
constexpr int kExploreControlRows = 6;

// OffInCfg: CFG lets no Event cue through, and a row reading ON over a silent device would lie.
enum class ExploreSound : uint8_t { On, Muted, OffInCfg };

struct ExploreControlView {
    int cursor = 0;
    bool hasWarpKey = false;          // false dims the WARP row: B on it is inert
    // Auto-progress, or in an endless zone its own auto-restart by name.
    const char* autoLabel = "AUTO-PROGRESS";
    bool autoOn = false;              // its ON/OFF, dual-coded by the word
    // Whether a held trap is spent on each wild. ON shows its count, so one with nothing to spend
    // says so.
    bool sinkholeOn = true;
    int sinkholesHeld = 0;
    ExploreSound sound = ExploreSound::On;
    // A FOOTER and not a row: what a win here pays, as a percentage of the flat base
    // (Game::exploreXpEfficiencyPct). Here is where a player decides to leave a rung they have
    // outgrown.
    int xpEfficiencyPct = 100;
};
void drawExploreControl(Framebuffer& fb, const ExploreControlView& v);

// What the pet does to the network glyph, by NetDiscovery (core/model/wifi_event.h): eaten whole
// when new, nibbled when known, left standing at home, and absent when nothing was found.
enum class WifiAbsorb { None, Whole, Nibble, Untouched };

struct WifiEventView {
    const char* sectorName = "";
    // What was FOUND, in words. WifiScreen::draw derives it from the same discovery as `absorb`, so
    // the two cannot disagree.
    const char* banner = "";
    const char* outcomeLine = "";
    // About the real network (Game::resolveNetworkDiscovery), and unrelated to the outcome. May be
    // empty.
    const char* discoveryLine = "";
    const SpriteData* pet = nullptr;
    // A second channel for what `discoveryLine` says, over kAbsorbBeats.
    WifiAbsorb absorb = WifiAbsorb::None;
    // The marquee's beat, and the faster FxClock the absorb runs on.
    int beat = 0;
    int fxBeat = 0;
};
void drawWifiEvent(Framebuffer& fb, const WifiEventView& v);

// The SHORTCUT picker, two lines a place: its name with what it offers (ITEMS / MODS / -n FRAG),
// and the key it spends, or NO <key> and dimmed.
struct WarpPickerRow {
    const char* name = "";
    const char* kind = "";
    const char* keyName = "";
    bool held = false;
};
constexpr int kWarpPickerMaxRows = 4;
void drawWarpPicker(Framebuffer& fb, const WarpPickerRow* rows, int rowCount,
                    int cursor);

// After a wild fight, about 2s of what it did to Bandwidth and Fragmentation: keep going, or go and
// defrag. None omits the FRAG line, Shielded is "FRAG SHIELDED", Rose is "FRAG +n".
enum class PostEncounterFragState { None, Shielded, Rose };
struct PostEncounterView {
    // From 0 it reads "LOW", since 0 -> 0 would look like nothing happened.
    int bwBefore = 0;
    int bwAfter = 0;
    int bwMax = 0;
    PostEncounterFragState fragState = PostEncounterFragState::None;
    int fragDelta = 0;               // the positive rise, read when fragState is Rose
    // "LVL 5  POWER +1", or null for no level this fight.
    const char* levelLine = nullptr;
};
void drawPostEncounter(Framebuffer& fb, const PostEncounterView& v);

}  // namespace mal
