// worm_replicas.h: the two glyphs the Worm line's copies are drawn with, and how one is seated on a
// shelf. One pair for every worm (assets/CREATURE_VISUAL_RULES.md): a 6-frame strip in idle, attack
// and death pairs, `+ (beat & 1)` flipping within one.
//
// Shared, since the fight (combat_copies.cpp) and the habitat (game_render.cpp) both draw copies,
// and one must look the same in each.
#pragma once

#include "core/render/canvas.h"   // kScaleNum, kScaleDen: the habitat's sprite scale
#include "core/render/sprite.h"   // SpriteData, drawSpriteUpscaled

namespace mal {

class Framebuffer;

constexpr int kReplicaIdleFrame = 0;    // + (beat & 1) for the squiggle
constexpr int kReplicaAttackFrame = 2;  // + (beat & 1) for the chomp
constexpr int kReplicaDeathFrame = 4;   // + (beat & 1) for the dissolve

// One slot's width on the shelf: the glyph plus a little air, so neighbours read as
// separate copies rather than one crowd.
constexpr int kReplicaSlotW = 30;

// Seat one glyph. Bottom-anchored on the shelf like the fighters, so the replicas
// stand on the same ground line the parent does.
//
// The scale defaults to the habitat's, which is the only one the idle screen has. The
// fight passes 1/1, its stage's (ui/combat_stage.h): a copy drawn at the habitat's scale
// there would stand taller than the worm that made it.
struct SeatedReplica {
    const SpriteData& sprite;
    int frame;
    int cx, shelfY;
    int num = kScaleNum, den = kScaleDen;
    Mirror mirror = Mirror::None;
};
inline void drawReplica(Framebuffer& fb, const SeatedReplica& r) {
    const int w = r.sprite.frameW * r.num / r.den;
    const int h = r.sprite.h * r.num / r.den;
    drawSpriteUpscaled(fb, {r.sprite, r.frame, r.cx - w / 2, r.shelfY - h, r.num, r.den,
                            /*row=*/0, r.mirror});
}

}  // namespace mal
