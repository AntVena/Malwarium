// test_gates.h (what every native gate unit shares): the includes, the CHECK
// macro in both its harness flavours, and the fixtures more than one unit drives.
//
// The gates themselves live in test_<subject>.cpp beside this file; test_main.cpp
// holds the roster and main(). A helper belongs HERE only once a second unit needs
// it: one that drives a single subject stays private to that unit, where a reader
// looking at the test can see what it does without leaving the file.
#pragma once
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "core/app/game.h"
#include "core/app/game_internal.h"   // kMergeRecipes: item earn-path coverage guard
#include "core/app/pedia_requests.h"
#include "core/app/pedia_state.h"
#include "core/content/areas/darkweb_crawl/area.h"
#include "core/content/areas/deepweb_dive/area.h"
#include "core/content/content_passives.h"
#include "core/content/content_tables.h"
#include "core/content/effect_text.h"
#include "core/content/registry.h"
#include "core/model/event_log.h"
#include "core/model/hacker_rank.h"
#include "core/model/inventory.h"
#include "core/model/combat.h"
#include "core/model/combat_factory.h"
#include "core/model/loadout.h"
#include "core/model/mod_fit.h"
#include "core/model/move_learning.h"
#include "core/model/move_loadout.h"
#include "core/model/move_pools.h"
#include "core/model/pet_model.h"
#include "core/model/save.h"
#include "core/model/stacker.h"
#include "core/model/stat_tiers.h"
#include "core/device/battery_sampler.h"
#include "core/device/panel_power.h"
#include "core/device/serial_format.h"
#include "core/net/audit_capture.h"
#include "core/net/capture_session.h"
#include "core/net/eapol.h"
#include "core/net/handshake_ledger.h"
#include "core/net/ledger_file.h"
#include "core/net/network_ledger.h"
#include "core/net/pcap.h"
#include "core/net/pcap_naming.h"
#include "core/net/frame_inbox.h"
#include "core/net/peer_ledger.h"
#include "core/net/peer_link.h"
#include "core/net/radio_choice.h"
#include "core/net/sweep_clock.h"
#include "core/net/pvp_link.h"
#include "core/net/download_meter.h"
#include "core/net/tar_extract.h"
#include "core/net/tar_reader.h"
#include "core/net/update_manifest.h"
#include "core/net/version_marker.h"
#include "core/model/pvp_battle.h"
#include "core/render/absorb.h"
#include "core/render/canvas.h"
#include "core/render/color.h"
#include "core/render/font.h"      // textWidth: mirroring a screen's own layout maths
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/arch_screen.h"
#include "core/ui/carousel.h"
#include "core/ui/cfg_pickers.h"
#include "core/ui/cfg_rows.h"
#include "core/ui/cfg_screen.h"
#include "core/net/update_source.h"
#include "core/ui/qr_screen.h"
#include "core/ui/update_screen.h"
#include "core/ui/combat_screen.h"
#include "core/ui/expl_picker.h"
#include "core/ui/expl_screen.h"
#include "core/ui/storefront_screen.h"
#include "core/ui/walk_screens.h"
#include "core/ui/modals.h"
#include "core/ui/train_screen.h"
#include "core/app/game_rig_shop.h"  // rigSpec: the Rig Shop shares the readout rails
#include "core/app/game_internal.h"  // kRigRowPitch: the SHOP row geometry
#include "core/ui/button_hints.h"
#include "core/ui/cache_yield_screen.h"
#include "core/ui/items_screen.h"
#include "core/ui/stat_points_screen.h"
#include "core/ui/maint_screen.h"
#include "core/ui/mods_screen.h"
#include "core/ui/collect_screen.h"
#include "core/ui/stat_index.h"
#include "core/ui/stat_pages.h"
#include "core/ui/stat_rows.h"
#include "generated/assets.h"
#include "tunables.h"
#include "version.h"

// Mirrors items_screen.cpp's content-area top (kRowTop) for pixel assertions.
constexpr int kItemsRowTop = 26;

// Button press edge (the common case in these gates).
inline mal::ButtonEvent press(mal::Button b) { return {b, true, false}; }
// A CombatView seating these two sprites from these sides; a test sets any other field
// it is about by name.
inline mal::CombatView fightView(const mal::SpriteData* player, const mal::SpriteData* enemy,
                                 const mal::CombatSides& sides = {}) {
    mal::CombatView v;
    static const mal::ContentRegistry kContent = mal::ContentRegistry::embedded();
    v.content = &kContent;
    v.playerSprite = player;
    v.enemySprite = enemy;
    v.sides = sides;
    return v;
}
inline mal::ButtonEvent lift(mal::Button b) { return {b, false, false}; }

// A COMPLETE C press: down and up. On a list C is a tap/hold pair (a tap cancels, a
// hold walks the cursor backward, Game::listBackStep), so the press edge alone is only
// half of one and settles nothing. Off a list the release is inert and this is just the
// press. Every gate that means "back out of here" wants this rather than press(C).
inline void tapC(mal::Game& g) {
    g.onButton(press(mal::Button::C));
    g.onButton(lift(mal::Button::C));
}

// A COMPLETE A press. On a list A's hold repeats the step, so a press never released
// keeps stepping on the next tick; a gate that ticks after stepping wants this.
inline void tapA(mal::Game& g) {
    g.onButton(press(mal::Button::A));
    g.onButton(lift(mal::Button::A));
}

