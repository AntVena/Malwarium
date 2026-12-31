// creature_defs.h: a creature, the family it belongs to and the egg that hatches one.
#pragma once

#include <cstdint>
#include <cstring>

#include "tunables.h"  // kMaxMoveSlots, kBranch*

namespace mal {

enum class Stage { BootSector, Process, Script, Daemon };

// Also MoveDef::Kind.
enum class MoveKind { Attack, Defend };

// How a creature moves around its habitat at rest: the wander's pace (idle_wander.cpp's kPaces),
// and whether the pose takes the shelf BOB, the 2px lift on alternate beats.
//   Walk:   on the floor, and lifts.
//   Fly:    clear of the shelf.
//   Swim:   drifts on both axes, with no bob: a lift over a drift reads as jitter.
//   Ground: on the floor and STAYS there, for a worm, or for an authored idle a second rise would
// turn into a bounce.
//   Static: goes nowhere, as most eggs do. It still lifts: the bob is its breath.
enum class Locomotion : uint8_t { Walk, Fly, Swim, Ground, Static };

inline const char* stageName(Stage s) {
    switch (s) {
        case Stage::BootSector: return "Boot Sector";
        case Stage::Process: return "Process";
        case Stage::Script: return "Script";
        case Stage::Daemon: return "Daemon";
    }
    return "?";
}
constexpr int stageIndex(Stage s) { return static_cast<int>(s); }

// Raise it when a creature needs another: every row pays for the slot.
constexpr int kMaxAnimClips = 5;

// One named animation loop over a single row of a creature's sheet.
struct AnimClip {
    const char* name = nullptr;  // "idle", "attack", ...; nullptr = unused slot
    int row = 0;                 // sheet row this clip plays from
    int frames = 0;              // columns 0..frames-1 of that row
    int holdBeats = 1;           // heartbeats (kHeartbeatMs each) each frame holds

    int frameAt(int beat) const {
        if (frames <= 0) return 0;
        const int hold = holdBeats > 0 ? holdBeats : 1;
        return (beat / hold) % frames;
    }
};

struct CreatureDef {
    const char* id;          // stable id, e.g. "paypup"
    const char* displayName; // e.g. "Paypup"
    Stage stage;
    const char* spriteName;  // asset id resolved via AssetSource, e.g. "SPR_PET_PAYPUP"
    // The LINEAR successor. A branch node leaves it null and names two below.
    const char* evolvesToId = nullptr;
    // With BOTH set, the care budget at evolution picks: 0-2 mistakes Good, 3-4 Bad (5/5 is a
    // Critical System Failure and never gets here).
    const char* evolvesToGoodId = nullptr;  // care 0-2: durable Good successor
    const char* evolvesToBadId = nullptr;   // care 3-4: glass-cannon Bad successor
    // A branch's lean in a fight (creatureBranch). 100 is neutral.
    int powerMultPct = 100;   // attack-power lean in combat
    int fragMultPct = 100;    // loss-Frag multiplier (hook)
    // Its family (CreatureLine::id), which gates the line moves it can learn. nullptr is a bare
    // enemy frame, and can still learn generic ones.
    const char* line = nullptr;
    // `hint` is the one-line snarky read on STAT and the 'Pedia, `context` the real infosec behind
    // the pun. tools/gen_pedia_data.py reads both off the row.
    const char* hint = nullptr;
    const char* context = nullptr;
    // What each move slot takes, fixed for the raise as it first unlocks (Pet::settleSlots):
    // whichever creature the pet is at that moment decides, so the two Daemon branches can differ.
    // The layout: Process leans Attack, Script adds a Defend at slot 2, and slot 3 mirrors the
    // branch: Good defends, Bad attacks. Quick Jab ignores this and fills any empty slot.
    MoveKind slotKinds[kMaxMoveSlots] = {MoveKind::Attack, MoveKind::Attack,
                                         MoveKind::Attack, MoveKind::Attack};
    // A kTrojanDivertPct chance, on whichever evolution this creature has, of becoming this Trojan
    // instead: the pet keeps its colour and trades its line's moves for the Trojan kit.
    const char* evolvesToTrojanId = nullptr;
    // The Bad-care half of a divert that replaces a care branch, so the pet keeps the outcome its
    // raise earned. Null makes the divert unconditional.
    const char* evolvesToTrojanBadId = nullptr;
    // EVERY row states it. It changes WITHIN a line: a Tadpoll swims, the Croaken it becomes does
    // not.
    Locomotion locomotion = Locomotion::Walk;
    // Found by name, never by place. A creature that declares none breathes and blinks on row 0
    // (sprite.h's idleFrame). Sheet layout: CREATURE_CONTENT_STANDARD.md.
    AnimClip clips[kMaxAnimClips] = {};
    // The achievement that puts this row in its line's random hatch pool, or nullptr for always.
    // Only a Process row is ever drawn for.
    const char* gatedBy = nullptr;

