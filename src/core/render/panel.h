// panel.h: the composed physical panel, for tiers that hold it in memory.
//
// The desktop preview, the browser build and the frame dumper each want the whole 240x240
// picture: the active canvas inside a bezel cleared to the paper field. The device pushes
// the active canvas straight to the display and clears its bezel there instead.
#pragma once

#include <cstddef>
#include <vector>

#include "core/render/canvas.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"

namespace mal {

inline void composePanel(const Framebuffer& active, std::vector<Rgb565>& panel) {
    panel.assign(static_cast<size_t>(kPanelW) * kPanelH, palColor(Pal::PAPER));
    for (int y = 0; y < kActiveH; ++y) {
        const Rgb565* src = active.data() + static_cast<size_t>(y) * kActiveW;
        Rgb565* dst = panel.data() + static_cast<size_t>(y + kBezel) * kPanelW + kBezel;
        for (int x = 0; x < kActiveW; ++x) dst[x] = src[x];
    }
}

}  // namespace mal