// A COMPLETE B press. Five screens read B as a tap/hold pair. The ITEMS list once
// Type-Tabs is owned, the MOVES picker, the Hacker VAULT once Bulk-Open is owned, the
// CFG Factory Reset, and ROCK THE DOCK's bracket (tap starts the bout, hold opens the
// focused entrant's scout sheet), and on those the press edge only ARMS. Elsewhere the
// release is inert. Use this wherever a gate means "accept this row"; use a bare
// press(B) followed by a tick only when the gate is deliberately driving a hold.
inline void tapB(mal::Game& g) {
    g.onButton(press(mal::Button::B));
    g.onButton(lift(mal::Button::B));
}

using namespace mal;

// The device's sound output, keeping every cue it is asked for.
struct RecordingSound : ISoundOut {
    struct Cue {
        Sound sound;
        int volumePercent;
    };
    std::vector<Cue> cues;
    void play(Sound s, int volumePercent) override { cues.push_back({s, volumePercent}); }
    int count(Sound s) const {
        int n = 0;
        for (const Cue& c : cues) n += c.sound == s;
        return n;
    }
};

// The steps an ITEMS or VAULT row takes, by item id: a gate names the item it stocked.
// An unknown id does nothing, as picking a row that is not there would.
inline void useItem(Game& g, const char* id) {
    if (const ItemDef* d = g.content().item(id)) g.useItem(*d, ItemUseFrom::Bag);
}
inline void openCache(Game& g, const char* id) {
    if (const ItemDef* d = g.content().item(id)) g.openSealedCache(*d);
}
inline void bulkOpenCaches(Game& g, const char* id) {
    if (const ItemDef* d = g.content().item(id)) g.openWholeStack(*d);
}

// AUTO-PROGRESS set either way through the overlay's own toggle (its A+C chord).
inline void setAutoProgress(Game& g, bool on) {
    if (g.operatorRecord().autoProgress != on) g.toggleAutoProgress();
}

// Every STORY chapter marked read, so a gate driving the walk is never stopped by one.
// A chapter firing mid-walk has gates of its own (test_story.cpp); a gate about loot or
// Wi-Fi rolls should not have to page through the premise to reach what it measures.
inline void markEveryStoryRead(Game& g) {
    for (int i = 0, n = storyEntryCount(); i < n; ++i) g.markStoryRead(storyEntryAt(i).chapter);
}

// In-memory ISaveStore for the persistence gates (the test tier of the seam).
class MemSaveStore : public ISaveStore {
public:
    std::vector<uint8_t> load() override { return blob_; }
    bool save(const std::vector<uint8_t>& d) override { blob_ = d; return true; }
    void clear() override { blob_.clear(); }
    const std::vector<uint8_t>& bytes() const { return blob_; }
private:
    std::vector<uint8_t> blob_;
};

// A store that can be told to refuse a write. The heap guard's refusal is already
// drivable (setHeapProbe); this is the other half: the save was built and handed over,
// and the MEDIUM said no, which on device is a short NVS write.
class RefusingSaveStore : public ISaveStore {
public:
    std::vector<uint8_t> load() override { return blob_; }
    bool save(const std::vector<uint8_t>& d) override {
        ++attempts;
        if (refuse) return false;          // whatever was on "flash" stays there
        blob_ = d;
        return true;
    }
    void clear() override { blob_.clear(); }
    const std::vector<uint8_t>& bytes() const { return blob_; }
    bool refuse = false;
    int attempts = 0;
private:
    std::vector<uint8_t> blob_;
};

// The Bits an achievement pays on unlock, read off its own row. Gates that check a
// wallet after an action that also EARNS something use this instead of restating the
// number, so retuning a reward doesn't need a test edit to go with it.
inline int achBitsReward(const char* id) {
    const AchievementDef* d = achievementById(id);
    if (!d) return 0;
    int n = 0;
    for (const AchievementReward& r : d->rewards)
        if (r.kind == AchievementReward::Kind::Bits) n += r.magnitude;
    return n;
}

// Dual-mode gate runner. The gate bodies in the units beside this header are the
// single source of truth; they run under two harnesses depending on how the file is
// compiled:
//   * ctest (CMake `mal_tests`):  the counting CHECK + hand-rolled main().
//   * `pio test -e native`:       PlatformIO's runner, on the Unity C test framework
//                                  it bundles (not the game engine): CHECK maps to a
//                                  Unity assertion and each gate is a RUN_TEST
//                                  (PlatformIO defines PIO_UNIT_TESTING for test builds).
// The gate roster lives once in test_main.cpp's MAL_RUN_ALL_GATES so the two
// harnesses can never drift out of sync.
#ifdef PIO_UNIT_TESTING
#include <unity.h>
#define CHECK(cond) TEST_ASSERT_TRUE(cond)
#else
extern int g_failures;   // defined in test_main.cpp
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);    \
            ++g_failures;                                                    \
        }                                                                    \
    } while (0)
#endif

// --- Shared fixtures -------------------------------------------------------
//
// Drivers more than one gate unit needs. Each walks the real input/tick path
// rather than reaching past it, so a gate that says "get to a wild encounter"
// exercises the same code the device does on the way there.

// A region has a grayscale-bright pixel (the white glyph reads against the dark
// #14171c paper without colour): the non-colour channel these icons live on.
inline bool anyLitGray(const Framebuffer& fb, int x0, int y0, int x1, int y1) {
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (luminance(fb.get(x, y)) > 0.12f) return true;
    return false;
}

// A page drawn on its own, off a blank panel.
template <typename Draw>
Framebuffer drawn(Draw draw) {
    Framebuffer fb(kActiveW, kActiveH);
    fb.clear(palColor(Pal::PAPER));
    draw(fb);
    return fb;
}

// The screen the game is on, drawn whole.
inline Framebuffer rendered(const Game& g) {
    return drawn([&](Framebuffer& fb) { g.render(fb); });
}