    const AnimClip* clip(const char* clipName) const {
        for (const AnimClip& c : clips)
            if (c.name && std::strcmp(c.name, clipName) == 0) return &c;
        return nullptr;
    }
};

// A combat passive, carried by a LINE and never by a creature. The turn engine tests for the bit
// and never for a line's name.
enum class LinePassive : uint8_t {
    RansomNote   = 1 << 0,  // a stage-scaled roll arms a lock (Combat::ransomArmRolls)
    Replication  = 1 << 1,  // replica spawning + Shared Resources (Combat::syncWormSpeed)
    Backdoor     = 1 << 2,  // sprung traps turn an attack on its maker (Combat::backfire)
    Lure         = 1 << 3,  // every landed attack siphons a little Power (Combat::payCaster)
};

using LinePassives = uint8_t;
template <class... Ps>
constexpr LinePassives linePassives(Ps... ps) {
    return static_cast<LinePassives>((0 | ... | static_cast<uint8_t>(ps)));
}
constexpr bool hasLinePassive(LinePassives set, LinePassive p) {
    return (set & static_cast<uint8_t>(p)) != 0;
}

// What a family does with itself while it rests.
enum class RestingTrick : uint8_t {
    None,
    Disguise,   // turns into a prop on the shelf (core/model/idle_disguise.h)
    Harvest,    // pulls in streams of data and holds it encrypted (core/model/idle_harvest.h)
    Skim,       // chases scraps of identity and sets bait between (idle_feeding.h, idle_lure.h)
    Shapeshift, // fades out, or wipes into another family's creature (idle_vanish.h, idle_mimic.h)
};

// One evolution family, defined together in creatures/<id>/line.h and listed once in
// creature_lines.h.
struct CreatureLine {
    const char* id;           // matches CreatureDef::line on every row it holds
    const CreatureDef* rows;
    int count;
    LinePassives passives = 0;
    // Earned the first time a pet arrives on this line (Game::completeEvolution).
    const char* raisedAchievement = nullptr;
    // Does this family repaint itself in another line's colours? For a caller with no fight to read
    // it off, like the CHROMATOPHORE cabinet choosing its subject.
    bool wearsBorrowedColours = false;
    RestingTrick restingTrick = RestingTrick::None;
    // Its fighting trick, for the LOADOUT page: the passive is not a move or a mod, so no row of
    // either says it.
    const char* traitName = nullptr;
    const char* traitText = nullptr;
};

// Which minigame an egg line hatches through (Game::startHatchGame).
enum class HatchGame : uint8_t {
    Decrypt,    // DISK DECRYPTION: a five-colour code board
    Clutch,     // Clutch Pick: the egg among decoys, found by halving
    Isolation,  // Isolation Protocol: a worm loose in a buffer, eating the clock
    Chroma,     // CHROMATOPHORE: one colour per button, against a sweep
};

struct EggLineDef {
    const char* id;            // e.g. "ransomware"
    const char* displayName;   // e.g. "Ransomware"
    const char* eggCreatureId; // the Boot-Sector creature, e.g. "cryptoshell"
    HatchGame hatchGame = HatchGame::Decrypt;
    // The achievement that earns this line, or nullptr for one that is given. Line-select hides a
    // gated line until then.
    const char* gatedBy = nullptr;
};

// Which side of the care branch a DAEMON row was authored as, read off the multiplier pair it
// already carries: a row cannot claim one branch and be priced as the other.
enum class CreatureBranch { None, Good, Bad };
inline CreatureBranch creatureBranch(const CreatureDef& d) {
    if (d.stage != Stage::Daemon) return CreatureBranch::None;
    if (d.powerMultPct == kBranchGoodPowerPct && d.fragMultPct == kBranchGoodFragPct)
        return CreatureBranch::Good;
    if (d.powerMultPct == kBranchBadPowerPct && d.fragMultPct == kBranchBadFragPct)
        return CreatureBranch::Bad;
    return CreatureBranch::None;
}

// Percent of the stage body (kMaxHealthByStage).
inline int creatureHealthMultPct(const CreatureDef& d) {
    switch (creatureBranch(d)) {
        case CreatureBranch::Good: return kBranchGoodHealthPct;
        case CreatureBranch::Bad:  return kBranchBadHealthPct;
        case CreatureBranch::None: break;
    }
    return 100;
}

// The durable branch pays part of its survival in armour, so shred and pierce have something to
// argue with.
inline int creatureBranchDefense(const CreatureDef& d) {
    return creatureBranch(d) == CreatureBranch::Good ? kBranchGoodDefense : 0;
}

}  // namespace mal
