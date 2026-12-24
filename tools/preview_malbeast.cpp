// preview_malbeast.cpp: headless style check for the wild-malbeast art spike.
//
// Renders one malbeast at the device's ×1.75 creature scale as four cells: its two stored
// frames clean (idle, attack. Exactly what the atlas holds), then the same two through the
// FX_GLITCH shader (core/render/glitch.h), so the drawing and the corruption can be judged
// side by side without a device. Writes a PPM (P6); tools/preview_malbeast.py wraps it into
// a PNG.
//
// `play <dir> <beats> [roster]` instead runs a real fight against one wild. Row `roster` of
// the wild roster (wild_roster.cpp's kWildRoster; default 0, GlitchHog). Through the
// actual combat screen and writes one active-canvas frame per combat beat (~8fps) as <dir>/frame_NNN.ppm. The
// sequence tools/preview_malbeast.py assembles into a GIF, so a wild can be watched in motion.
// <dir>/log.txt records each frame's strike count, striker, last move and the pet's
// Health, for picking poses out and for checking a signature actually lands.
//
// `boss <dir> <beats> <area> <round>` runs the same recording against round `round` of
// area `area`'s gauntlet (areaBoss, boss_roster.h): round 4 is the area boss itself.
//
// Not a shipping path and not a gate: a look-at-it tool, the sibling of dump_frame for a
// sprite that has no screen to sit in yet. Build: the CMake `preview_malbeast` target.

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "tunables.h"
#include "core/app/game.h"
#include "core/content/areas/area_defs.h"
#include "core/model/combat.h"
#include "core/model/boss_roster.h"
#include "core/model/combat_enemy.h"
#include "core/model/enemy_scaling.h"
#include "core/model/wild_roster.h"
#include "core/render/canvas.h"
#include "core/render/color.h"
#include "core/render/framebuffer.h"
#include "core/render/glitch.h"
#include "core/render/sprite.h"
#include "generated/assets.h"

using namespace mal;

static bool writePpm(const Framebuffer& fb, const char* path) {
    FILE* f = std::fopen(path, "wb");
    if (!f) { std::fprintf(stderr, "cannot open %s\n", path); return false; }
    std::fprintf(f, "P6\n%d %d\n255\n", fb.width(), fb.height());
    for (int yy = 0; yy < fb.height(); ++yy)
        for (int xx = 0; xx < fb.width(); ++xx) {
            const Rgb565 c = fb.get(xx, yy);
            const unsigned char rgb[3] = {r8(c), g8(c), b8(c)};
            std::fwrite(rgb, 1, 3, f);
        }
    std::fclose(f);
    return true;
}

// A fight against roster row `rosterIdx`, one frame per combat animation beat
// (kCombatAnimMs: the stage repaints at ~8fps, twice the idle heartbeat). The pet is the
// default Paypup the frame dumper also boots; the stakes are Safe, so nothing persists.
static int record(Game& game, const char* dir, int beats);

static void skipHatchTips(Game& game) {
    for (Game::Tip t : {Game::Tip::HatchDecrypt, Game::Tip::HatchClutch,
                        Game::Tip::HatchIsolation, Game::Tip::HatchChroma})
        game.markTipSeen(t);
}

static int playBoss(const char* dir, int beats, int areaIdx, int round) {
    Game game{StartMode::Hatched, "paypup"};
    skipHatchTips(game);
    const BossGauntlet g = areaBoss(areaIdx);
    if (round < 0 || round >= static_cast<int>(g.rounds.size())) round = 0;
    game.startFightVs(g.rounds[round]);
    return record(game, dir, beats);
}

static int play(const char* dir, int beats, int rosterIdx) {
    Game game{StartMode::Hatched, "paypup"};
    skipHatchTips(game);
    // Built the way a real encounter is: in the wild's HOME area (the first that fields
    // it) at that area's first stretch, through the same depth ramp, which is also what
    // adds the area's pair and the creature's own signature to its kit.
    CombatEnemy wild = wildMalbeastAt(rosterIdx);
    int home = kAreaCount - 1;
    for (int a = kAreaCount - 1; a >= 0; --a)
        for (uint32_t v = 0; v < kWildMalbeastVariants; ++v)
            if (wildMalbeastIndex(wildMalbeastIn(a, v).name) == rosterIdx) home = a;
    applyWildSubAreaRamp(wild, home, 0);
    game.startFightVs(wild);
    return record(game, dir, beats);
}