// Where `s` is drawn in colour `c`, whole and in the regular face, or false.
inline bool finds(const Framebuffer& fb, const char* s, Rgb565 c, int* atX = nullptr,
                  int* atY = nullptr) {
    const int w = textWidth(s);
    Framebuffer word(kActiveW, kFontH);
    word.clear(0);
    drawText(word, 0, 0, s, 0xFFFF);
    // One lit pixel of the word rules out most places before the rest are read.
    int litX = 0, litY = 0;
    for (int i = 0; i < w * kFontH; ++i)
        if (word.get(i / kFontH, i % kFontH) != 0) {
            litX = i / kFontH;
            litY = i % kFontH;
            break;
        }
    const bool blank = word.get(litX, litY) == 0;
    for (int y = 0; y + kFontH <= fb.height(); ++y)
        for (int x = 0; x + w <= fb.width(); ++x) {
            if (!blank && fb.get(x + litX, y + litY) != c) continue;
            bool here = true;
            for (int i = 0; i < w && here; ++i)
                for (int j = 0; j < kFontH && here; ++j)
                    here = (word.get(i, j) != 0) == (fb.get(x + i, y + j) == c);
            if (!here) continue;
            if (atX) *atX = x;
            if (atY) *atY = y;
            return true;
        }
    return false;
}

// Whether the screen says `words`, in any ink a screen says things in.
inline bool shows(const Game& g, const char* words) {
    const Framebuffer fb = rendered(g);
    for (const Pal ink : {Pal::INK, Pal::INK_DIM, Pal::ACCENT, Pal::HOT, Pal::CALM})
        if (finds(fb, words, palColor(ink))) return true;
    return false;
}

// shows(), for a line drawn at twice the size: every other pixel of it is the plain word.
inline bool showsBig(const Game& g, const char* words) {
    const Framebuffer fb = rendered(g);
    for (int odd = 0; odd < 4; ++odd) {
        Framebuffer half(fb.width() / 2, fb.height() / 2);
        for (int y = 0; y < half.height(); ++y)
            for (int x = 0; x < half.width(); ++x)
                half.set(x, y, fb.get(2 * x + (odd & 1), 2 * y + (odd >> 1)));
        for (const Pal ink : {Pal::INK, Pal::ACCENT})
            if (finds(half, words, palColor(ink))) return true;
    }
    return false;
}

// Every egg line earned, so an egg is a choice.
inline void earnEveryLine(Game& g) {
    for (const EggLineDef* line : g.content().allEggLines())
        if (line->gatedBy) g.unlockAchievement(line->gatedBy);
    while (g.achBannerHeld()) g.onButton(press(Button::C));
}

// Whether `words` stand on the row at `y`, wherever else they are drawn.
inline bool onRow(const Framebuffer& fb, const std::string& words, Pal ink, int y) {
    if (y < 0 || y + kFontH > kActiveH) return false;
    Framebuffer row(kActiveW, kFontH);
    for (int j = 0; j < kFontH; ++j)
        for (int x = 0; x < kActiveW; ++x) row.set(x, j, fb.get(x, y + j));
    return finds(row, words.c_str(), palColor(ink));
}

// Whether two pieces of text share a row.
inline bool beside(const Framebuffer& fb, const std::string& a, Pal inkA, const std::string& b,
                   Pal inkB) {
    int y = -1;
    return finds(fb, a.c_str(), palColor(inkA), nullptr, &y) && onRow(fb, b, inkB, y);
}

// Whether a line of button hints is drawn: `s` whole, its words in `verbs` and its buttons in
// the accent.
inline bool hints(const Framebuffer& fb, const char* s, Pal verbs) {
    Framebuffer line(kActiveW, kFontH);
    line.clear(0);
    drawButtonHint(line, 0, 0, s, palColor(verbs));
    const Rgb565 word = palColor(verbs), button = palColor(Pal::ACCENT);
    const int w = textWidth(s);
    for (int y = 0; y + kFontH <= kActiveH; ++y)
        for (int x = 0; x + w <= kActiveW; ++x) {
            bool here = true;
            for (int i = 0; i < w && here; ++i)
                for (int j = 0; j < kFontH && here; ++j) {
                    const Rgb565 want = line.get(i, j), got = fb.get(x + i, y + j);
                    here = want ? got == want : got != word && got != button;
                }
            if (here) return true;
        }
    return false;
}
inline bool hints(const Game& g, const char* s, Pal verbs) {
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    return hints(fb, s, verbs);
}

// snprintf into a string, for the words a screen builds out of numbers.
template <typename... Args>
std::string fmt(const char* format, Args... args) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), format, args...);
    return buf;
}

// Whether the screen `g` is on says `s`, in the palette colour `c`.
inline bool says(const Game& g, const char* s, Pal c) {
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    return finds(fb, s, palColor(c));
}

// True if any pixel in [x0,x1)×[y0,y1) differs between two framebuffers.
//
// This is what "the slot is clear" means when a screen stands in a PLACE
// (Game::habitatScene). The panel behind an icon is not blank `paper`, so the claim is
// made against a frame that differs only in the thing under test, which says it about
// the icon rather than about the whole screen.
inline bool regionDiffers(const Framebuffer& a, const Framebuffer& b,
                          int x0, int y0, int x1, int y1) {
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (a.get(x, y) != b.get(x, y)) return true;
    return false;
}

// Whether two frames are the same picture.
inline bool sameFrame(const Framebuffer& a, const Framebuffer& b) {
    return !regionDiffers(a, b, 0, 0, kActiveW, kActiveH);
}

inline bool anyNonPaper(const Framebuffer& fb, int x0, int y0, int x1, int y1) {
    const Rgb565 paper = palColor(Pal::PAPER);
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (fb.get(x, y) != paper) return true;
    return false;
}

