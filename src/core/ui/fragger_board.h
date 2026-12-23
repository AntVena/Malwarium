// fragger_board.h: the FRAGGER board.
#pragma once

#include "core/ui/play_hud.h"

namespace mal {

class Fragger;

// The lanes, the falling blocks, the scan head and the footer. The shot is the last one
// fired, drawn as a beam up its lane until the next row falls (-1 lane for none;
// Fragger::fire for what `shotRow` means).
void drawFraggerBoard(Framebuffer& fb, const Fragger& f, const PlayHud& hud, int shotLane,
                      int shotRow);

}  // namespace mal
