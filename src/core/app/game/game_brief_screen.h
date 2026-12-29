// game_brief_screen.h: the RULES overlay, over whichever game is up and paused. A+C opens it, and
// so does the first egg of a line. One serves every game, with rows keyed by ArcadeGameKind, so
// they read the same from a cabinet, MAINT or a hatch. The rows are the game's
// (Game::gameBriefRows).
#pragma once

#include <vector>

#include "core/device/platform.h"

namespace mal {

class Framebuffer;
struct ProseRow;

class GameBriefScreen {
public:
    void open() {
        open_ = true;
        scroll_ = 0;
    }
    // The hatch opened it. That reading leads with what the egg stakes, B walks it off
    // its last page into play, and C skips straight to the board. No-op while closed.
    void markIntro() { intro_ = open_; }
    void close() {
        open_ = false;
        intro_ = false;
        scroll_ = 0;
    }
    bool isOpen() const { return open_; }
    bool intro() const { return intro_; }

    // B pages, C or the chord closes. Returns whether the page changed.
    bool onButton(const std::vector<ProseRow>& rows, const ButtonEvent& ev);
    void draw(Framebuffer& fb, const char* title, const std::vector<ProseRow>& rows,
              int beat) const;

private:
    bool open_ = false;
    int scroll_ = 0;
    bool intro_ = false;
};

}  // namespace mal
