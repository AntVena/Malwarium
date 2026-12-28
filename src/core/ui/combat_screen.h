// combat_screen.h: the screen of every fight: a wild, a Sim-Battle, a duel. A duel is only another
// CombatSides, so the modes cannot drift apart.
// Its parts: what a fight says as data (combat_readout.h), the cues on the bodies (combat_cues.h),
// where the fighters stand (combat_stage.h) and the two boxes over them (combat_panel.cpp).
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

// Which of Combat's two fighters is LOCAL. It only matters in a duel, where both devices run the
// same fight with the HOST as player_, so a guest's own pet is Combat's "enemy". Display only: it
// never touches resolution.
struct CombatSides {
    const char* rivalLabel = "ENEMY";   // caption on the opponent's Health row
    const char* localLabel = "YOU";     // caption on the local pet's Health row
    bool localIsEnemySide = false;      // true on a duel guest: flips WIN/LOSE
    // Whether C still means RUN, which the hint band reads. Not in a duel, where quitting would
    // leave the other device in a different fight, nor in a ROCK THE DOCK bout.
    bool canRun = true;
};

// B cycles closed, VS, KIT. The pages are cut by the QUESTION asked: VS is my numbers against its
// numbers (will I survive, can I kill it faster), and KIT is what it can do and teach (is this
// worth going on with). A number BOTH fighters have is a column; a fact about ONE is a line under
// it.
// The pet's own kit is on neither: the A+C picker lists it.
constexpr int kCombatStatPages = 2;

// The two Health rows share one column, so who is ahead shows at a glance. Published because the
// gates sample these bands to prove they read in grayscale.
constexpr int kCombatGaugeX = kMargin + 5 * kFontAdvance + 12;
constexpr int kCombatGaugeW = 100;
constexpr int kCombatGaugeH = 10;
constexpr int kCombatRivalGaugeY = 18;
// Under the pet, none of them touching: its status glyphs, its passive strip, its gauge.
constexpr int kCombatStatusY = kCombatSpriteShelf + 1;
constexpr int kCombatLocalPassiveY = kCombatStatusY + 8 + 2;
constexpr int kCombatLocalPassiveH = 5;
constexpr int kCombatLocalGaugeY = kCombatLocalPassiveY + kCombatLocalPassiveH + 2;

// The panel's BOX. Published because a boss's whole kit has to fit on KIT, and an area that
// outgrows it must fail a gate and not quietly lose rows.
constexpr int kCombatPanelTop = 28;
// Clear of the pet's own gauge and the last-move line, so a fight still reads under an open panel.
constexpr int kCombatPanelBottom = kCombatLocalPassiveY + kCombatLocalPassiveH;
constexpr int kCombatPanelFirstRow = kCombatPanelTop + 20;   // under the header + its rule
constexpr int kCombatPanelPitch = 11;
constexpr int kCombatPanelRows =
    (kCombatPanelBottom - kFontH - kCombatPanelFirstRow) / kCombatPanelPitch + 1;

// The beaten rival, while the result is held. Shred gives nothing. Absorb streams into the pet, and
// means it fielded a move the pet does not own: worth coming back for. Told apart by SHAPE, so it
// survives grayscale.
struct CombatOutro {
    enum class Kind : uint8_t { None, Shred, Absorb };
    Kind kind = Kind::None;
    int beat = 0;   // heartbeats since the result landed; drives the sweep
};

// The colours the pet has borrowed (camo.h), as FightScreen::draw resolved them. A LEVEL, carried
// by FightScreen::Disguise, because it lasts as long as the cast does, where every other cue lasts
// one strike.
// `leaving` is what the rest still wears between two borrowed palettes, and empty when one end is
// the pet's own colours.
struct CombatCamo {
    uint8_t level = 0;
    CamoRamp ramp{};
    CamoRamp leaving{};
};

// A HARD ceiling: the eleventh row would print over the hint band. The bag is unbounded, so the
// list is windowed against this.
constexpr int kExploitPickerRows = 10;

// The rival's moves this pet could learn, marked on KIT: bit i is the RIVAL's move i.
// canLearn (move_learning.h) decides, as the drop roll does, and the screen never guesses.
struct RivalPrizes {
    uint32_t mask = 0;   // bit i set => rival move i is one this pet could learn
    bool marked(size_t i) const {
        return i < 32 && (mask & (1u << i)) != 0;
    }
};

// What drawCombat reads besides the fight. The defaults are the plain case.
struct CombatView {
    const ContentRegistry* content = nullptr;   // resolves the derived sheets (strikeMark)
    const SpriteData* playerSprite = nullptr;
    const SpriteData* enemySprite = nullptr;
    int beat = 0;       // the heartbeat: paces the gauge's Critical pulse, as on every screen
    // Combat's own faster tick (kCombatAnimMs), for the bodies and their flashes.
    int animBeat = 0;
    int hitBeat = 0;    // animBeats since the last Combat::step() landed
    // 0 closed, 1 VS, 2 KIT: laid over the sprites, so the chrome stays uncluttered.
    int statPage = 0;
    CombatSides sides{};
    CombatOutro outro{};
    RivalPrizes prizes{};
    CombatCamo camo{};
    // The area walked, or where the pet lives when the fight belongs to none. None is the plain
    // field.
    SceneId scene = SceneId::None;
    const SwarmView* rivalSwarm = nullptr;
};

void drawCombat(Framebuffer& fb, const Combat& combat, const CombatView& v);

} // namespace mal
