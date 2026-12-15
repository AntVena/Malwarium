#include "core/ui/emote.h"

#include "core/render/canvas.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "generated/assets.h"

namespace mal {

namespace {

// Where a mark is seated against the pet. Left is Right mirrored, glyph and offset both,
// so a pair at the two temples is authored once facing outward.
enum class Seat : uint8_t { Above, Right, Left };

// A mark's offset is in logical px, the units the glyph is drawn in; up is negative.
struct Mark {
    uint8_t frame;
    Seat seat;
    int8_t dx, dy;
};

// One pose of a gesture, held for `beats`. A key with no marks is a blank beat (a blink).
struct Key {
    uint8_t beats;
    uint8_t marks;
    Mark mark[3];
};

struct EmoteDef {
    Emote id;
    const char* name;
    const SpriteData* glyph;
    const Key* keys;
    int keyCount;
};

constexpr Seat A = Seat::Above, R = Seat::Right, L = Seat::Left;

constexpr Key kExclaim[] = {
    {1, 1, {{0, A, 0, 0}}},
    {1, 1, {{1, A, 0, -2}}},
    {5, 1, {{1, A, 0, 0}}},
    {1, 0, {}},
    {1, 1, {{1, A, 0, 0}}},
};
constexpr Key kQuestion[] = {
    {2, 1, {{0, A, 0, 0}}}, {2, 1, {{1, A, 0, 0}}}, {2, 1, {{0, A, 0, 0}}},
    {2, 1, {{1, A, 0, 0}}}, {2, 1, {{0, A, 0, 0}}},
};
constexpr Key kExcited[] = {
    {1, 2, {{0, R, 0, 0}, {0, L, 0, 0}}},  {1, 2, {{1, R, 1, -1}, {1, L, 1, -1}}},
    {1, 2, {{0, R, 0, 0}, {0, L, 0, 0}}},  {1, 2, {{1, R, 1, -1}, {1, L, 1, -1}}},
    {1, 2, {{0, R, 0, 0}, {0, L, 0, 0}}},  {1, 2, {{1, R, 1, -1}, {1, L, 1, -1}}},
    {1, 2, {{0, R, 0, 0}, {0, L, 0, 0}}},  {1, 2, {{1, R, 1, -1}, {1, L, 1, -1}}},
};
constexpr Key kLove[] = {
    {1, 1, {{0, A, 0, 0}}},  {1, 1, {{1, A, 0, -1}}}, {1, 1, {{1, A, 0, -3}}},
    {1, 1, {{1, A, 0, -5}}}, {1, 1, {{1, A, 0, -7}}}, {1, 0, {}},
    {1, 1, {{1, A, 0, -9}}}, {1, 0, {}},              {1, 1, {{0, A, 0, -11}}},
};
constexpr Key kSweat[] = {
    {2, 1, {{0, R, -2, -2}}}, {2, 1, {{0, R, -2, 0}}}, {2, 1, {{0, R, -2, 2}}},
    {1, 1, {{0, R, -2, 4}}},
};
constexpr Key kSleepy[] = {
    {2, 1, {{0, A, 4, 0}}},
    {2, 2, {{0, A, 4, 0}, {0, A, 9, -7}}},
    {2, 3, {{0, A, 4, 0}, {0, A, 9, -7}, {0, A, 14, -14}}},
    {2, 2, {{0, A, 9, -7}, {0, A, 14, -14}}},
    {2, 1, {{0, A, 14, -14}}},
};
constexpr Key kCross[] = {
    {1, 1, {{0, R, -4, 0}}}, {1, 1, {{1, R, -4, 0}}}, {1, 1, {{0, R, -4, 0}}},
    {1, 1, {{1, R, -4, 0}}}, {1, 1, {{0, R, -4, 0}}}, {1, 1, {{1, R, -4, 0}}},
    {2, 1, {{1, R, -4, 0}}},
};
constexpr Key kSparkle[] = {
    {1, 1, {{0, A, -8, 0}}},
    {1, 2, {{1, A, -8, 0}, {0, R, 0, 6}}},
    {1, 3, {{2, A, -8, 0}, {1, R, 0, 6}, {0, L, 0, -2}}},
    {1, 3, {{1, A, -8, 0}, {2, R, 0, 6}, {1, L, 0, -2}}},
    {1, 3, {{0, A, -8, 0}, {1, R, 0, 6}, {2, L, 0, -2}}},
    {1, 2, {{0, R, 0, 6}, {1, L, 0, -2}}},
    {1, 1, {{0, L, 0, -2}}},
};
constexpr Key kTune[] = {
    {2, 1, {{0, R, 0, 0}}}, {2, 1, {{0, R, 2, -3}}}, {2, 1, {{0, R, 0, -6}}},
    {2, 1, {{0, R, 2, -9}}},
};
constexpr Key kPonder[] = {
    {2, 1, {{0, A, -6, 0}}},
    {2, 2, {{0, A, -6, 0}, {0, A, 0, 0}}},
    {4, 3, {{0, A, -6, 0}, {0, A, 0, 0}, {0, A, 6, 0}}},
};

template <int N>
constexpr EmoteDef row(Emote id, const char* name, const SpriteData& glyph,
                       const Key (&keys)[N]) {
    return {id, name, &glyph, keys, N};
}

const EmoteDef kEmotes[] = {
    row(Emote::Exclaim, "EXCLAIM", ASSET_SPR_EMOTE_EXCLAIM, kExclaim),
    row(Emote::Question, "QUESTION", ASSET_SPR_EMOTE_QUESTION, kQuestion),
    row(Emote::Excited, "EXCITED", ASSET_SPR_EMOTE_SQUIGGLE, kExcited),
    row(Emote::Love, "LOVE", ASSET_SPR_EMOTE_HEART, kLove),
    row(Emote::Sweat, "SWEAT", ASSET_SPR_EMOTE_SWEAT, kSweat),
    row(Emote::Sleepy, "SLEEPY", ASSET_SPR_EMOTE_ZZZ, kSleepy),
    row(Emote::Cross, "CROSS", ASSET_SPR_EMOTE_VEIN, kCross),
    row(Emote::Sparkle, "SPARKLE", ASSET_SPR_EMOTE_SPARKLE, kSparkle),
    row(Emote::Tune, "TUNE", ASSET_SPR_EMOTE_NOTE, kTune),
    row(Emote::Ponder, "PONDER", ASSET_SPR_EMOTE_DOTS, kPonder),
};
static_assert(sizeof(kEmotes) / sizeof(kEmotes[0]) == kEmoteCount,
              "every Emote but None has one row");

// The clear air between a mark and the pet, in logical px. Tighter over the head, where
// a mark reads as the pet's own the closer it sits.
constexpr int kGap = 2;
constexpr int kAboveGap = 1;

const EmoteDef* find(Emote e) {
    for (const EmoteDef& d : kEmotes)
        if (d.id == e) return &d;
    return nullptr;
}

const Key* keyAt(const EmoteDef& d, int beat) {
    if (beat < 0) return nullptr;
    for (int i = 0; i < d.keyCount; ++i) {
        if (beat < d.keys[i].beats) return &d.keys[i];
        beat -= d.keys[i].beats;
    }
    return nullptr;
}

// A side mark is centred a quarter of the way down the drawing: level with the head on
// a tall creature, and still beside the body on a squat one.
void drawMark(Framebuffer& fb, const SpriteData& glyph, const Mark& m, const PetBox& box) {
    const int w = logicalToActive(glyph.frameW);
    const int h = logicalToActive(glyph.h);
    const int gap = logicalToActive(kGap);
    const int dy = logicalToActive(m.dy);
    const int temple = box.y0 + (box.y1 - box.y0) / 4 - h / 2 + dy;
    int x = 0, y = 0;
    switch (m.seat) {
        case Seat::Above:
            x = (box.x0 + box.x1 - w) / 2 + logicalToActive(m.dx);
            y = box.y0 - logicalToActive(kAboveGap) - h + dy;
            break;
        case Seat::Right:
            x = box.x1 + gap + logicalToActive(m.dx);
            y = temple;
            break;
        case Seat::Left:
            x = box.x0 - gap - w - logicalToActive(m.dx);
            y = temple;
            break;
    }
    // An above-head mark short of room gives up its gap and sits on the head; one that
    // still will not fit goes beside it.
    if (y < box.ceiling) {
        const bool onHead = m.seat == Seat::Above &&
                            box.ceiling - y <= logicalToActive(kAboveGap + 1);
        if (m.seat == Seat::Above && !onHead) x = box.x1 + gap + logicalToActive(m.dx);
        y = box.ceiling;
    }
    // Kept on the canvas: a pet wide or near an edge still makes its gesture whole.
    if (x < 0) x = 0;
    if (x > kActiveW - w) x = kActiveW - w;
    drawSpriteFlash(fb, glyph, m.frame, x, y, kScaleNum, kScaleDen, palColor(Pal::INK), 255,
                    0, m.seat == Seat::Left);
}

}  // namespace

PetBox petBox(const SpriteData& pet, int frame, int row, int x, int y, bool mirror) {
    PetBox b;
    b.x0 = x + logicalToActive(spriteContentX0(pet, mirror));
    b.x1 = x + logicalToActive(spriteContentX1(pet, mirror));
    b.y0 = y + logicalToActive(spriteContentTop(pet, frame, row));
    b.y1 = y + logicalToActive(pet.h);
    return b;
}

const char* emoteName(Emote e) {
    const EmoteDef* d = find(e);
    return d ? d->name : "NONE";
}

int emoteBeats(Emote e) {
    const EmoteDef* d = find(e);
    if (!d) return 0;
    int n = 0;
    for (int i = 0; i < d->keyCount; ++i) n += d->keys[i].beats;
    return n;
}

void drawEmote(Framebuffer& fb, Emote e, int beat, const PetBox& box) {
    const EmoteDef* d = find(e);
    if (!d) return;
    const Key* k = keyAt(*d, beat);
    if (!k) return;
    for (int i = 0; i < k->marks; ++i) drawMark(fb, *d->glyph, k->mark[i], box);
}

}  // namespace mal
