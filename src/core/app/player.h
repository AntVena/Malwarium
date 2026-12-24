// player.h: the player, the pet they are raising and the bag they carry.
//
// These three are what nearly every rule reads, so they travel together: code that needs
// more than one of them takes a Player rather than reaching for Game.
#pragma once

#include "core/app/operator.h"
#include "core/model/inventory.h"
#include "core/model/pet.h"

namespace mal {

struct Player {
    Operator op;     // outlives every pet; WIPE EVERYTHING replaces it
    Pet pet;         // the active one
    Inventory bag;
};

}  // namespace mal
