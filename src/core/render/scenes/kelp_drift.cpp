#include "core/render/scenes/draws.h"

#include "core/render/canvas.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"

namespace mal {

namespace {

// UNDER THE SURFACE, where a swimmer is at home. The water darkens DOWNWARD, the opposite of
// every horizon scene: that is what says you are looking up through it. It never gets as dark
// as nothing, because the pet stands at the bed and has to read against it.
constexpr uint8_t kToneSurface = 50;
constexpr uint8_t kToneDeep = 26;
constexpr uint8_t kToneShaft = 62;
constexpr uint8_t kToneKelp = 44;
constexpr uint8_t kToneKelpNear = 78;
constexpr uint8_t kToneBlade = 66;
constexpr uint8_t kToneBubble = 118;
constexpr uint8_t kToneBed = 56;
constexpr uint8_t kToneBedLip = 108;

constexpr int kWaterBands = 4;

// Sunlight, all slanted one way, in the outer thirds where no screen draws text.
struct Shaft { int x, w; };
constexpr Shaft kShafts[] = {{14, 9}, {36, 5}, {176, 7}, {200, 11}};
constexpr int kShaftLean = 3;   // columns a shaft slides per quarter of its fall

void drawShafts(Framebuffer& fb, const SceneGround& g) {
    const Rgb565 tone = sceneTone(kToneShaft);
    for (const Shaft& s : kShafts)
        for (int y = 0; y < g.horizonY; ++y)
            fb.fillRect(s.x + y * kShaftLean / (g.horizonY / 4 + 1), y, s.w, 1, tone);
}

// A stand of kelp: one stipe rooted in the bed, throwing blades off alternate sides.
struct Stand { int x, h, w; uint8_t tone; int sway; int bladePitch; };
constexpr Stand kStands[] = {
    {18, 126, 5, kToneKelpNear, 7, 11}, {34, 100, 4, kToneKelp, 5, 13},
    {190, 118, 5, kToneKelpNear, 6, 12}, {206, 86, 4, kToneKelp, 4, 14},
    {52, 74, 3, kToneKelp, 4, 15}, {170, 66, 3, kToneKelp, 5, 16}};
constexpr int kBladeLen = 7;

// `lean` is which way the water pushes, -1..1, and the further from the root the further it goes.
void drawStand(Framebuffer& fb, const Stand& st, int lean, int floorY) {
    const Rgb565 stipe = sceneTone(st.tone), blade = sceneTone(kToneBlade);
    for (int up = 0; up < st.h; ++up) {
        const int x = st.x + st.sway * up / st.h * lean, y = floorY - up;
        fb.fillRect(x, y, st.w, 1, stipe);
        if (up % st.bladePitch) continue;
        const bool right = (up / st.bladePitch) & 1;
        const int len = kBladeLen - (up % 3);
        for (int b = 1; b <= len; ++b)
            fb.fillRect(right ? x + st.w - 1 + b : x - b, y + b * b / len, 1, 1, blade);
    }
}

constexpr uint8_t kBubbles[][2] = {{26, 60}, {58, 24}, {180, 44}, {198, 12}, {90, 8}};
constexpr int kBubbleRise = 46;   // how far one climbs before it starts again

void drawBubbles(Framebuffer& fb, const SceneGround& g, int beat) {
    int i = 0;
    for (const auto& b : kBubbles) {
        const int rise = (beat * 3 + i++ * 9) % kBubbleRise;
        fb.fillRect(b[0], sceneSkyY(g, b[1]) - rise, 2, 2, sceneTone(kToneBubble));
    }
}

}  // namespace

void drawKelpDriftScene(Framebuffer& fb, int beat, const SceneGround& g) {
    fb.clear(palColor(Pal::PAPER));
    // One body of water down to its bed, so there is no middle band.
    sceneBands(fb, 0, g.floorY, kWaterBands, kToneSurface, kToneDeep);
    drawShafts(fb, g);
    int i = 0;
    for (const Stand& st : kStands) drawStand(fb, st, (beat + i++) % 3 - 1, g.floorY);
    drawBubbles(fb, g, beat);
    sceneFloor(fb, g, kToneBed, kToneBedLip);
}

}  // namespace mal
