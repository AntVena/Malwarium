// stacker_board.h: the Stacker's board.
#pragma once

#include "core/ui/play_hud.h"

namespace mal {

class Stacker;

// Draws the locked stack, the run currently in hand, and either the controls or the
// result, over the shared footer.
void drawStackerBoard(Framebuffer& fb, const Stacker& s, const PlayHud& hud);

}  // namespace mal
