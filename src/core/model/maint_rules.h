// maint_rules.h: how a MAINT process can be paid for, and whether it can run now.
//
// The page that offers a process and the game that starts it ask the same question here,
// so the page never arms a run the game would refuse.
#pragma once

#include <cstdint>

#include "core/model/maint_run.h"   // MaintKind

namespace mal {

class PetModel;

// The ways to pay for the same clean: luck, an item, or skill. QUICK rolls and may fail;
// TOOL spends a Defrag Tool for a guaranteed clean; PLAYED hands off to a minigame
// (content_arcade.h's kDefragPlayedGame / kAvPlayedGame) and is worth what the board was.
enum class MaintMethod : uint8_t { Quick, Tool, Played };

// The methods a process offers, in the order its page lists them. AV is free, so it has no
// TOOL. PLAYED is always last.
int maintMethodCount(MaintKind kind);
MaintMethod maintMethodAt(MaintKind kind, int row);

enum class MaintAnswer : uint8_t { CanRun, NothingToDo, NotEnoughBits, NoTool };

// What the player can pay with, against the process's price in Bits (0 for a free one).
struct MaintMeans {
    int bits = 0;
    int cost = 0;
    int tools = 0;   // Defrag Tools held
};

// Whether the process has no work on this pet.
bool maintNothingToDo(MaintKind kind, const PetModel& m);
MaintAnswer maintAnswer(MaintKind kind, MaintMethod method, const PetModel& m,
                        const MaintMeans& means);

}  // namespace mal
