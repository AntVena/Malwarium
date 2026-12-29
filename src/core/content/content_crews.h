// content_crews.h: the crews an operator can enlist in, which outlast any one pet. Enlisting needs
// a HOME NETWORK (Game::joinCrew), so a member is always somebody's defender.
// Each has a signature Exploit, offered in the A+C picker. A new ability is one CrewExploitKind,
// its case in Combat::armCrewExploit and its tag; it meters out of the shared CrewExploitState and
// never branches on a crew.
// Rows are addressed by index and saved by `id`, so they may be reordered or inserted freely.
#pragma once

#include <cstdint>

namespace mal {

// Blue defends and Red attacks. Told apart by word and glyph, never by colour alone.
enum class CrewTeam : uint8_t { Blue, Red };

// The short NAME ("RED"), and the DOCTRINE its own screen leads with ("OPERATORS").
const char* crewTeamName(CrewTeam team);
const char* crewTeamDoctrine(CrewTeam team);

// How many crews are on a side, and the kCrews index of its `nth` (-1 past the end). A filter, so
// the table needs no grouping.
int crewTeamCount(CrewTeam team);
int crewByTeam(CrewTeam team, int nth);

// What an Exploit does (Combat::armCrewExploit). Each kind spends itself by CHARGE, on events, or
// by TURN; or it is STICKY and holds for the rest of the fight.
enum class CrewExploitKind : uint8_t {
    None,
    // CHARGE: negates the next `magnitude` attacks outright, riders and all.
    NegateNextHits,
    // CHARGE: each of the next `magnitude` LANDED attacks banks its own damage as Power. Uncapped,
    // and compounding.
    PowerByDamageDealt,
    // STICKY: the stat LEANS (power, speed, DEF) go back to where the fight began, and cannot be
    // lowered past it again.
    ResetStatsAndFloor,
    // STICKY: every self-buff the ENEMY casts is copied onto you.
    MirrorEnemyBuffs,
    // TURN, and one-shot: a blow that would put the pet under 0 leaves it at half of max Health,
    // and pays the overkill back as Power by the turns left.
    DeathSaveRally,
    // TURN: every attack LANDED takes kCrewRakePct of its damage back as Health. Counted on the
    // holder's own turns, landed or not.
    LeechOnHit,
    // CHARGE: each of the next `magnitude` casts resolves twice. The cast and not the turn, so
    // turn-start ticks happen once. A line passive fires on a cast, so it arms a second trap or
    // rolls a second replica too.
    SpareFailover,
};

// The kind's and not a crew's: every rake takes the same cut.
constexpr int kCrewRakePct = 40;

// The word every surface shows for a kind.
const char* crewExploitTag(CrewExploitKind kind);

// Fires once and then HOLDS, so there is no count to print.
bool crewExploitIsSticky(CrewExploitKind kind);

// "<TAG> xN", or a bare "<TAG>" at 0. Every surface words an Exploit through this.
void crewExploitLabel(char* out, int cap, CrewExploitKind kind, int count);

// Whose Health a fighter with nobody at the buttons watches before it fires its Exploit.
enum class ExploitWatch : uint8_t { Own, Either };

// When it fires: once a watched Health bar is down to this %. At 100 it opens with it.
struct ExploitCue {
    int atHealthPct = 100;
    ExploitWatch watch = ExploitWatch::Own;
    bool operator==(const ExploitCue& o) const {
        return atHealthPct == o.atHealthPct && watch == o.watch;
    }
};

struct CrewExploitDef {
    const char* name;           // picker row label ("DENIAL OF SERVICE")
    CrewExploitKind kind;
    int magnitude;
    // For the CREW page: a TEMPLATE over this row (effect_text.h). Write `{mag}`, never the digit.
    const char* desc;
};

struct CrewDef {
    const char* id;             // stable save id ("deniers_of_service")
    const char* displayName;    // CREW list heading
    const char* tagline;        // the crew's motto, shown under the name
    CrewTeam team;
    CrewExploitDef exploit;
};

extern const CrewDef kCrews[];
extern const int kCrewCount;

// Or nullptr out of range, so -1 is "no crew".
const CrewDef* crew(int index);

// -1 for an unknown id: a crew that is gone loads as no crew, not a wrong one.
int crewIndexById(const char* id);

}  // namespace mal
