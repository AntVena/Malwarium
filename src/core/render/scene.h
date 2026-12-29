// scene.h: the parts a BACKDROP is drawn from, the first pass of RENDER_PIPELINE.md §"Canonical
// pass order". Each scene is a file under render/scenes/, named by a SceneId and reached through
// render/scenes.h.
//
// DRAWN AND NOT SHIPPED AS ART, because a backdrop sits behind TEXT. As pixels it would be the one
// surface a theme (colourblind, high-contrast) could not reach, under the rows that need contrast
// most. Painted from sceneTint(), it follows the palette and cannot out-shout `ink`.
//
// THE SCREEN SAYS WHERE THE GROUND IS (SceneGround): it knows where its text stops and its sprite's
// feet are. So no scene names an absolute row. At or below the horizon a figure is an offset in
// ROWS, since those bands are the same size everywhere; above it, a FRACTION of the sky
// (sceneSkyY), which is 174 rows under a pet and 130 under a fighter.
#pragma once

#include <cstdint>

#include "core/render/canvas.h"   // kActiveW: a figure spans the canvas unless it says otherwise
#include "core/render/color.h"
#include "generated/pal_core.h"   // Pal: the token a scene's ramp is anchored to

namespace mal {

class Framebuffer;

// One step of a backdrop's ramp: 0 is `paper`, 255 is `anchor`. Every colour in a scene comes from
// here.
// `accent` and the status hues are refused, and give `ink-dim`: they mean something on a screen,
// and a backdrop would be saying it falsely. A tint is for a PRIZE backdrop, and
// `frag-lo`/`frag-hi` is the ramp no state has claimed.
// Anything wide stays under kSceneWideCeiling. Up to 220 is for accents a few pixels across.
Rgb565 sceneTint(uint8_t t, Pal anchor);

// For a scene that reads in pure value.
inline Rgb565 sceneTone(uint8_t t) { return sceneTint(t, Pal::INK_DIM); }

// Nothing WIDE may pass this: the rows on top have to stay readable.
constexpr uint8_t kSceneWideCeiling = 150;

// That step on the BRIGHTEST anchor allowed, so a tinted scene and a plain one are held to one bar.
Rgb565 sceneCeiling();

// In active rows. Above `horizonY` is distance, between the two the middle ground, and a sprite's
// feet are on or just below `floorY`.
struct SceneGround {
    int horizonY;
    int floorY;
};

// Enough for the horizon to be a band and not a line; the sky keeps the rest.
constexpr int kSceneMiddleH = 10;

// For a screen whose floor is all it has to say. Open water, say, writes its own.
constexpr SceneGround sceneGround(int floorY) {
    return {floorY - kSceneMiddleH, floorY};
}

// `up` in 256ths of the sky this ground leaves: 0 is the horizon, 255 the top of the canvas.
int sceneSkyY(const SceneGround& g, uint8_t up);

// The sky lifting toward the horizon from `up`, in four placed steps: a smooth ramp would band on
// this panel anyway.
void sceneGlow(Framebuffer& fb, const SceneGround& g, uint8_t up, uint8_t tone,
               Pal anchor = Pal::INK_DIM);

// Single pixels: stars, embers, dust. Each is (x, up). Authored and never rolled, because text is
// drawn over them and they must not move between repaints.
void sceneSpecks(Framebuffer& fb, const uint8_t (*pts)[2], int n, const SceneGround& g,
                 uint8_t tone, Pal anchor = Pal::INK_DIM);

// How far a disc of radius `r` reaches either side of its middle, `off` rows from it.
int sceneDiscReach(int r, int off);

// A moon, a sun, a distant dish.
void sceneDisc(Framebuffer& fb, int cx, int cy, int r, uint8_t tone,
               Pal anchor = Pal::INK_DIM);

struct SceneSun {
    int cx, cy, r, gap;
};
// The dusk sun: a disc with rows cut back to `paper`, the first one deep and `gap` under the crown,
// and each one deeper than the last (even cuts would be a striped ball). What is under the horizon
// is cut too.
void sceneSunset(Framebuffer& fb, const SceneGround& g, const SceneSun& sun, uint8_t tone,
                 Pal anchor);

// Water or cloud, in `bands` flat steps from one tone to the other. At least two.
void sceneBands(Framebuffer& fb, int y0, int y1, int bands, uint8_t from, uint8_t to);

// The whole canvas, unless the figure is part of the way across.
struct SceneSpan {
    int x = 0;
    int w = kActiveW;
};

// Column heights.
struct SceneStrip {
    const uint8_t* rows;
    int n;
    template <int N>
    constexpr SceneStrip(const uint8_t (&table)[N]) : rows(table), n(N) {}
};

// STANDING on `baseY`, spread evenly across `span`: a treeline, a skyline. The silhouette IS the
// place, and the one thing a new scene really has to author.
void sceneSilhouette(Framebuffer& fb, SceneStrip heights, int baseY, uint8_t tone,
                     SceneSpan span = {}, Pal anchor = Pal::INK_DIM);

// The same HANGING from `baseY`: portcullis teeth, stalactites.
void sceneOverhang(Framebuffer& fb, SceneStrip depths, int baseY, uint8_t tone,
                   SceneSpan span = {}, Pal anchor = Pal::INK_DIM);

// From the horizon down to the floor.
void sceneMiddle(Framebuffer& fb, const SceneGround& g, uint8_t tone,
                 Pal anchor = Pal::INK_DIM);

// From the floor to the foot of the canvas, with a lit far edge, without which whatever stands on
// it seems to float.
void sceneFloor(Framebuffer& fb, const SceneGround& g, uint8_t fill, uint8_t edge,
                Pal anchor = Pal::INK_DIM);
// One every `pitch`. Sand and silt have none.
void sceneFloorSeams(Framebuffer& fb, const SceneGround& g, int pitch, uint8_t tone,
                     Pal anchor = Pal::INK_DIM);

// A bollard, a stake, a pylon. `h` is its rise above the floor.
void scenePost(Framebuffer& fb, int x, int h, const SceneGround& g, uint8_t tone,
               Pal anchor = Pal::INK_DIM);

// ONE-POINT PERSPECTIVE, vanishing at the centre of the canvas on the horizon: where a line that
// leaves the floor at `floorX` has got to by row `y`, on the horizon or under it.
int sceneConverge(const SceneGround& g, int floorX, int y);

// `cols` verticals, at least two, to the vanishing point, and horizontals that tighten
// toward it. `phase` walks them at the viewer: the beat to travel, a constant to hold still.
void sceneGrid(Framebuffer& fb, const SceneGround& g, int cols, int phase, uint8_t tone,
               Pal anchor = Pal::INK_DIM);

// What one drifting element is offset by at `beat`. `i` gives its direction, so a field of them
// does not slide as one bar.
int sceneDrift(int beat, int i, int span);

}  // namespace mal
