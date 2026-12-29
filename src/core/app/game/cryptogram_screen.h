// cryptogram_screen.h: the DECRYPTOGRAM board (Nav::Cryptogram) over a CryptogramRun, which holds
// everything. A and C are the cursor's two directions, B accepts, and the A+C chord hands a held
// letter back or opens the RULES page. The verdict is banked as the board stops, and B leaves; both
// are the game's (CryptogramHost).
#pragma once

#include "core/app/game/board_host.h"
#include "core/model/cryptogram.h"   // CryptogramTier

namespace mal {

struct CryptogramRun;

class CryptogramHost : public BoardHost {
public:
    virtual CryptogramRun* liveCryptogram() = 0;   // null with no board open
    virtual const CryptogramRun* cryptogramRun() const = 0;
    virtual const char* cryptogramPrizeLabel() const = 0;
    virtual void openGameBrief() = 0;
    // Start the hold that repeats A or C's step on the tick.
    virtual void armHoldRepeat(Button b) = 0;
    virtual void settleCryptogram() = 0;   // bank the verdict
    virtual void finishCryptogram() = 0;   // leave the board

protected:
    ~CryptogramHost() = default;
};

class CryptogramScreen {
public:
    void onButton(CryptogramHost& host, const ButtonEvent& ev);
    void draw(Framebuffer& fb, const CryptogramHost& host) const;
};

}  // namespace mal
