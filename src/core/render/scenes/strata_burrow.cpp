#include "core/render/scenes/draws.h"

#include "core/render/canvas.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"

namespace mal {

namespace {

// UNDERGROUND, where a Ground mover is at home. No silhouette against a field here: the banded
// strata ARE the picture, and the tunnel is the one hole in them.
//
// The layers have to stand well apart in value, or a section is a grey slab with lines in it.
constexpr uint8_t kToneTopsoil = 26;
constexpr uint8_t kToneStrataA = 58;
constexpr uint8_t kToneStrataB = 20;
constexpr uint8_t kToneGrit = 78;
constexpr uint8_t kToneCable = 88;
constexpr uint8_t kToneCableCore = 150;
constexpr uint8_t kToneTunnel = 10;    // the darkest thing here
constexpr uint8_t kToneRim = 74;
constexpr uint8_t kToneRoot = 70;
constexpr uint8_t kToneBedFill = 56;
constexpr uint8_t kToneBedLip = 116;

// The layers from the top, each `depth` of the 64 between there and the floor.
enum class Pack : uint8_t { Set, Loose };   // loose is speckled
struct Layer { uint8_t depth; uint8_t tone; Pack pack; };
constexpr Layer kLayers[] = {{6, kToneTopsoil, Pack::Set}, {17, kToneStrataA, Pack::Set},
                             {5, kToneGrit, Pack::Loose},  {20, kToneStrataB, Pack::Set},
                             {8, kToneStrataA, Pack::Loose}, {8, kToneStrataB, Pack::Set}};
constexpr int kLayerScale = 64;

constexpr uint8_t kSpeckles[] = {7, 19, 33, 41, 58, 66, 79, 91, 103, 118,
                                 131, 144, 157, 169, 182, 195, 207, 217};

// How far a bedding plane wanders off level: straight ones make a stacked bar chart. Each layer
// reads it from its own place, or the whole section looks folded.
constexpr int8_t kBedding[] = {0, 1, 1, 2, 2, 1, 0, 0, -1, -2, -2, -1, 0, 1,
                               2, 3, 2, 1, 0, -1, -1, -2, -1, 0, 1, 1, 0, -1};
int bedding(int layer, int x) {
    return kBedding[(x / 4 + layer * 7) % static_cast<int>(sizeof(kBedding))];
}

// Roots, the only verticals, which stop the section reading as a gradient.
struct Root { int x, top, len, lean; };
constexpr Root kRoots[] = {{22, 4, 62, 1}, {88, 2, 44, -1}, {148, 6, 74, 1},
                           {198, 3, 52, -1}, {120, 8, 34, 1}};

constexpr uint8_t kCableUp = 128;
constexpr int kCableH = 5;
constexpr int kCableSagPitch = 56, kCableSag = 2;

// Out of the middle columns, which are where a screen draws.
constexpr int kTunnelX = 42;
constexpr uint8_t kTunnelUp = 52;
constexpr int kTunnelR = 21;
constexpr int kThroatLen = 54;

void drawLayers(Framebuffer& fb, const SceneGround& g) {
    int y = 0, layer = 0;
    for (const Layer& l : kLayers) {
        const int h = g.floorY * l.depth / kLayerScale;
        const Rgb565 c = sceneTone(l.tone);
        for (int x = 0; x < kActiveW; ++x) fb.fillRect(x, y + bedding(layer, x), 1, h + 4, c);
        if (l.pack == Pack::Loose)
            for (uint8_t x : kSpeckles)
                fb.fillRect(x, y + h / 2 + bedding(layer, x), 1, 1, sceneTone(kToneGrit + 30));
        y += h;
        ++layer;
    }
    // The shares round down, so the last layer runs on to the floor.
    if (y < g.floorY) fb.fillRect(0, y, kActiveW, g.floorY - y, sceneTone(kToneStrataB));
}

void drawRoot(Framebuffer& fb, const SceneGround& g, const Root& r) {
    const int top = g.floorY * r.top / kLayerScale;
    for (int k = 0; k < r.len; ++k)
        fb.fillRect(r.x + r.lean * k / 12, top + k, k < r.len / 2 ? 2 : 1, 1,
                    sceneTone(kToneRoot));
}

// A live core in a sheath, sagging, and the brightest thing down here.
void drawCable(Framebuffer& fb, const SceneGround& g) {
    const int top = sceneSkyY(g, kCableUp);
    for (int x = 0; x < kActiveW; ++x) {
        const int p = x % kCableSagPitch;
        const int sag = kCableSag * p * (kCableSagPitch - p) * 4 /
                        (kCableSagPitch * kCableSagPitch);
        fb.fillRect(x, top + sag, 1, kCableH, sceneTone(kToneCable));
        fb.fillRect(x, top + sag + kCableH / 2, 1, 1, sceneTone(kToneCableCore));
    }
}

// The throat running back into the wall and the lit upper lip are what make the disc a hole and
// not a circle painted on it.
void drawTunnel(Framebuffer& fb, int cy, int beat) {
    for (int k = 0; k < kThroatLen; ++k) {
        // Quadratic: a straight taper reads as an arrow.
        const int rem = kThroatLen - k;
        const int h = (kTunnelR - 4) * rem * rem / (kThroatLen * kThroatLen);
        fb.fillRect(kTunnelX + kTunnelR + k, cy - h, 1, h * 2, sceneTone(kToneTunnel + k / 6));
    }
    sceneDisc(fb, kTunnelX, cy, kTunnelR, kToneRim);
    sceneDisc(fb, kTunnelX, cy, kTunnelR - 3, kToneTunnel);
    for (int dx = -kTunnelR + 4; dx < kTunnelR - 3; ++dx)
        fb.fillRect(kTunnelX + dx, cy - sceneDiscReach(kTunnelR - 1, dx), 1, 2,
                    sceneTone(kToneRim + 44));
    // One loose clod falling through it, which is all the motion there is.
    fb.fillRect(kTunnelX + 6, cy - kTunnelR + 4 + (beat * 5) % (kTunnelR * 2 - 8), 2, 2,
                sceneTone(kToneGrit));
}

}  // namespace

void drawStrataBurrowScene(Framebuffer& fb, int beat, const SceneGround& g) {
    fb.clear(palColor(Pal::PAPER));
    drawLayers(fb, g);
    for (const Root& r : kRoots) drawRoot(fb, g, r);
    drawCable(fb, g);
    drawTunnel(fb, sceneSkyY(g, kTunnelUp), beat);
    sceneFloor(fb, g, kToneBedFill, kToneBedLip);
}

}  // namespace mal
