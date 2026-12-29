// play_hud.h: what every played board's draw shares: the footer that says what the run is
// worth in whichever context is paying for it, and the mark that means "threat".
#pragma once

namespace mal {

class Framebuffer;

// A played board's footer, filled in by Game so no board knows which context it is in. A cabinet
// reads `score` against `scoreMax`. A MAINT run reads the disk as it will stand (`fragNow`), what
// the run has taken off it (`fragOff`), and what it has earned (`bits`, when the process
// `paysBits`).
struct PlayHud {
    const char* title = "";
    bool arcade = false;
    int score = 0;
    int scoreMax = 0;
    int fragNow = 0;
    int fragOff = 0;
    int bits = 0;
    bool paysBits = false;
};

// The footer's right column.
void drawPlayHudWorth(Framebuffer& fb, const PlayHud& hud);

// The one shape on a board that is a threat: a hollow frame crossed out, the AV map's
// quarantine mark at block size. A shape, so it reads in grayscale.
void drawThreatBlock(Framebuffer& fb, int x, int y, int w, int h);

}  // namespace mal