// Sample each gauge cell centre, desaturate, and confirm the lit-cell COUNT
// (the non-colour fill-level channel) matches the value at every zone colour.
inline int litCellsGray(const Framebuffer& fb, int gx, int gw, int rowY) {
    const int cellW = gw / 10;
    int lit = 0;
    for (int i = 0; i < 10; ++i) {
        int cx = gx + i * cellW + cellW / 2;
        int cy = rowY + 5;  // gauge is 10px tall
        if (luminance(fb.get(cx, cy)) > 0.12f) ++lit;  // grayscale threshold
    }
    return lit;
}

// Walk the HACKER carousel to `slot` and enter it: the A+C chord flips the face
// first, so a caller mid-submenu is backed out to idle before the chord is spent.
inline void enterHackerSlot(Game& g, HackerSlotId slot) {
    while (g.nav() != Game::Nav::Idle) tapC(g);
    g.onButton({Button::A, true, true});                  // A+C -> hacker face
    g.onButton(press(Button::A));
    while (hackerCarouselSlots()[g.cursor()].id != slot) g.onButton(press(Button::A));
    g.onButton(press(Button::B));
}

// Walk the carousel cursor from idle to the slot routing to `id`, then enter it.
inline void enterSlot(Game& g, SubmenuId id) {
    g.onButton(press(Button::A));                     // idle A -> cursor @ slot 0
    while (carouselSlots()[g.cursor()].id != id)
        g.onButton(press(Button::A));
    g.onButton(press(Button::B));                     // B -> enter the submenu
}

// Fresh boot now opens the line-select modal when >1 egg line is unlocked
// (Ransomware + Phishing). These gates predate line-select, so pick the first line
// (Ransomware) to lay its egg and match the historical straight-to-egg behaviour. A
// no-op when the modal isn't up (e.g. a save-store boot that loaded a live pet).
// Play out a DISK DECRYPTION board without cracking it, and dismiss the verdict: the
// egg keeps its full clock and the run costs nothing. Deterministic by construction:
// B alone never cycles a colour, so every row is locked in as GGG, and the hatch board
// bars duplicate colours in the key, so GGG is a code it cannot have drawn.
// The first egg of a line lays onto its board paused under the one-time hatch
// briefing (game_onboard.cpp). C skips it, which is what every helper that plays a
// hatch board does first, so a gate about the board is not a gate about the briefing.
inline void skipHatchBrief(Game& g) {
    if (g.gameBrief().intro()) g.onButton(press(Button::C));
}

inline void settleDecryption(Game& g) {
    skipHatchBrief(g);
    if (!g.inDecryption()) return;
    for (int i = 0; i < kDecryptionAttempts * kDecryptionSlots; ++i)
        g.onButton(press(Button::B));
    g.onButton(press(Button::B));   // the verdict -> idle
}

// Play a DISK DECRYPTION board out on the FIRST guess, by reading the key straight off
// the model: the one thing a player can't do, and the only way a test gets a
// deterministic crack out of a seeded code.
inline void crackDecryption(Game& g) {
    skipHatchBrief(g);
    if (!g.inDecryption()) return;
    for (int s = 0; s < kDecryptionSlots; ++s) {
        const int want = g.decryption().codeAt(s);
        for (int i = 0; i < kDecryptionColours && g.decryption().guess(s) != want; ++i)
            g.onButton(press(Button::A));
        g.onButton(press(Button::B));
    }
    g.onButton(press(Button::B));   // the verdict -> idle
}

// Commit line-select onto the first unlocked line and settle whatever hatch minigame
// that line opens, leaving the egg incubating at idle. Every line plays one at
// lay-time now, so getting to "an egg is sitting there" always costs this.
// ...and answers the Boot Accelerator offer the egg makes at rest (game_offer.cpp)
// with "not now" up front, so a gate about egg-phase idle starts AT idle. The offer
// itself is gated on its own (test_items.cpp).
inline void pickFirstEggLine(Game& g) {
    if (g.inLineSelect()) g.onButton(press(Button::B));
    settleDecryption(g);
    g.livePet().eggOfferMade = true;
}

// Helper: advance the cinematic past hold + flash into the reveal.
inline void advanceToReveal(Game& g, uint32_t& t) {
    for (int i = 0; i < kEvoHoldBeats + kEvoFlashBeats + 1; ++i)
        g.tick(t += kHeartbeatMs);
}

// A chord press edge (both A+C held): the pet-side Exploit gesture.
inline mal::ButtonEvent chordAC() { return {Button::C, true, true}; }

// Walk the cursor from idle to a given submenu and enter it (mirrors the
// dump_frame nav helper) so a screen can be driven for a render assertion.
inline void enterSubmenuId(Game& g, SubmenuId id) {
    g.onButton(press(Button::A));                 // idle A -> carousel @ slot 1
    while (carouselSlots()[g.cursor()].id != id)
        g.onButton(press(Button::A));
    g.onButton(press(Button::B));                 // enter the submenu
}

// Walk ARCH to a STORED pet's record, whichever family shelf it happens to be on.
// The picker's groups and the rows inside them are SCANNED rather than counted: which
// shelf a pet sits on is a property of its line, and both the family order
// (kCreatureLines) and the rack's contents are content that moves. Leaves the game in
// that pet's L3 record with its action set open.
// Back out of wherever the menu was left, so an ARCH walk always starts from the
// carousel. The same guard enterArcadeCabinet keeps, and for the same reason: these
// helpers are called in sequence and each one's commit lands somewhere different.
inline void archBackToIdle(Game& g) {
    for (int i = 0; i < 4 && (g.nav() == Game::Nav::Detail ||
                              g.nav() == Game::Nav::Submenu ||
                              g.nav() == Game::Nav::Cursor); ++i)
        tapC(g);
}

