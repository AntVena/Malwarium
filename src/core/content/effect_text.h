// effect_text.h: a content row's description, rendered from that row's own numbers, so retuning a
// magnitude retunes the sentence.
// The `effect` string is a TEMPLATE over its own row:
//
//     {"tripwire", "Tripwire", "THORNS",
//      "Below {mag2}% Health, reflects {mag} damage to any attacker.", ...
//
// `{|token|}` is the absolute value, for prose that carries the sign itself. specRows() needs no
// authoring: it derives the row's effects as label and value, so a magnitude reaches the player
// even when the prose leaves it out.
//
// Adding a token: the per-type table in effect_text.cpp, and for an item a name in
// itemEffectToken(). The gate fails on a token that does not exist.
#pragma once

#include "core/content/content_achievements.h"
#include "core/content/content_crews.h"
#include "core/content/defs.h"

namespace mal {

// `buf` is the AUTHORING CAP: prose past it is lost, so the gate fails on a row that reaches it.
struct EffectText {
    static constexpr int kMaxProse = 191;   // sizeof(buf) - 1
    char buf[kMaxProse + 1] = {0};
    const char* c_str() const { return buf; }
    bool empty() const { return buf[0] == '\0'; }
    bool atCap() const { return buf[kMaxProse - 1] != '\0'; }
};

// Every {token} replaced by the row's own value.
EffectText effectText(const ItemDef& d);
EffectText effectText(const ModDef& d);
EffectText effectText(const MoveDef& d);
// One token, `{mag}`.
EffectText effectText(const CrewExploitDef& d);
// `effectiveGoal` is what the row is held to: a kGoalAll row's is the size of its set, which only
// the app layer knows (app/achievement_goals.h).
EffectText effectText(const AchievementDef& d, int effectiveGoal);

// One line of the readout. An empty `value` is a FLAG, a behaviour with no magnitude.
// Keep labels terse: label and value have to clear about 17 characters to share a line.
struct SpecRow {
    char label[24] = {0};   // fits the widest flag ("SURVIVES 1 FATAL HIT")
    // A rig row's deepest pair ("+1020% -> +1024%").
    char value[24] = {0};
    bool flag() const { return value[0] == '\0'; }
};

// The widest row in the tables has 5.
struct SpecRows {
    SpecRow rows[12];
    int count = 0;
};

// Every magnitude the row hands the engine, in display order.
SpecRows specRows(const ItemDef& d);
SpecRows specRows(const ModDef& d);
SpecRows specRows(const MoveDef& d);

// Public because a Rig Shop row builds its readout this way too (app/rig_upgrade.h's rigSpec). Past
// capacity is ignored.
struct SpecBuilder {
    SpecRows out;
    void add(const char* label, const char* fmt, ...)
        __attribute__((format(printf, 3, 4)));
    void flag(const char* label);

private:
    SpecRow* next(const char* label);   // a fresh row carrying `label`; null once full
};

// `next` against `now`, for a swap. A changed value reads "NOW -> NEXT", with "-" for the side that
// has none, and a flag carries NEW or LOST. Matching rows are kept. Repeated labels ("UP TO") pair
// up in order.
SpecRows specRowsVersus(const SpecRows& now, const SpecRows& next);

// specRows() joined with " / ". Empty for a row with nothing to report.
EffectText statLine(const ItemDef& d);
EffectText statLine(const ModDef& d);
EffectText statLine(const MoveDef& d);

// Kind::Hunger -> "hunger". Null for Kind::None.
const char* itemEffectToken(ItemEffect::Kind k);

}  // namespace mal