static int record(Game& game, const char* dir, int beats) {
    uint32_t t = 0;
    char path[512];
    // Beside the frames, one line per frame of what the fight had just done (the strike
    // count and whether the pet threw the last one), so a caller can pick the frames where
    // the wild is mid-swing (its attack row) or standing (its idle row) without guessing.
    std::snprintf(path, sizeof(path), "%s/log.txt", dir);
    FILE* log = std::fopen(path, "w");
    for (int k = 0; k < beats; ++k) {
        game.tick(t += kCombatAnimMs);
        Framebuffer fb(kActiveW, kActiveH);
        game.render(fb);
        std::snprintf(path, sizeof(path), "%s/frame_%03d.ppm", dir, k);
        if (!writePpm(fb, path)) return 1;
        if (log)
            std::fprintf(log, "%d strikes=%d byPlayer=%d move=%s hp=%d/%d\n", k,
                         game.combat().strikeCount(), game.combat().lastByPlayer() ? 1 : 0,
                         game.combat().lastMoveName() ? game.combat().lastMoveName() : "-",
                         game.combat().player().health, game.combat().player().maxHealth);
        if (game.nav() != Game::Nav::Combat) { ++k; std::fprintf(stderr, "fight over at beat %d\n", k); break; }
    }
    if (log) std::fclose(log);
    std::fprintf(stderr, "wrote frames to %s\n", dir);
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "boss") == 0)
        return playBoss(argc > 2 ? argv[2] : ".", argc > 3 ? std::atoi(argv[3]) : 60,
                        argc > 4 ? std::atoi(argv[4]) : 0, argc > 5 ? std::atoi(argv[5]) : 4);
    if (argc > 1 && std::strcmp(argv[1], "play") == 0)
        return play(argc > 2 ? argv[2] : ".", argc > 3 ? std::atoi(argv[3]) : 60,
                    argc > 4 ? std::atoi(argv[4]) : 0);
    const char* out = argc > 1 ? argv[1] : "malbeast.ppm";

    const SpriteData& s = ASSET_SPR_MALBEAST_GLITCHHOG;
    const int num = 7, den = 4;                       // the panel's ×1.75 creature scale
    const int cw = s.frameW * num / den;              // one cell, scaled
    const int ch = s.h * num / den;

    const int pad = 10;
    const int cells = 4;                              // idle, attack, idle+glitch, attack+glitch
    const int W = pad + cells * (cw + pad);
    const int H = pad + ch + pad;

    // A dark panel, the way a combat scene reads, so the light line art and the hot red
    // corruption both pop. Body + accent are the shader's two inputs.
    const Rgb565 bg = rgb565(20, 22, 30);
    const Rgb565 body = rgb565(220, 226, 232);        // the line art's ink
    const Rgb565 hot = rgb565(228, 42, 64);           // the glitch accent (malware red)

    Framebuffer fb(W, H);
    fb.clear(bg);

    // Row 0 is the idle, row 1 the attack (tools/gen_malbeast_art.py). The clean cells are
    // the plain upscaled draw in the sheet's own ink: what a wild looks like with no FX.
    const int rows = s.rows < 2 ? 1 : 2;
    int x = pad;
    for (int r = 0; r < 2; ++r, x += cw + pad)
        drawSpriteUpscaled(fb, {s, 0, x, pad, num, den, r % rows});
    // Mid-band phases that tear, so the glitched pair shows the effect rather than one of
    // the clock states where nothing happens to land on the body.
    const uint8_t phases[2] = {48, 176};
    for (int r = 0; r < 2; ++r, x += cw + pad)
        drawSpriteGlitch(fb, {s, 0, x, pad, num, den, r % rows}, body, hot, phases[r]);

    if (!writePpm(fb, out)) return 1;
    std::fprintf(stderr, "wrote %s (%dx%d)\n", out, W, H);
    return 0;
}
