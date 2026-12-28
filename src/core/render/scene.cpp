#include "core/render/scene.h"

#include <cmath>

#include "core/render/canvas.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"

namespace mal {

namespace {

// Which tokens a backdrop may be anchored to, as a list of what is ALLOWED rather than
// a list of what is not. A blacklist decides the question for tokens that exist today
// and quietly admits every one added afterwards; this way a new PAL_CORE role has to be
// let in on purpose. `ink-dim` is the value ramp every scene that reads in grey uses,
// the fragmentation pair is the purple-to-pink no interface state has claimed, `track`
// is the chrome grey (dim enough to sit under text by construction), and the `neon`
// pair exists for this list alone: a blue and a green kept deliberately off `accent`
// and `calm` so a backdrop can be either colour without wearing a focus or a state.
constexpr Pal kSceneAnchors[] = {Pal::INK_DIM, Pal::FRAG_LO, Pal::FRAG_HI, Pal::TRACK,
                                 Pal::NEON_LO, Pal::NEON_HI};

bool anchorAllowed(Pal p) {
    for (Pal a : kSceneAnchors)
        if (a == p) return true;
    return false;
}

// The grid's own two counts. Both are fixed rather than passed: `cols` is the thing an
// author actually varies between a wide aisle and a tight one, and the number of
// horizontals is a property of how far the eye reads depth on a panel this size.
constexpr int kGridRows = 8;
constexpr int kGridPhaseSteps = 8;   // sub-steps per row, so the creep is smooth

}  // namespace

Rgb565 sceneCeiling() {
    // The tint at the ceiling that stands FURTHEST OFF THE PAGE, which is not the same
    // as the brightest: on a set with a light paper the brightest tint is the one nearest
    // it, and a ceiling measured that way is no ceiling at all.
    const float paperL = luminance(palColor(Pal::PAPER));
    Rgb565 top = sceneTint(kSceneWideCeiling, kSceneAnchors[0]);
    for (Pal a : kSceneAnchors) {
        const Rgb565 c = sceneTint(kSceneWideCeiling, a);
        if (std::fabs(luminance(c) - paperL) > std::fabs(luminance(top) - paperL)) top = c;
    }
    return top;
}

// The anchor a ramp actually ends on, which is not always the token that was asked for.
//
// A scene is read UNDER TEXT, so what the ramp may never do is arrive near `ink`. The
// tones alone cannot promise that: they are fractions of the distance from `paper` to a
// token, and how far that is depends on the theme. On a set with a dim ink (`amber`'s is
// 0.80 against base's 0.94) a mid tone lands much closer to the text than the same tone
// does here, and on a set with a LIGHT paper every anchor sits on the same side as the
// page, so the ramp barely moves and a backdrop comes out as a bright wash.
//
// So the anchor is pulled to at most kSceneAnchorReach of the way from `paper` to `ink`:
// scaled down on a dark page, lifted toward white on a light one, where scaling up would
// run a saturated channel past its top. Both faults fall out of the one rule, in both
// polarities: the far end of every ramp is a known distance from the text, whichever end
// of the range the page is.
constexpr int kSceneAnchorReach = 70;   // percent of the paper-to-ink span

Rgb565 sceneTint(uint8_t t, Pal anchor) {
    if (!anchorAllowed(anchor)) anchor = Pal::INK_DIM;
    const Rgb565 paper = palColor(Pal::PAPER);
    const Rgb565 raw = palColor(anchor);
    const float paperL = luminance(paper);
    const float reach = paperL + (luminance(palColor(Pal::INK)) - paperL) *
                                     kSceneAnchorReach / 100.0f;
    const float rawL = luminance(raw);
    // Only ever pulled TOWARD the page, never pushed away from it: a token already
    // inside the reach is left exactly as it was authored, which is what keeps a set
    // whose anchors are all comfortably dim looking the way it always did.
    const bool tooFar = paperL < reach ? rawL > reach : rawL < reach;
    if (!tooFar) return blend(paper, raw, t);
    const auto pull = [rawL, reach](uint8_t v) {
        return static_cast<uint8_t>(
            reach < rawL ? v * reach / rawL
                         : v + (255 - v) * (reach - rawL) / (1.0f - rawL));
    };
    return blend(paper, rgb565(pull(r8(raw)), pull(g8(raw)), pull(b8(raw))), t);
}

int sceneSkyY(const SceneGround& g, uint8_t up) {
    if (g.horizonY <= 0) return 0;
    return g.horizonY - g.horizonY * up / 256;
}

void sceneGlow(Framebuffer& fb, const SceneGround& g, uint8_t up, uint8_t tone,
               Pal anchor) {
    const int h = (g.horizonY - sceneSkyY(g, up)) / 4;
    if (h <= 0) return;
    const int top = g.horizonY - h * 4;
    for (int i = 0; i < 4; ++i)
        fb.fillRect(0, top + i * h, kActiveW, h,
                    sceneTint(static_cast<uint8_t>(tone * (i + 1) / 4), anchor));
}

void sceneSpecks(Framebuffer& fb, const uint8_t (*pts)[2], int n, const SceneGround& g,
                 uint8_t tone, Pal anchor) {
    const Rgb565 c = sceneTint(tone, anchor);
    for (int i = 0; i < n; ++i) fb.fillRect(pts[i][0], sceneSkyY(g, pts[i][1]), 1, 1, c);
}

int sceneDiscReach(int r, int off) {
    int w = 0;
    while ((w + 1) * (w + 1) + off * off <= r * r) ++w;
    return w;
}

void sceneDisc(Framebuffer& fb, int cx, int cy, int r, uint8_t tone, Pal anchor) {
    const Rgb565 c = sceneTint(tone, anchor);
    for (int dy = -r + 1; dy < r; ++dy) {
        const int w = sceneDiscReach(r, dy);
        fb.fillRect(cx - w, cy + dy, w * 2 + 1, 1, c);
    }
}

void sceneSunset(Framebuffer& fb, const SceneGround& g, const SceneSun& sun, uint8_t tone,
                 Pal anchor) {
    const auto [cx, cy, r, gap] = sun;
    constexpr int kBites = 4;
    const Rgb565 cut = palColor(Pal::PAPER);
    sceneDisc(fb, cx, cy, r, tone, anchor);
    int y = cy - r + gap;
    for (int depth = 1; depth <= kBites && y < cy + r; ++depth) {
        fb.fillRect(cx - r, y, r * 2 + 1, depth, cut);
        y += depth + gap;
    }
    fb.fillRect(0, g.horizonY, kActiveW, kActiveH - g.horizonY, cut);
}

void sceneBands(Framebuffer& fb, int y0, int y1, int bands, uint8_t from, uint8_t to) {
    for (int i = 0; i < bands; ++i) {
        const int top = y0 + (y1 - y0) * i / bands;
        const int foot = y0 + (y1 - y0) * (i + 1) / bands;
        const uint8_t t = static_cast<uint8_t>(from + (to - from) * i / (bands - 1));
        fb.fillRect(0, top, kActiveW, foot - top, sceneTone(t));
    }
}

// Column `i` of `n` across `span`. Its edges are taken from the span rather than from a
// per-column width, so a table of any length tiles it exactly instead of leaving a gap at
// the right.
static SceneSpan columnOf(SceneSpan span, int i, int n) {
    const int x0 = span.x + i * span.w / n, x1 = span.x + (i + 1) * span.w / n;
    return {x0, x1 - x0};
}

void sceneSilhouette(Framebuffer& fb, SceneStrip heights, int baseY, uint8_t tone,
                     SceneSpan span, Pal anchor) {
    const Rgb565 c = sceneTint(tone, anchor);
    for (int i = 0; i < heights.n; ++i) {
        const SceneSpan col = columnOf(span, i, heights.n);
        fb.fillRect(col.x, baseY - heights.rows[i], col.w, heights.rows[i], c);
    }
}

void sceneOverhang(Framebuffer& fb, SceneStrip depths, int baseY, uint8_t tone,
                   SceneSpan span, Pal anchor) {
    const Rgb565 c = sceneTint(tone, anchor);
    for (int i = 0; i < depths.n; ++i) {
        const SceneSpan col = columnOf(span, i, depths.n);
        fb.fillRect(col.x, baseY, col.w, depths.rows[i], c);
    }
}

void sceneMiddle(Framebuffer& fb, const SceneGround& g, uint8_t tone, Pal anchor) {
    fb.fillRect(0, g.horizonY, kActiveW, g.floorY - g.horizonY, sceneTint(tone, anchor));
}

void sceneFloor(Framebuffer& fb, const SceneGround& g, uint8_t fill, uint8_t edge, Pal anchor) {
    fb.fillRect(0, g.floorY, kActiveW, kActiveH - g.floorY, sceneTint(fill, anchor));
    fb.fillRect(0, g.floorY, kActiveW, 1, sceneTint(edge, anchor));
}

void sceneFloorSeams(Framebuffer& fb, const SceneGround& g, int pitch, uint8_t tone,
                     Pal anchor) {
    const Rgb565 c = sceneTint(tone, anchor);
    for (int x = pitch / 2; x < kActiveW; x += pitch)
        fb.fillRect(x, g.floorY + 1, 1, kActiveH - g.floorY - 1, c);
}

void scenePost(Framebuffer& fb, int x, int h, const SceneGround& g, uint8_t tone,
               Pal anchor) {
    const Rgb565 c = sceneTint(tone, anchor);
    fb.fillRect(x, g.floorY - h, 5, h, c);
    fb.fillRect(x - 1, g.floorY - h - 3, 7, 3, c);   // the cap
}

int sceneConverge(const SceneGround& g, int floorX, int y) {
    const int vanishX = kActiveW / 2;
    const int span = kActiveH - g.horizonY;
    if (span <= 0) return vanishX;
    if (y <= g.horizonY) return vanishX;
    // Straight lines to a single point: the fan is linear in the row, which is what
    // one-point perspective actually is once the picture plane is the panel.
    return vanishX + (floorX - vanishX) * (y - g.horizonY) / span;
}

void sceneGrid(Framebuffer& fb, const SceneGround& g, int cols, int phase, uint8_t tone,
               Pal anchor) {
    const Rgb565 c = sceneTint(tone, anchor);
    const int span = kActiveH - g.horizonY;
    if (span <= 0 || cols < 2) return;

    // The verticals leave the foot of the canvas across twice its width, so the outer
    // few run off the sides on the way down and the fan reads as wider than the screen
    // rather than as a wedge that happens to fit in it.
    //
    // Each row draws the RUN between where the line is and where it will be one row
    // down, not a single pixel: an outer line crosses several columns per row by the
    // time it reaches the foot, and a pixel per row would leave it a dotted trail.
    for (int i = 0; i < cols; ++i) {
        const int floorX = -kActiveW / 2 + i * (kActiveW * 2) / (cols - 1);
        for (int y = g.horizonY; y < kActiveH; ++y) {
            const int a = sceneConverge(g, floorX, y);
            const int b = sceneConverge(g, floorX, y + 1);
            const int x0 = a < b ? a : b, x1 = a < b ? b : a;
            fb.fillRect(x0, y, x1 - x0 + 1, 1, c);
        }
    }

    // The horizontals, tightening toward the horizon: the row is quadratic in the step,
    // which is the cheapest curve that puts most of the lines in the far half. `phase`
    // walks every one of them one sub-step nearer, and the modulo is what makes the
    // nearest line leaving the bottom the same event as a new one leaving the horizon.
    const int steps = kGridRows * kGridPhaseSteps;
    for (int k = 1; k <= kGridRows; ++k) {
        const int u = (k * kGridPhaseSteps + phase) % steps;
        fb.fillRect(0, g.horizonY + span * u * u / (steps * steps), kActiveW, 1, c);
    }
}

int sceneDrift(int beat, int i, int span) {
    if (span <= 0) return 0;
    // Alternating direction by index, so a field of drifting elements reads as a
    // surface moving rather than as a row of bars all sliding the same way. The phase
    // offset keeps neighbours from arriving at the same mark on the same beat.
    return ((i & 1 ? beat : -beat) + i * 5) % span;
}

}  // namespace mal
