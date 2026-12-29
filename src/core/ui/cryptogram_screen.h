// cryptogram_screen.h: THE DECRYPTOGRAM's board and copy: the struck-out quote, the letter pool
// under it and the verdict, all visible at once, since the deduction needs both halves. Rules in
// core/model/cryptogram.h, quotes in core/content/content_quotes.h.
#pragma once

#include "core/model/cryptogram.h"

namespace mal {

class Framebuffer;

// The board. `attribution` is drawn only once the quote is solved (it is the reward
// for finishing, never something to guess at), so it may be anything before then and
// the screen will not have shown it.
//
struct CryptogramView {
    const char* attribution = "";
    // The quote's standing, which the header states as the difficulty word: it is also
    // the promise that a lost board comes back easier, and that promise is worth more on
    // screen than off. Ignored for an arcade run, where the cabinet's own dial set the
    // opening and the quote's standing is not what is being played.
    CryptogramTier tier{};
    // What THIS board is playing for, on screen throughout. `prizeLabel` names the account unlock
    // beside the Bits, or is null for a replay, which pays Bits alone.
    int prizeBits = 0;
    const char* prizeLabel = nullptr;
    // A cabinet run: the prize line becomes the cabinet's, which the till pays on the way
    // out.
    bool arcade = false;
    // Drives the cursor's blink: the only motion on the board, and the thing that says
    // which of the two picks the buttons are currently driving.
    int beat = 0;
};
void drawCryptogramBoard(Framebuffer& fb, const Cryptogram& c, const CryptogramView& v);

}  // namespace mal