// Walk the ARCH picker (ALREADY OPEN) to a stored pet's record. Split from the entry
// walk below because the two-room state (a pet on the rack and none active) cannot be
// backed out of to the carousel: C from the picker returns to line-select there, so a
// gate already standing on ARCH has to stay on it.
inline void archOpenStoredPet(Game& g, const char* creatureId) {
    const int groups = g.archPickRowCount();
    // From row 1, past NEW EGG: that row is an ACTION, and B on it opens a hatch
    // confirm rather than a shelf. Walking it by accident would lay an egg.
    for (int i = 1; i < groups; ++i) {
        // Bounded, never `while`: a helper that walks the UI must fail its gate when the
        // UI stops agreeing with it, not spin forever with no output.
        for (int k = 0; k < groups && g.archScreen().pickRow() != i; ++k)
            g.onButton(press(Button::A));
        CHECK(g.archScreen().pickRow() == i);
        g.onButton(press(Button::B));                 // open the group
        const int rows = g.archRowCount();
        for (int j = 0; j < rows; ++j) {
            if (g.archFocusedPetId() &&
                std::strcmp(g.archFocusedPetId(), creatureId) == 0) {
                g.onButton(press(Button::B));         // open its record
                return;
            }
            g.onButton(press(Button::A));
        }
        tapC(g);                                      // back to the picker (C is a tap/hold)
    }
}

inline void enterArchStoredPet(Game& g, const char* creatureId) {
    archBackToIdle(g);
    enterSubmenuId(g, SubmenuId::Arch);
    archOpenStoredPet(g, creatureId);
}

// Walk ARCH to the ACTIVE pet's record: the Store action.
inline void enterArchActivePet(Game& g) {
    archBackToIdle(g);
    enterSubmenuId(g, SubmenuId::Arch);
    for (int k = 0; k < g.archPickRowCount() && g.archScreen().pickRow() != 1; ++k)
        g.onButton(press(Button::A));                            // NEW EGG, then ACTIVE
    CHECK(g.archScreen().pickRow() == 1);
    g.onButton(press(Button::B));                                // open the group
    g.onButton(press(Button::B));                                // open the pet's record
}

// Walk ARCH to the SELL counter's list. The row is found by its group rather than
// counted, since the families above it are content that grows.
inline void enterArchSellList(Game& g) {
    archBackToIdle(g);
    enterSubmenuId(g, SubmenuId::Arch);
    const auto tiles = buildArchPickerRows(ContentRegistry::embedded(), g.pet(),
                                           g.operatorRecord().arch.rack,
                                           g.operatorRecord().arch.records);
    int row = -1;
    for (int i = 0; i < static_cast<int>(tiles.size()); ++i)
        if (tiles[i].group.kind == ArchGroup::Kind::Sell) row = i;
    CHECK(row >= 0);
    for (int k = 0; k < g.archPickRowCount() && g.archScreen().pickRow() != row; ++k)
        g.onButton(press(Button::A));
    CHECK(g.archScreen().pickRow() == row);
    g.onButton(press(Button::B));                 // open the counter
}

// ...and on to one Daemon's sale sheet, Bits focused.
inline void enterArchSale(Game& g, const char* creatureId) {
    enterArchSellList(g);
    for (int j = 0; j < g.archRowCount(); ++j) {
        if (g.archFocusedPetId() && std::strcmp(g.archFocusedPetId(), creatureId) == 0) {
            g.onButton(press(Button::B));
            return;
        }
        g.onButton(press(Button::A));
    }
    CHECK(false);                                 // not on the counter
}

// Four generic moves, one equipped: for a gate that needs a kit and no line's in particular.
inline MoveLoadout sampleMoves() {
    MoveLoadout l;
    for (const char* id : {"quick_jab", "packet_storm", "checksum_guard", "fork_bomb"})
        l.grant(id);
    l.equip(0, "packet_storm");
    return l;
}
// `which` is an ach:: id or a kAchievements row.
template <class T>
bool earned(const Game& g, const T& which) {
    return g.operatorRecord().reveals.earned(which);
}
// Moves in `pool` (core/model/move_pools.h) this pet could still learn.
inline int toLearn(const Game& g, const std::vector<const char*>& pool) {
    return movesLeftToLearn(pool, g.petRecord(), g.content());
}
inline const ArcadeTally& arcadeTally(const Game& g, int row) {
    return g.operatorRecord().tallies.arcade[row];
}
inline bool facedInCombat(const Game& g, const char* creatureId) {
    return g.operatorRecord().reveals.creatureSeen(creatureId);
}

// The operators in range, as LINK lists them: up to `max` of their keys, and how many there are.
inline int liveKeys(const Game& g, uint64_t* keys, int max) {
    PeerRow rows[kPeerVisibleCap];
    const int n = g.peerRows(rows, kPeerVisibleCap);
    int live = 0;
    for (; live < n && rows[live].live; ++live)
        if (live < max) keys[live] = rows[live].key;
    return live;
}

// Commit ARCH's NEW EGG row: the top row of the picker, its confirm, and Confirm.
// Leaves the game wherever the hatch put it: line-select, or straight at a laid egg.
inline void enterArchNewEgg(Game& g) {
    archBackToIdle(g);
    enterSubmenuId(g, SubmenuId::Arch);
    for (int k = 0; k < g.archPickRowCount() && g.archScreen().pickRow() != 0; ++k)
        g.onButton(press(Button::A));
    CHECK(g.archScreen().pickRow() == 0);
    g.onButton(press(Button::B));                 // NEW EGG -> its confirm screen
    g.onButton(press(Button::B));                 // -> confirm prompt (default Cancel)
    g.onButton(press(Button::A));                 // Cancel -> Confirm
    g.onButton(press(Button::B));                 // commit
}

