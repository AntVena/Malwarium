// combat_screen.h: the combat activity screen, shared by every fight the device runs
// (wild encounter, Sim-Battle, linked duel). Full 224 canvas, its own chrome (no
// carousel/submenu header): rival row (name + level + override pip), rival Health
// (neutral) + numeric + channel wind-up, both combatant sprites (reused SPR_PET_* idle
// frames) seated LOCAL LEFT / RIVAL RIGHT, local zoned Health + numeric, the last-move
// line, and the MANDATORY hint band (the keys that do something right now).
// The damage number floats off the head of whoever took it, and an initiative tick marks
// the side that acts next. The A+C override picker overlays when open. All
// grayscale-legible.
//
// The screen draws its own chrome and hands the rest to its parts: what a fight says as data
// (combat_readout.h), which cues play on the bodies (combat_cues.h), where the fighters stand
// (combat_stage.h) and the two boxes laid over them (combat_panel.cpp).
//
// The two Health rows share one gauge column (kCombatGaugeX/W below), so a reader can
// see who is ahead by looking rather than by comparing two numbers.
//
// A duel is not a second screen: it varies only by the CombatSides below, so the two modes
// cannot drift apart in layout or in what a gauge means.
#pragma once

#include <cstddef>
#include <cstdint>

#include "core/render/camo.h"   // CamoRamp: the palette CombatCamo carries
#include "core/render/swarm.h"  // SwarmView: a rival with no sheet is drawn as a flock
#include "core/render/font.h"
#include "core/render/scene_id.h"   // SceneId: the stage is told where it is
#include "core/ui/combat_cues.h"
#include "core/ui/combat_readout.h"
#include "core/ui/combat_stage.h"
#include "core/ui/layout.h"   // kMargin: the gauge column is stated against the grid

