// decryption_screen.h: the DISK DECRYPTION board (Nav::Decryption), over a DiskDecryption run
// (core/model/disk_decryption.h). Holds how much the board discloses: the arcade's easy cabinet
// shows the damage per cell. A cycles the slot's colour, B settles it and C steps back. What a run
// buys is the game's (DecryptionHost).
#pragma once

#include "core/app/game/board_host.h"
#include "core/model/disk_decryption.h"   // DecryptHints

namespace mal {

class DecryptionHost : public BoardHost {
public:
    virtual DiskDecryption& liveDecryption() = 0;
    virtual const DiskDecryption& decryption() const = 0;
    virtual void settleDecryption() = 0;   // the run has ended: bank what it won
    virtual void finishDecryption() = 0;

protected:
    ~DecryptionHost() = default;
};

class DecryptionScreen {
public:
    void open(DecryptHints hints) { hints_ = hints; }
    void onButton(DecryptionHost& host, const ButtonEvent& ev);
    void draw(Framebuffer& fb, const DecryptionHost& host) const;

private:
    DecryptHints hints_ = DecryptHints::Anonymous;
};

}  // namespace mal