// Confirm the action already focused in an ARCH pet record (Store / Deploy / Release).
inline void archConfirmAction(Game& g) {
    g.onButton(press(Button::B));                 // action -> confirm (default Cancel)
    g.onButton(press(Button::A));                 // Cancel -> Confirm
    g.onButton(press(Button::B));                 // commit
}

// Walk from the carousel to a CFG L3 screen by TARGET, descending through a group
// screen (DEVICE / RADIO) when the target lives in one. Scanning the tables rather
// than counting presses keeps every CFG gate independent of the row order.
inline void enterCfgTarget(Game& g, CfgScreen target) {
    const CfgScreen group = cfgParentGroup(target);
    const int row = cfgRows().indexOf(group);
    CHECK(row >= 0);
    enterSubmenuId(g, SubmenuId::Cfg);
    for (int i = 0; i < row; ++i) g.onButton(press(Button::A));
    g.onButton(press(Button::B));                 // open the row (a group, or the target)
    if (group == target) return;
    const int sub = cfgGroupRows(group).indexOf(target);
    CHECK(sub >= 0);
    for (int i = 0; i < sub; ++i) g.onButton(press(Button::A));
    g.onButton(press(Button::B));                 // open the setting inside the group
}

inline bool fbEqual(const Framebuffer& a, const Framebuffer& b) {
    return !regionDiffers(a, b, 0, 0, kActiveW, kActiveH);
}

// True if any pixel in the region survives desaturation as ink (dark on paper):
// the non-colour channel every screen must carry (release gate 1).
inline bool hasDarkInk(const Framebuffer& fb, int x0, int y0, int x1, int y1) {
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (luminance(fb.get(x, y)) < 0.4f) return true;
    return false;
}

inline Combatant mkCombatant(const ContentRegistry& r, const char* name, int hp,
                             int spd, std::vector<const char*> ids) {
    Combatant c;
    c.name = name; c.maxHealth = hp; c.health = hp; c.speed = spd;
    for (const char* id : ids)
        if (const MoveDef* m = r.move(id)) c.moves.push_back(m);
    // Through the same seam every production builder uses, so a chained move behaves
    // here exactly as it does in a real fight. A hand-built Combatant that skipped this
    // would silently re-cast a chain's ENTRY where the engine would have played its
    // follow-up step, which is a different fight from the one under test.
    resolveChains(r, c);
    return c;
}

// How many wildcard slots the picker would offer to lock, were it opened on this fight now.
inline int lockRows(Combat fight) {
    fight.openPicker();
    return fight.picker().bandRows(ExploitBand::Lock);
}

// The seed every Stacker gate deals from: intruders over columns 0 and 4, so a full
// hand at left 0 and at left 4 each covers one, on flat ground of its own.
inline constexpr uint32_t kStackerGateSeed = 1;

// Locks a line-holding hand makes before standing back, and the walls they build: one
// course each on the ground (calling one intruder apiece), then three more each on top,
// four high. Two more blocks under every column than its intruders can take.
inline constexpr int kStackerHoldLocks = 8;

// That hand for the gate seed: the first two locks on the ground, the rest alternating
// onto the walls, then -1 to let the intruders come.
inline int stackerHoldLine(const Stacker&, int k) {
    if (k >= kStackerHoldLocks) return -1;
    return k % 2 ? 4 : 0;
}

// The same line held with a single block in hand: a full hand on the floor, then one
// lock offset onto it that drops two blocks past the wall, then one column at a time.
inline int stackerHoldNarrow(const Stacker& s, int k) {
    if (k == 1) return 2;
    return stackerHoldLine(s, k);
}

// Play a whole Stacker board through the REAL button path, locking the k-th run at
// `col(k)` until it returns -1, then letting the intruders drop until the board ends.
// Leaves the run parked on its result; the caller presses once more to finish it.
// False if a column turned out unreachable, which would make the test a no-op rather
// than a failure. The board is re-dealt first from `seed`, so `col` aims at known
// intruders. Shared by the AV gates and the arcade's.
template <typename ColFn>
bool playStackerBoard(Game& g, ColFn col, uint32_t seed = kStackerGateSeed) {
    g.dealStacker(seed);
    for (int k = 0; k < 8 * kStackerRows && g.stacker().running(); ++k) {
        const int want = col(k);
        if (want < 0) break;
        bool aligned = false;
        for (int guard = 0; guard < 4 * kStackerCols && g.stacker().running(); ++guard) {
            if (g.stacker().left() == want) { aligned = true; break; }
            g.stepStacker();
        }
        if (!g.stacker().running()) return true;   // the intruders' drop got there first
        if (!aligned) return false;
        g.onButton(press(Button::B));
    }
    for (int i = 0; i < 4 * kStackerThreatBeats * kStackerRows && g.stacker().running(); ++i)
        g.stepStacker();
    return !g.stacker().running();
}

// Start a played MAINT run of `engine` as process `k`'s, paying nothing. The pairing is
// set explicitly rather than read off content_arcade.h, so a gate tests the pairing it
// names however the table happens to be wired.
inline void startPlayedMaint(Game& g, MaintKind k, ArcadeGameKind engine,
                             ArcadeDifficulty d) {
    g.setMaintPlayedGame(k, engine);
    g.startPlayedMaint(k, d);
}
inline void startPlayedMaint(Game& g, MaintKind k, ArcadeGameKind engine) {
    startPlayedMaint(g, k, engine, g.maintScreen().difficulty());
}

