// walk_screens.h: what an explore walk puts on screen: its badge and control list over the
// habitat, the wild encounter and Wi-Fi events it stops at, the SHORTCUT picker, and the
// readout a wild fight leaves behind. The list a walk is armed from is expl_screen.h, and
// the shops it meets are storefront_screen.h.
#pragma once

#include <cstdint>

namespace mal {

class Framebuffer;
struct SpriteData;

// Explore-mode idle badge: a thin status line under the top track, drawn
// over the idle habitat while explore-mode is active. A pulsing cursor +
// "EXPL <label>" (the armed sub-area) and, right-anchored, the field of whichever
// mode the walk is in. Dual-coded (glyph + text + fraction), grayscale-safe.
// The badge's right-field state, dual-coded (a distinct WORD per mode so it reads in
// grayscale): WINS n/N (progress to the sub-boss) · BOSS READY · NEXT IN n (wins left
// before auto-progress steps off this rung) · FARM n/N | FARM LOW (a re-armed cleared
// sub. Bandwidth remaining) · DEPTH n (an endless zone's win count).
//
// AutoNext is what a CLEARED sub-area reads while auto-progress is armed, and it is the
// one mode that answers a question about the FUTURE: a re-farm has no boss left to
// unlock, so the streak is spent entirely on when the walk moves on, and the number the
// operator wants is how many wins are between them and the next rung. The Bandwidth pool
// FARM would show in that slot is already spelled out on the status line under the badge
// (Game::drawHabitat), so this costs nothing and stops the same number being drawn twice.
enum class ExploreBadgeMode { Wins, BossReady, AutoNext, Farming, Depth };
// `count`/`countMax` feed the numeric modes: Wins → "WINS count/countMax"; AutoNext →
// countMax-count wins remain ("NEXT IN n", or "NEXT NOW" at zero); Depth → "DEPTH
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

}  // namespace mal
