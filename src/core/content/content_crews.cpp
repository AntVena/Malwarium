// content_crews.cpp: the crew table. One row per enlistable crew; see
// content_crews.h for the field schema and how a new Exploit kind is added.

#include "core/content/content_crews.h"

#include <cstdio>
#include <cstring>

#include "core/is_index.h"
namespace mal {

const CrewDef kCrews[] = {
    {"deniers_of_service", "DENIERS OF SERVICE", "cannot touch: permission denied",
     CrewTeam::Blue,
     {"DENIAL OF SERVICE", CrewExploitKind::NegateNextHits, 3,
      "The next {mag} attacks on you are refused outright - the damage, and the stun "
      "or rot riding on it."}},
    {"shell_smashers", "SHELL SMASHERS", "overkill? more like over-skilled",
     CrewTeam::Red,
     {"ESCALATION", CrewExploitKind::PowerByDamageDealt, 3,
      "Your next {mag} landed hits each bank their own damage as Power for the rest "
      "of the fight. Every one pays for the next."}},
    {"injection_protection", "INJECTION PROTECTION", "know thyself",
     CrewTeam::Blue,
     {"NET NEUTRALITY", CrewExploitKind::ResetStatsAndFloor, 0,
      "Snaps your Power, speed and defence back to what you walked in with - and "
      "nothing may lower them again. Cuts both ways."}},
    {"syntax_errorist", "SYNTAX ERRORIST",
     "sso stands for 'send it straight over', right?",
     CrewTeam::Red,
     {"MALBEAST IN THE MIDDLE", CrewExploitKind::MirrorEnemyBuffs, 0,
      "Every brace, shield and stack the malbeast puts on itself is copied onto you "
      "as it lands, for the rest of the fight."}},
    {"last_responders", "THE LAST RESPONDERS", "fail to plan; plan to fail",
     CrewTeam::Blue,
     {"BACKUP PLAN B", CrewExploitKind::DeathSaveRally, 3,
      "For {mag} of the malbeast's turns, a killing blow instead leaves you on half "
      "Health and pays the overkill back as Power."}},
    {"hot_spares", "HOT SPARES", "we brought two",
     CrewTeam::Blue,
     {"FAILOVER", CrewExploitKind::SpareFailover, 2,
      "Your next {mag} casts each resolve a second time, on the spot - traps, copies "
      "and re-rolls included."}},
    {"shakedown_artists", "SHAKEDOWN ARTISTS", "nice uptime you've got there",
     CrewTeam::Red,
     {"PROTECTION RACKET", CrewExploitKind::LeechOnHit, 3,
      "For {mag} of your turns, every hit you land takes a cut of its own damage back "
      "as Health."}},
};
const int kCrewCount = static_cast<int>(sizeof(kCrews) / sizeof(kCrews[0]));

const char* crewTeamName(CrewTeam team) {
    return team == CrewTeam::Red ? "RED" : "BLUE";
}

const char* crewTeamDoctrine(CrewTeam team) {
    return team == CrewTeam::Red ? "OPERATORS" : "GUARDIANS";
}

int crewTeamCount(CrewTeam team) {
    int n = 0;
    for (int i = 0; i < kCrewCount; ++i)
        if (kCrews[i].team == team) ++n;
    return n;
}

int crewByTeam(CrewTeam team, int nth) {
    for (int i = 0; i < kCrewCount; ++i)
        if (kCrews[i].team == team && nth-- == 0) return i;
    return -1;
}

const char* crewExploitTag(CrewExploitKind kind) {
    switch (kind) {
        case CrewExploitKind::NegateNextHits:     return "NEGATE";
        case CrewExploitKind::PowerByDamageDealt: return "ESCALATE";
        case CrewExploitKind::ResetStatsAndFloor: return "STAT LOCK";
        // Not "MIRROR", which is the RAID Mirror's on the same screen (Combatant::mirrorFired).
        case CrewExploitKind::MirrorEnemyBuffs:   return "BUFF COPY";
        case CrewExploitKind::DeathSaveRally:     return "RALLY";
        case CrewExploitKind::LeechOnHit:         return "RAKE";
        case CrewExploitKind::SpareFailover:      return "SPARE";
        case CrewExploitKind::None:               break;
    }
    return "";
}

bool crewExploitIsSticky(CrewExploitKind kind) {
    switch (kind) {
        case CrewExploitKind::ResetStatsAndFloor:
        case CrewExploitKind::MirrorEnemyBuffs:
            return true;
        case CrewExploitKind::NegateNextHits:
        case CrewExploitKind::PowerByDamageDealt:
        case CrewExploitKind::DeathSaveRally:
        case CrewExploitKind::LeechOnHit:
        case CrewExploitKind::SpareFailover:
        case CrewExploitKind::None:
            break;
    }
    return false;
}

void crewExploitLabel(char* out, int cap, CrewExploitKind kind, int count) {
    const char* tag = crewExploitTag(kind);
    if (count > 0) std::snprintf(out, static_cast<size_t>(cap), "%s x%d", tag, count);
    else           std::snprintf(out, static_cast<size_t>(cap), "%s", tag);
}

const CrewDef* crew(int index) {
    return isIndex(index, kCrewCount) ? &kCrews[index] : nullptr;
}

int crewIndexById(const char* id) {
    for (int i = 0; i < kCrewCount; ++i)
        if (std::strcmp(kCrews[i].id, id) == 0) return i;
    return -1;
}

}  // namespace mal
