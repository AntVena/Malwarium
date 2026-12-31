// port_knock_screen.h: the PORT KNOCK board (Nav::PortKnock), a GAMES cabinet over the PortKnock
// run (core/model/port_knock.h). It draws the ports and who is knocking, and turns A, B and C into
// a knock on one port each. What a run pays is the game's (PortKnockHost::finishPortKnock).
#pragma once

#include "core/app/game/board_host.h"

namespace mal {

class PortKnock;

class PortKnockHost : public BoardHost {
public:
    virtual const PortKnock& portKnock() const = 0;
    virtual void knockPort(int port) = 0;
    virtual void finishPortKnock() = 0;

protected:
    ~PortKnockHost() = default;
};

class PortKnockScreen {
public:
    void onButton(PortKnockHost& host, const ButtonEvent& ev);
    void draw(Framebuffer& fb, const PortKnockHost& host) const;
};

}  // namespace mal