namespace mal {

class ContentRegistry;
class Framebuffer;
class Combat;
struct SpriteData;

// Which side of a fight the local operator is on, plus what to call the two of them. The
// screen binds captions, stage seats, the zoned gauge and the WIN banner to the
// LOCAL/RIVAL role rather than to Combat's player_/enemy_ slot. That only bites in a
// linked duel (core/model/pvp_battle.h), where both devices run the SAME deterministic
// fight with the HOST as Combat's player_, so on the guest's screen Combat's "enemy" is
// its own pet. localIsEnemySide swaps the roles for display and inverts the banner; it
// never touches resolution.
struct CombatSides {
    const char* rivalLabel = "ENEMY";   // caption on the opponent's Health row
    const char* localLabel = "YOU";     // caption on the local pet's Health row
    bool localIsEnemySide = false;      // true on a duel guest: flips WIN/LOSE
    // Whether C still means RUN. False in the two fights there is no running from. A
    // linked duel (quitting would desync the other device) and a ROCK THE DOCK bout,
    // where the input side already makes C inert. The hint band reads it so it stops
    // offering a key that does nothing.
    bool canRun = true;
};

// The mid-combat panel's pages. B CYCLES rather than toggles: closed -> VS -> KIT ->
// closed. The two pages are cut by the QUESTION being asked, not by the kind of data:
//
//   Can I survive its next hit?   |  both are my numbers against its numbers, so both
//   Can I kill it faster?         |  live on VS, as two columns of the same four rows.
//   Is this worth continuing?     -> what its kit can do, and what beating it teaches.
//
// Splitting by data type instead (everything live on one page, everything standing on the
// other) puts each half of the commonest comparison on a different page. A number BOTH
// fighters have is a column; a fact about ONE of them is a line under it.
//
// Nothing on either page belongs to the local pet's kit: the A+C picker already lists its
// moves and powers, and repeating them costs the room a six-move boss needs.
constexpr int kCombatStatPages = 2;

// The two Health rows, published because they are the screen's CONTRACT: the release gates
// sample these bands to prove a gauge and its blips still read in grayscale, and a gate
// that restated the numbers would be a second copy free to fall out of step with the draw.
// Both rows share one column, so the bars start on one x, run to one width and put their
// numerics on one right edge, so an operator can see who is ahead at a glance.
constexpr int kCombatGaugeX = kMargin + 5 * kFontAdvance + 12;
constexpr int kCombatGaugeW = 100;
constexpr int kCombatGaugeH = 10;
constexpr int kCombatRivalGaugeY = 18;
// Under the pet, top to bottom and none of them touching: its status glyphs at its feet, the
// passive strip that belongs to its gauge, and the gauge.
constexpr int kCombatStatusY = kCombatSpriteShelf + 1;
constexpr int kCombatLocalPassiveY = kCombatStatusY + 8 + 2;
constexpr int kCombatLocalPassiveH = 5;
constexpr int kCombatLocalGaugeY = kCombatLocalPassiveY + kCombatLocalPassiveH + 2;

// The stat panel's BOX, in active px. Stated here rather than buried in the draw because
// what fits in it is a CONTENT question: a boss's whole kit has to fit on the KIT page, and
// an area that grows one must fail a gate rather than quietly lose rows. A row declines to
// draw unless its full glyph height clears the bottom, so the capacity is a floor division.
constexpr int kCombatPanelTop = 28;
// Stops just clear of the local pet's Health gauge, so both halves of reading a fight
// survive an open panel: what your pet has left (the gauge and its numeric) and what just
// happened to it (the last-move line). The pet's status and passive strips sit just above
// the gauge, so only a page running its full depth covers them, and it covers them whole.
// They are the last thing to cover because the VS page states the same thing in words.
constexpr int kCombatPanelBottom = kCombatLocalPassiveY + kCombatLocalPassiveH;
constexpr int kCombatPanelFirstRow = kCombatPanelTop + 20;   // under the header + its rule
constexpr int kCombatPanelPitch = 11;
constexpr int kCombatPanelRows =
    (kCombatPanelBottom - kFontH - kCombatPanelFirstRow) / kCombatPanelPitch + 1;

// What becomes of the beaten rival while the result beat is held. The two dissolves are a
// VOCABULARY, not decoration:
//
//   Shred:  it comes apart where it stood and gives nothing (core/render/shred.h).
//   Absorb: it streams into the pet, having fielded a move the pet does not own
//            (core/render/absorb.h). The one worth coming back for.
//
// So the last beat answers "was that worth farming" without a word of UI. Both are
// dual-coded by SHAPE (lines flying apart against a stream converging), so the
// distinction survives a grayscale screenshot.
struct CombatOutro {
    enum class Kind : uint8_t { None, Shred, Absorb };
    Kind kind = Kind::None;
    int beat = 0;   // heartbeats since the result landed; drives the sweep
};

// WHOSE colours the local pet's live cast makes it, and how far into them it is
// (FX_CAMO, core/render/camo.h).
//
// A LEVEL, not a window. Every other cue here decays off `hitBeat`, which lasts one strike
// by either fighter. A borrowed colour has to hold as long as the pet holds what it
// borrowed, so it keeps its own state. So the level is carried by the caller
// (FightScreen::camoLevel_), eased toward the pet's LIVE cast (camoTarget) once per anim
// tick, and read here as a fact.
//
// The RAMPS are resolved by the caller too (FightScreen::draw), since turning a
// CamoTarget into a palette means sampling a sprite out of the registry. `ramp` is what the
// pet wears at `level`; `leaving` is the palette the un-flipped pixels still hold while one
// borrowed palette dissolves into another (camo.h's `from`), empty for a change that starts
// or ends at the pet's own colours.
struct CombatCamo {
    uint8_t level = 0;
    CamoRamp ramp{};
    CamoRamp leaving{};
};

// How many rows the A+C Exploit picker can show at once. A HARD ceiling: the box opens at a
// fixed y and grows downward by a row pitch, and the hint band owns the bottom kHintBandH,
// so the eleventh row prints over the band and the twelfth leaves the screen. The item band
// is unbounded (every combat-usable stack in the bag), so the list is windowed against this
// and the header carries the position.
constexpr int kOverridePickerRows = 10;

// Which of the RIVAL's moves the KIT page marks as a PRIZE: one this pet does not have
// that beating this rival could teach it. The outro answers the same question as a
// whole-fight yes/no (Absorb vs Shred); this is it broken out per move.
//
// A BITMASK over the rival's `moves` by index rather than a re-derived predicate: the
// filter is the app's (Game::moveIsTeachable, exactly as the drop roll reads it) and a
// screen must never grow a lookalike of it. Default-constructed marks nothing, which is the
// honest reading for every fight that cannot teach. Indexed against the rival BY ROLE,
// matching `CombatSides`.
struct RivalPrizes {
    uint32_t mask = 0;   // bit i set => rival move i is one this pet could learn
    bool marked(size_t i) const {
        return i < 32 && (mask & (1u << i)) != 0;
    }
};

// Everything drawCombat reads besides the fight itself. Fields left at their defaults are
// the plain case: page 0, the local pet in Combat's player slot, no outro, no camo.
struct CombatView {
    const ContentRegistry* content = nullptr;   // resolves the derived sheets (strikeMark)
    const SpriteData* playerSprite = nullptr;
    const SpriteData* enemySprite = nullptr;
    int beat = 0;       // the heartbeat: paces the gauge's Critical pulse, as on every screen
    // Combat's own faster tick (kCombatAnimMs), driving the bodies and their flashes, so the
    // stage stays lively at a hurried turn pace without hurrying the gauge pulse too.
    int animBeat = 0;
    int hitBeat = 0;    // animBeats since the last Combat::step() landed
    // 0 closed, 1 VS, 2 KIT: laid over the sprites, so the chrome stays uncluttered.
    int statPage = 0;
    CombatSides sides{};
    CombatOutro outro{};
    RivalPrizes prizes{};
    CombatCamo camo{};
    // Where the fight is happening: the area being walked, or wherever the pet lives when
    // the fight belongs to no area (core/render/scenes.h). It is this screen's BACKGROUND
    // pass, drawn first. SceneId::None draws the plain `paper` field.
    SceneId scene = SceneId::None;
    const SwarmView* rivalSwarm = nullptr;
};

void drawCombat(Framebuffer& fb, const Combat& combat, const CombatView& v);

} // namespace mal
