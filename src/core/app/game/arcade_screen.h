// arcade_screen.h: the GAMES slot: the cabinet list (L2), one cabinet's page with its difficulty
// dial (L3), and the payout after a run. A run takes a copy of the cabinet and the dial
// (ArcadeRun), so the list stays where the player left it. Which cabinets are offered, and what
// they have been played to, are the game's (ArcadeHost).
#pragma once

#include "core/content/content_arcade.h"   // ArcadeDifficulty
#include "core/app/game/screen_host.h"
#include "core/device/platform.h"
#include "core/model/arcade_run.h"         // ArcadeResult

namespace mal {

class Framebuffer;

// What GAMES needs from the game. Game implements it; a test can too.
class ArcadeHost : public virtual ScreenHost {
public:
    virtual void startArcadeRun(int cabinet, ArcadeDifficulty dial) = 0;

protected:
    ~ArcadeHost() = default;
};

class ArcadeScreen {
public:
    // Every entry opens the list on the first cabinet. The dial keeps its setting.
    void enter() { row_ = 0; }
    // A reset puts the dial back to its default too.
    void reset() { *this = ArcadeScreen{}; }
    // The payout screen's result, frozen when the run settles.
    void showResult(const ArcadeResult& r) { result_ = r; }
    const ArcadeResult& result() const { return result_; }

    void onList(ArcadeHost& host, const ButtonEvent& ev);
    void onCabinet(ArcadeHost& host, const ButtonEvent& ev);
    // Informational: the run is banked already, so any press leaves.
    void onResult(ArcadeHost& host, const ButtonEvent&) { host.closeDetail(); }
    // The list's cursor walks raw table order and stops only on offered cabinets.
    void stepList(const ArcadeHost& host, int dir);

    void drawList(Framebuffer& fb, const ArcadeHost& host) const;
    void drawCabinet(Framebuffer& fb, const ArcadeHost& host) const;
    void drawResult(Framebuffer& fb, const ArcadeHost& host) const;

    // A ROSTER index throughout, so the tallies and the start call index the same space
    // whether or not anything is hidden. It differs from the row position whenever a
    // cabinet is locked out of the list.
    int row() const { return row_; }
    ArcadeDifficulty difficulty() const { return difficulty_; }

private:
    int row_ = 0;
    ArcadeDifficulty difficulty_ = ArcadeDifficulty::Medium;
    ArcadeResult result_;
};

}  // namespace mal
