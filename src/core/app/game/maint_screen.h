// maint_screen.h: the MAINT slot: the process list (L2), one process's page with its payment method
// and the PLAYED row's dial (L3), and the running process. A run takes a copy of all three
// (MaintRun). The price, the wallet and the roll are the game's (MaintHost).
#pragma once

#include "core/content/content_arcade.h"   // ArcadeDifficulty, ArcadeGameKind
#include "core/app/game/screen_host.h"
#include "core/device/platform.h"
#include "core/model/maint_rules.h"
#include "core/model/maint_run.h"          // MaintKind

namespace mal {

class Framebuffer;

// What the MAINT action page needs from the game. Game implements it; a test can too.
class MaintHost : public virtual ScreenHost {
public:
    virtual int defragCost() const = 0;
    virtual int maintFailPct() const = 0;                 // a QUICK run's chance to fail
    virtual MaintAnswer maintAnswer(MaintKind k, MaintMethod m) const = 0;
    virtual ArcadeGameKind maintPlayedGame(MaintKind k) const = 0;
    virtual const MaintRun* maintRun() const = 0;   // the process in play, or null

    virtual void startMaint(MaintKind kind, MaintMethod method, ArcadeDifficulty dial) = 0;
    virtual void dismissMaint() = 0;   // end the resolved run, back to its action page

protected:
    ~MaintHost() = default;
};

class MaintScreen {
public:
    // Every entry opens the list on DEFRAG.
    void enter() { row_ = 0; }

    // L2: the process list.
    void onButton(MaintHost& host, const ButtonEvent& ev);
    void stepList(const MaintHost&, int dir);
    void draw(Framebuffer& fb, const MaintHost& host) const;
    // L3: the open process's page.
    void onDetail(MaintHost& host, const ButtonEvent& ev);
    void drawDetail(Framebuffer& fb, const MaintHost& host) const;
    // The process screen: the run's bar, then its outcome.
    void onProcess(MaintHost& host, const ButtonEvent& ev);
    void drawProcess(Framebuffer& fb, const MaintHost& host) const;

    MaintKind kind() const { return kind_; }
    ArcadeDifficulty difficulty() const { return difficulty_; }
    // Test seams (Game's debug hooks): a played run started without the page, at a dial.
    void setKind(MaintKind k) { kind_ = k; }
    void setDifficulty(ArcadeDifficulty d) { difficulty_ = d; }

private:
    // Every opening starts on QUICK with the dial at EASY.
    void open(MaintKind kind) {
        kind_ = kind;
        methodRow_ = 0;
        difficulty_ = ArcadeDifficulty::Easy;
    }

    static constexpr int kRows = 2;   // DEFRAG, AV
    int row_ = 0;
    MaintKind kind_ = MaintKind::Defrag;
    MaintMethod method() const { return maintMethodAt(kind_, methodRow_); }
    int methodRow_ = 0;
    ArcadeDifficulty difficulty_ = ArcadeDifficulty::Easy;
};

}  // namespace mal
