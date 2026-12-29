// shiboleet_screen.h: THE SHIBOLEET: a hail, a riddle when the fluency roll called for one, and a
// verdict. Three pages and one meeting (core/model/shiboleet_meeting.h), so one screen, which holds
// the riddle's cursor. Moving the meeting on is the game's (game_shiboleet.cpp).
#pragma once

#include <cstdint>

#include "core/app/game/screen_host.h"
#include "core/device/platform.h"

namespace mal {

class Framebuffer;
struct ShiboleetMeeting;

// What the pages need from the game. Game implements it; a test can too.
class ShiboleetHost : public virtual ScreenHost {
public:
    virtual const ShiboleetMeeting& shiboleetMeeting() const = 0;
    virtual int eventHoldBeat() const = 0;   // how far the page's hands-off hold has run

    // Each page moves on by itself after a hold; a press starts that hold again so a
    // player still reading is not hurried past it.
    virtual void restartEventHold() = 0;
    virtual void openShiboleetWelcome() = 0;     // past the hail
    virtual void answerShiboleet(int row) = 0;
    virtual void leaveShiboleetUnanswered() = 0;
    virtual void finishShiboleet() = 0;          // past the verdict

protected:
    ~ShiboleetHost() = default;
};

class ShiboleetScreen {
public:
    // A riddle always opens on its first reply.
    void open() { row_ = 0; }
    int row() const { return row_; }

    void onHail(ShiboleetHost& host, const ButtonEvent& ev);
    void onRiddle(ShiboleetHost& host, const ButtonEvent& ev);
    void onVerdict(ShiboleetHost& host, const ButtonEvent& ev);
    void drawHail(Framebuffer& fb, const ShiboleetHost& host) const;
    void drawRiddle(Framebuffer& fb, const ShiboleetHost& host) const;
    void drawVerdict(Framebuffer& fb, const ShiboleetHost& host) const;

private:
    int row_ = 0;   // the reply under the cursor
};

}  // namespace mal
