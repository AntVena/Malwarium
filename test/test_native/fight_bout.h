// fight_bout.h: a bout to draw. Two fighters, the view they are seen through and the frame
// that comes out, shared by the gates over the fight screen (test_fight_screen.cpp and
// test_fight_readouts.cpp).
#pragma once

#include "test_gates.h"

inline const ContentRegistry& content() {
    static const ContentRegistry reg = ContentRegistry::embedded();
    return reg;
}

struct Bout {
    Combatant player = mkCombatant(content(), "PET", 100, 20, {"quick_jab"});
    Combatant enemy = mkCombatant(content(), "RIVAL", 100, 1, {"quick_jab"});
    int exploits = 1;
    CombatView v = fightView(content().sprite("SPR_PET_PAYPUP"),
                             content().sprite("SPR_PET_PINGCUB"));

    Combat fight() const {
        Combat c;
        Combat::Terms t{Combat::Stakes::Safe, 7};
        t.exploitUses = exploits;
        c.begin(player, enemy, t);
        return c;
    }
    Framebuffer draw(const Combat& c) const {
        Framebuffer fb(kActiveW, kActiveH);
        drawCombat(fb, c, v);
        return fb;
    }
    Framebuffer draw() const { return draw(fight()); }
};

inline bool same(const Framebuffer& a, const Framebuffer& b) {
    return !regionDiffers(a, b, 0, 0, kActiveW, kActiveH);
}
