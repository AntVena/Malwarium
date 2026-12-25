// bare_fight.h: two fighters with nothing on them, so a gate stages the one field it is
// about and any other number in the result is that field's doing.
#pragma once

#include "test_gates.h"

inline constexpr int kBody = 1000;

inline MoveDef attack(int power) {
    return {"t_hit", "Hit", MoveDef::Kind::Attack, power, 1, "", Stage::BootSector};
}

inline const MoveDef kIdle{"t_idle", "Idle", MoveDef::Kind::Defend, 0, 1, "", Stage::BootSector};

inline Combatant fighter(const MoveDef& mv, float speed) {
    Combatant c;
    c.stage = Stage::Daemon;
    c.maxHealth = c.health = kBody;
    c.speed = speed;
    c.moves = {&mv};
    c.chainFollow = {nullptr};
    return c;
}

using Setup = void (*)(Combatant& actor, Combatant& target);

// `turns` of a fighter so fast the other never acts, after `setup` has staged the two. The
// actor is the player, so the Health it is given is the Health it fights at.
inline Combat swing(const MoveDef& mv, Setup setup = nullptr, int turns = 1, uint32_t seed = 5) {
    Combatant a = fighter(mv, 1000), t = fighter(kIdle, 1);
    if (setup) setup(a, t);
    Combat c;
    c.begin(a, t, {Combat::Stakes::Safe, seed, Combat::Opener::BySpeed, a.health});
    for (int i = 0; i < turns; ++i) c.step();
    return c;
}

inline int damage(const MoveDef& mv, Setup setup = nullptr) {
    return kBody - swing(mv, setup).enemy().health;
}
