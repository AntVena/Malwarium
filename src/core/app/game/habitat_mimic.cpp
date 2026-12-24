#include "core/app/game/home_habitat.h"

#include "core/render/canvas.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"

// habitat_mimic.cpp: a shapeshifting line wearing another family's creature on the idle
// shelf (core/model/idle_mimic.h). Both stand on the pet's feet, centred on it; a
// scanline comes down over them, and above it is whoever is taking over.

namespace mal {

namespace {

constexpr int kScanlinePx = 2;

}  // namespace

void HomeHabitat::drawMimic(Framebuffer& fb, const PlacedSprite& pet, int beat) const {
    const SpriteData& sheet = *mimicWorn_;
    const int feet = pet.y + pet.h();
    const PlacedSprite worn{sheet, idleFrame(sheet, beat),
                            pet.x + pet.w() / 2 - sheet.frameW * kScaleNum / kScaleDen / 2,
                            feet - sheet.h * kScaleNum / kScaleDen, kScaleNum, kScaleDen,
                            /*row=*/0, spriteMirrorToFace(sheet, wander_.headingRight())};

    const MimicStage stage = mimic_.stage();
    if (stage == MimicStage::Hold) { drawSpriteUpscaled(fb, worn); return; }

    const int top = pet.y < worn.y ? pet.y : worn.y;
    const int lineY = lerp(top, feet, mimic_.wipe(), kIdleMimicWipeBeats);
    const bool takingOver = stage == MimicStage::WipeIn;
    const PlacedSprite& above = takingOver ? worn : pet;
    const PlacedSprite& below = takingOver ? pet : worn;
    fb.setClip(0, 0, kActiveW, lineY);
    drawSpriteUpscaled(fb, above);
    fb.setClip(0, lineY, kActiveW, kActiveH - lineY);
    drawSpriteUpscaled(fb, below);
    fb.clearClip();
    if (lineY >= feet) return;
    const int x0 = pet.x < worn.x ? pet.x : worn.x;
    const int petR = pet.x + pet.w(), wornR = worn.x + worn.w();
    const int x1 = petR > wornR ? petR : wornR;
    fb.fillRect(x0, lineY, x1 - x0, kScanlinePx, palColor(Pal::ACCENT));
}

}  // namespace mal