// Open the GAMES cabinet on roster `row` and cycle its dial to `difficulty`. Leaves the
// player on the cabinet page (L3), one B away from starting the run.
inline void enterArcadeCabinet(Game& g, int row, ArcadeDifficulty difficulty) {
    // Back out of wherever the last run left the menu: enterSubmenuId starts from the
    // carousel, and a second cabinet in one session starts from the list it just used.
    for (int i = 0; i < 4 && (g.nav() == Game::Nav::Detail ||
                              g.nav() == Game::Nav::Submenu); ++i)
        tapC(g);
    enterSubmenuId(g, SubmenuId::Games);
    // Walk to the ROW, not `row` presses: the A-cycle skips a locked cabinet
    // (ArcadeUnlock), so counting presses lands somewhere else entirely once anything
    // ahead of the target is hidden.
    for (int i = 0; i < arcadeGameCount() && g.arcadeScreen().row() != row; ++i)
        g.onButton(press(Button::A));
    g.onButton(press(Button::B));
    while (g.arcadeScreen().difficulty() != difficulty) g.onButton(press(Button::A));
}

// Open the LOADOUT hub (MODS) on `row` (0 MODS · 1 MOVES · 2 PRACTISE), and enter it.
inline void enterLoadoutTab(Game& g, int row) {
    enterSubmenuId(g, SubmenuId::Mods);
    for (int i = 0; i < row; ++i) g.onButton(press(Button::A));
    g.onButton(press(Button::B));
}

// Walk the hub to PRACTISE and launch the practice fight.
inline void enterSimBattle(Game& g) {
    enterLoadoutTab(g, 2);                        // -> tier pick (Detail)
    g.onButton(press(Button::B));                 // Start -> combat
}

// Saves `g` with nothing left owed and returns the time it did, so that only a change made
// after it is written kSaveDebounceMs later. The tick first, past any clock a gate has run,
// settles what a tick itself earns (an achievement marks the save).
inline uint32_t savedAt(Game& g) {
    constexpr uint32_t kPastAnyGate = 10000000;
    g.tick(kPastAnyGate);
    CHECK(g.saveNow());
    return kPastAnyGate;
}

// Arm explore-mode on the open starter sector: EXPL -> B drops back to the
// IDLE habitat with explore-mode running (there is no walk screen).
inline void enterWalk(Game& g) {
    // THREE-level EXPL nav: entering parks on the ACTIVITY PICKER's first open row
    // (STORY, which can never be locked); B opens it onto the area-0 header, B again
    // drills into that area, and a third B arms its first open sub-area.
    enterSubmenuId(g, SubmenuId::Expl);
    g.onButton(press(Button::B));                    // STORY -> the area list
    g.onButton(press(Button::B));                    // drill into the focused area
    g.onButton(press(Button::B));                    // arm its first open sub-area
    // Auto-progress defaults ON, but this is the shared entry point for tests that drive
    // the walk fight-by-fight by hand: a streak/clear crossing its threshold mid-test
    // would otherwise auto-launch a boss (or re-arm the next sub-area, resetting
    // exploreSteps_) out from under whatever the test is mid-asserting. Tests exercising
    // auto-progress itself opt back in (setAutoProgress(g, true)).
    setAutoProgress(g, false);
    // ...and the same for the STORY chapters the walk fires (game_story.cpp): the first
    // encounter in an area opens one, which a gate measuring loot, Wi-Fi or a streak
    // would otherwise have to page through before its walk started. The chapters have
    // gates of their own, which drive them rather than skipping them.
    markEveryStoryRead(g);
}

// Walk EXPL's ACTIVITY PICKER to `cat`'s row, from wherever the cursor is parked. The
// picker is EXPL's top level (ui_state.h's ExplCat), so a gate reaching the arena or an
// endless zone comes through here rather than counting A presses of its own, which row
// a category sits on is the enum's business, not each gate's.
inline void explPickCategory(Game& g, ExplCat cat) {
    const int want = explCatRow(cat);
    for (int i = 0; i < kExplCatRows && g.explScreen().row() != want; ++i)
        g.onButton(press(Button::A));
}

// EXPL -> STORY's area list, the level the ladder gates used to open straight onto.
// A gate that is about the LADDER should not have to know that the picker is in front
// of it; one that is about the picker drives it by hand instead.
inline void enterStoryLadder(Game& g) {
    enterSubmenuId(g, SubmenuId::Expl);
    explPickCategory(g, ExplCat::Story);
    g.onButton(press(Button::B));
}

// Fire the next GUARANTEED explore step NOW via the A+C control chord's Network Ping
// the chord opens the control overlay, A fires doExploreStep. Only valid
// from the idle habitat while exploring.
inline void pingExplore(Game& g) {
    g.onButton(chordAC());                        // A+C -> control overlay, on PING
    g.onButton(press(Button::B));                 // B -> do it (the next event)
}

// Cancel explore-mode through the real UI. STOP EXPLORE is the control overlay's LAST
// row, so this is: chord in (landing on PING), A to the bottom, B. A shared helper
// because a running walk claims the A+C chord: any test that needs the Hacker face
// has to put the walk down first, and would otherwise open the overlay instead.
inline void stopExplore(Game& g) {
    g.onButton(chordAC());
    for (int i = 0; i < kExploreControlRows - 1; ++i) g.onButton(press(Button::A));
    g.onButton(press(Button::B));
}

// Steps explore-mode until a guaranteed step types a WILD encounter. A wild
// encounter starts the fight by itself, so this lands the game IN live wild combat,
// bounded-searching past any other typed event (Wi-Fi / shop) along the way. (An
// awakened-guardian Wi-Fi outcome also enters live wild combat: either is a valid stop.)
inline void walkToEncounter(Game& g) {
    enterWalk(g);
    for (int i = 0; i < 400 && g.nav() != Game::Nav::Combat; ++i) {
        switch (g.nav()) {
            case Game::Nav::Idle: pingExplore(g); break;
            case Game::Nav::Wifi: g.onButton(press(Button::B)); break;  // may enter combat
            case Game::Nav::Shop: tapC(g); break;
            case Game::Nav::ModShop: tapC(g); break;
            default: g.onButton(press(Button::B)); break;
        }
    }
}

// Walks with a stack of Sinkhole Traps in hand (so any Wild encounter rolled
// along the way bypasses for free, no rng/steps cost) until the periodic roll
// types a Wi-Fi network event. A bounded search rather than hand-tracing the
// fixed-seed roll sequence (robust to any later rebalance of the event-type
// weights) mirroring dump_frame's own "wifi" flag.
inline void walkToWifiEvent(Game& g) {
    g.inventory().add("sinkhole_trap", 20);
    enterWalk(g);
    uint32_t t = 0;
    for (int i = 0; i < 400 && g.nav() != Game::Nav::Wifi; ++i) {
        if (g.nav() == Game::Nav::Shop || g.nav() == Game::Nav::ModShop) {
            tapC(g);   // leave the shop -> back to idle
        } else if (g.nav() == Game::Nav::Combat) {
            // An awakened-guardian fight: ride it out + dismiss so the Wi-Fi
            // search keeps going.
            for (int j = 0; j < 800 &&
                            g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
                g.tick(t += kHeartbeatMs);
            g.onButton(press(Button::B));
        } else if (g.nav() == Game::Nav::PostEncounter) {
            g.onButton(press(Button::B));   // that fight's status readout -> dismiss
        } else if (g.nav() == Game::Nav::ShiboleetHail ||
                   g.nav() == Game::Nav::Shiboleet ||
                   g.nav() == Game::Nav::ShiboleetVerdict) {
            // A guardian, which is what a DRY sighting queue routes to on its cadence
            // beat (game_net.cpp), and a native run's queue is always dry, so every
            // walk helper meets one. It is THREE screens (game_shiboleet.cpp): the hail,
            // the riddle, then the verdict. B steps each of them, and whichever way the
            // last one lands (back to Idle, or into the guardian's fight) the loop above
            // already handles the next screen.
            g.onButton(press(Button::B));
        } else if (g.nav() == Game::Nav::Idle) {
            if (g.exploreWalk().active) pingExplore(g); else enterWalk(g);
        }
    }
}

// Queues `bssid` and walks to the next Wi-Fi EXPL event (asserting it's
// reached), leaving the game AT Nav::Wifi with resolveNetworkDiscovery's own
// effects (credit / XP / Happiness / reward) ALREADY applied but the
// UNRELATED guardian/cache/friendly roll (startWifiEvent's other half, see
// game.h's comment on it) still unresolved. A test that cares about isolating
// resolveNetworkDiscovery's effects from that roll's own possible Bits/combat-
// XP side effects (an awakened-guardian win grants combat XP; a loot outcome
// can grant Bits) should snapshot state here, BEFORE calling
// resolveWifiEventToIdle below.
inline void queueAndReachWifiEvent(Game& g, const uint8_t* bssid, const char* ssid) {
    CHECK(g.registerNetwork(bssid, ssid));
    walkToWifiEvent(g);
    CHECK(g.nav() == Game::Nav::Wifi);
}

// Resolves whatever guardian/cache/friendly outcome the current Wi-Fi event
// rolled (riding out combat if awakened) back to Idle.
inline void resolveWifiEventToIdle(Game& g) {
    g.onButton(press(Button::B));
    if (g.nav() == Game::Nav::Combat) {
        uint32_t t = 0;
        for (int j = 0; j < 400 && g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
            g.tick(t += kHeartbeatMs);
        g.onButton(press(Button::B));
    }
}

// Queues + walks + resolves in one step: for tests that don't need to isolate
// the moment between resolveNetworkDiscovery's own effects and the guardian/
// cache/friendly roll's (see queueAndReachWifiEvent's comment for why that
// moment sometimes matters).
inline void walkAndCreditNetwork(Game& g, const uint8_t* bssid, const char* ssid) {
    queueAndReachWifiEvent(g, bssid, ssid);
    resolveWifiEventToIdle(g);
}

// Loops the Walk, auto-resolving whatever the periodic roll types (Fight on
// any Wild encounter, continue through any Wi-Fi event), until it lands in
// real combat: either path (a Fight or an awakened Wi-Fi guardian) goes
// through buildPlayerCombatant, so this is the shared way to reach a REAL
// battle entry (as opposed to the debugStartCombat dev/test hook, which
// deliberately stays raw/unbuffed).
inline void walkToAnyCombat(Game& g) {
    uint32_t t = 0;
    for (int i = 0; i < 2000 && g.nav() != Game::Nav::Combat; ++i) {
        if (g.nav() == Game::Nav::Idle) {
            if (g.exploreWalk().active) pingExplore(g); else enterWalk(g);
        } else if (g.nav() == Game::Nav::Wifi) {
            g.onButton(press(Button::B));   // resolve whatever it is
        } else if (g.nav() == Game::Nav::Shop || g.nav() == Game::Nav::ModShop) {
            tapC(g);   // leave the shop -> back to idle
        } else if (g.nav() == Game::Nav::PostEncounter) {
            g.onButton(press(Button::B));   // a prior fight's status readout -> dismiss
        } else if (g.nav() == Game::Nav::ShiboleetHail ||
                   g.nav() == Game::Nav::Shiboleet ||
                   g.nav() == Game::Nav::ShiboleetVerdict) {
            g.onButton(press(Button::B));   // step the guardian; see walkToWifiEvent
        }
    }
}
