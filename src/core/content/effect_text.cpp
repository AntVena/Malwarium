#include "core/content/effect_text.h"

#include "core/content/areas/endless_zone.h"
#include "core/content/content_themes.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace mal {
namespace {

// A value, named as it is between the braces. `text` is for a blank that is a word and not a
// number.
struct Token {
    const char* name;
    int value;
    const char* text = nullptr;
};

// Writes until the text is full, and drops the rest.
class TextWriter {
public:
    void put(const char* s, std::size_t n) {
        while (n-- && at_ + 1 < sizeof(text_.buf)) text_.buf[at_++] = *s++;
    }
    void put(const char* s) { put(s, std::strlen(s)); }
    const EffectText& text() const { return text_; }

private:
    EffectText text_;
    std::size_t at_ = 0;
};

const Token* findToken(const char* name, std::size_t len, const Token* toks, int nToks) {
    for (int i = 0; i < nToks; ++i)
        if (std::strlen(toks[i].name) == len && std::strncmp(toks[i].name, name, len) == 0)
            return &toks[i];
    return nullptr;
}

// Every `{token}`, or `{|token|}` for its size without the sign. An unknown one is left in with its
// braces, where the gate finds it, so renaming a field cannot quietly lose a number.
EffectText expand(const char* tmpl, const Token* toks, int nToks) {
    TextWriter out;
    const char* p = tmpl ? tmpl : "";
    while (const char* open = std::strchr(p, '{')) {
        const char* close = std::strchr(open, '}');
        if (!close) break;
        out.put(p, static_cast<std::size_t>(open - p));
        p = close + 1;

        const char* name = open + 1;
        std::size_t len = static_cast<std::size_t>(close - name);
        const bool abs = len >= 2 && name[0] == '|' && name[len - 1] == '|';
        if (abs) {
            ++name;
            len -= 2;
        }
        const Token* hit = findToken(name, len, toks, nToks);
        if (!hit) {
            out.put(open, static_cast<std::size_t>(p - open));
        } else if (hit->text) {
            out.put(hit->text);
        } else {
            char n[16];
            std::snprintf(n, sizeof(n), "%d", abs ? std::abs(hit->value) : hit->value);
            out.put(n);
        }
    }
    out.put(p);
    return out.text();
}

template <int N>
EffectText expand(const char* tmpl, const Token (&toks)[N]) {
    return expand(tmpl, toks, N);
}

}  // namespace

void SpecBuilder::add(const char* label, const char* fmt, ...) {
    SpecRow* r = next(label);
    if (!r) return;
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(r->value, sizeof(r->value), fmt, ap);
    va_end(ap);
}

void SpecBuilder::flag(const char* label) { next(label); }

SpecRow* SpecBuilder::next(const char* label) {
    if (out.count >= static_cast<int>(sizeof(out.rows) / sizeof(out.rows[0]))) return nullptr;
    SpecRow& r = out.rows[out.count++];
    std::snprintf(r.label, sizeof(r.label), "%s", label);
    return &r;
}

namespace {

EffectText joinSpec(const SpecRows& s) {
    TextWriter out;
    for (int i = 0; i < s.count; ++i) {
        if (i) out.put(" / ");
        out.put(s.rows[i].label);
        if (!s.rows[i].flag()) {
            out.put(" ");
            out.put(s.rows[i].value);
        }
    }
    return out.text();
}

}  // namespace

const char* itemEffectToken(ItemEffect::Kind k) {
    switch (k) {
        // A token names a number, and these have none.
        case ItemEffect::Kind::None:
        case ItemEffect::Kind::ClearReplicationGhost:
        case ItemEffect::Kind::ForceEvolveBranchGood:
        case ItemEffect::Kind::ForceEvolveBranchBad:
        case ItemEffect::Kind::ArmEvolveHold:
        case ItemEffect::Kind::ClearUsbPort: return nullptr;
        case ItemEffect::Kind::Hunger: return "hunger";
        case ItemEffect::Kind::HungerStacking: return "hungerStack";
        case ItemEffect::Kind::Happy: return "happy";
        case ItemEffect::Kind::HappyToward50: return "happy50";
        case ItemEffect::Kind::Frag: return "frag";
        case ItemEffect::Kind::RemoveCareMistakeOnce: return "mistakes";
        case ItemEffect::Kind::ClearMistakeShieldOnce: return "shields";
        case ItemEffect::Kind::ForceTrojanDivert: return "divert";
        // One factor for both halves of the trade, time and XP.
        case ItemEffect::Kind::ArmEvolveSoak:
        case ItemEffect::Kind::ArmEvolveSoakLate: return "soak";
        case ItemEffect::Kind::ArmCombatShieldBuff: return "shieldMins";
        case ItemEffect::Kind::ArmDepthMultiplier: return "depthStep";
        case ItemEffect::Kind::SetStartDepth: return "depth";
        case ItemEffect::Kind::SetStartDepthToBest: return "bestDepth";
        case ItemEffect::Kind::BandwidthRegenBonusMin: return "regenMins";
        case ItemEffect::Kind::Bandwidth: return "bandwidth";
        case ItemEffect::Kind::StatPointPower: return "power";
        case ItemEffect::Kind::StatPointDefense: return "defense";
        case ItemEffect::Kind::StatPointSpeed: return "speed";
        case ItemEffect::Kind::StatPointHealth: return "maxhp";
        case ItemEffect::Kind::XpRateBonusPct: return "xpRate";
        case ItemEffect::Kind::CutIncubationMin: return "eggCutMins";
        case ItemEffect::Kind::StartDepthPayPct:
        case ItemEffect::Kind::DepthStepPayPct: return "diveBonus";
    }
    return nullptr;
}

EffectText effectText(const ItemDef& d) {
    Token toks[kMaxItemEffects];
    int n = 0;
    for (const ItemEffect& e : d.effects)
        if (const char* name = itemEffectToken(e.kind)) toks[n++] = {name, e.magnitude};
    return expand(d.effect, toks, n);
}

EffectText effectText(const ModDef& d) {
    const Token toks[] = {
        {"mag", d.magnitude},
        {"mag2", d.magnitude2},
        {"bonus", d.affinityBonus},
        {"magBonus", d.magnitude + d.affinityBonus},  // the with-affinity total
        {"lineMag", d.lineMagnitude},
        {"lineMag2", d.lineMagnitude2},
        {"tier", d.powerTier},
    };
    return expand(d.effect, toks);
}

EffectText effectText(const MoveDef& d) {
    const Token toks[] = {
        {"power", d.power},
        {"turns", d.channelTurns},
        {"refund", d.speedRefundPct},
        {"stackPower", d.stackPowerPct},
        {"stackPowerCap", d.stackPowerCap},
        {"hardenCap", d.hardenCap},
        {"pierce", d.armorPiercePct},
        {"cash", d.ransomCashPct},
        {"raise", d.ransomRaisePct},
        {"harden", d.hardenOnHit},
        {"strip", d.tearDownPct},
        {"lock", d.lockTurns},
        {"scramble", d.scrambleTurns},
        {"dot", d.dotDamage ? d.dotDamage : d.bubbleDot},
        {"dotTurns", d.dotTurns ? d.dotTurns : d.bubbleDotTurns},
        {"stealPower", d.stealPowerPct},
        {"stealDef", d.stealDefensePct},
        {"stealMaxHp", d.stealMaxHpPct},
        {"trust", d.trustGain},
        {"mend", d.bubbleMendPct},
        {"thicker", d.bubbleThickPct},
        {"reflect", d.trapReflectPct},
        {"stripDef", d.stripDefense},
        {"perMark", d.stripPerMark},
        {"marks", d.trapMarks},
        {"replicaPower", d.replicaPowerPct},
        {"replicaHealth", d.replicaHealthPct},
        {"clog", d.replicaClogPct},
        {"perCopy", d.powerPerCopy ? d.powerPerCopy : d.dotPerCopy},
        {"copyMend", d.copyMendPct},
    };
    return expand(d.effect, toks);
}

EffectText effectText(const CrewExploitDef& d) {
    const Token toks[] = {{"mag", d.magnitude}};
    return expand(d.desc, toks);
}

EffectText effectText(const AchievementDef& d, int effectiveGoal) {
    // {n} is the goal as it stands, which for a kGoalAll row grows with the game.
    const Token toks[] = {
        {"n", effectiveGoal},
        {"p", d.param},
        {"key", 0, d.key ? d.key : ""},
    };
    return expand(d.trigger, toks);
}

namespace {

// In the verb of the zone it arms: "DIVE FROM", "CRAWL FROM".
struct GearLabel { char buf[sizeof(SpecRow::label)]; };
GearLabel gearLabel(const ItemEffect& e, const char* what) {
    GearLabel l;
    std::snprintf(l.buf, sizeof(l.buf), "%s %s", kEndlessZones[e.zone]->gear.verb, what);
    return l;
}

void addEffectRows(SpecBuilder& s, const ItemEffect& e) {
    switch (e.kind) {
        case ItemEffect::Kind::None: break;
        // STAT's name for the Hunger gauge.
        case ItemEffect::Kind::Hunger: s.add("FED", "%+d", e.magnitude); break;
        // Only the first bite scores the plain number.
        case ItemEffect::Kind::HungerStacking:
            s.add("FED", "%+d EA", e.magnitude);
            break;
        case ItemEffect::Kind::Happy: s.add("HAPPY", "%+d", e.magnitude); break;
        case ItemEffect::Kind::HappyToward50:
            s.add("HAPPY>50", "%d", e.magnitude);
            break;
        case ItemEffect::Kind::Frag: s.add("FRAG", "%+d", e.magnitude); break;
        case ItemEffect::Kind::RemoveCareMistakeOnce:
            s.add("MISTAKE", "-%d", e.magnitude);
            break;
        case ItemEffect::Kind::ClearMistakeShieldOnce:
            s.flag("MISTAKE SHIELD");
            break;
        case ItemEffect::Kind::ForceTrojanDivert: s.flag("NEXT EVOLVE: TROJAN"); break;
        case ItemEffect::Kind::ForceEvolveBranchGood: s.flag("FORCE GOOD BRANCH"); break;
        case ItemEffect::Kind::ForceEvolveBranchBad: s.flag("FORCE BAD BRANCH"); break;
        // The late one runs a Script's clock at double the factor (Pet::stageDwellMs).
        case ItemEffect::Kind::ArmEvolveSoak:
            s.add("XP", "x%d", e.magnitude);
            s.add("EVOLVE TIME", "x%d", e.magnitude);
            s.flag("PROCESS ONLY");
            break;
        case ItemEffect::Kind::ArmEvolveSoakLate:
            s.add("XP", "x%d", e.magnitude);
            s.add("EVOLVE TIME", "x%d", e.magnitude);
            s.add("ON A SCRIPT", "x%d", e.magnitude * 2);
            s.flag("PROCESS OR SCRIPT");
            break;
        case ItemEffect::Kind::ArmEvolveHold: s.flag("STOPS EVOLVING"); break;
        case ItemEffect::Kind::ClearUsbPort: s.flag("REMOVES ARMED USB"); break;
        case ItemEffect::Kind::ArmCombatShieldBuff:
            s.add("DEATH SAVE", "%dMIN", e.magnitude);
            break;
        case ItemEffect::Kind::ArmDepthMultiplier:
            s.add(gearLabel(e, "STEP").buf, "x%d", e.magnitude);
            break;
        case ItemEffect::Kind::SetStartDepth:
            s.add(gearLabel(e, "FROM").buf, "%d", e.magnitude);
            break;
        case ItemEffect::Kind::SetStartDepthToBest:
            s.flag(gearLabel(e, "FROM BEST").buf);
            break;
        case ItemEffect::Kind::BandwidthRegenBonusMin:
            s.add("BW REGEN", "-%dMIN", e.magnitude);
            break;
        case ItemEffect::Kind::Bandwidth:
            s.add("BANDWIDTH", "%+d", e.magnitude);
            break;
        // That it is for life is left to the prose. Said here it would take a whole line of the
        // grid, which an Epic dish has no room for.
        case ItemEffect::Kind::StatPointPower:
        case ItemEffect::Kind::StatPointDefense:
        case ItemEffect::Kind::StatPointSpeed:
        case ItemEffect::Kind::StatPointHealth:
            s.add(levelStatWord(statPointEffectIndex(e.kind)), "%+d", e.magnitude);
            break;
        case ItemEffect::Kind::XpRateBonusPct:
            s.add("XP RATE", "%+d%%", e.magnitude);
            break;
        case ItemEffect::Kind::ClearReplicationGhost:
            s.flag("GHOST CURE");
            break;
        case ItemEffect::Kind::CutIncubationMin:
            s.add("INCUBATION", "-%dMIN", e.magnitude);
            break;
        case ItemEffect::Kind::StartDepthPayPct:
        case ItemEffect::Kind::DepthStepPayPct:
            s.add(gearLabel(e, "PAY").buf, "%+d%%", e.magnitude);
            break;
    }
}

// What an item is FOR when it does nothing to the pet itself.
void addHandOffRows(SpecBuilder& s, const ItemDef& d) {
    if (d.context == ItemDef::Context::LockoutOnly) s.flag("PAYS A LOCKOUT");
    switch (d.walkWarp) {
        case ItemDef::WalkWarp::None: break;
        case ItemDef::WalkWarp::Shop: s.flag("WALK: SHOP SHORTCUT"); break;
        case ItemDef::WalkWarp::SafeRest: s.flag("WALK: REST & RESTORE"); break;
    }
    switch (d.use) {
        case ItemDef::Use::Consume:
        case ItemDef::Use::DecryptEgg: break;
        case ItemDef::Use::OpenContainer:
            s.flag("OPEN IN VAULT");
            if (d.cache.draws > 1) s.add("REWARDS", "%d", d.cache.draws);
            if (d.cache.modChancePct > 0) s.add("MOD CHANCE", "%d%%", d.cache.modChancePct);
            break;
        case ItemDef::Use::Rollback: s.flag("RE-ROLL A STAT POINT"); break;
        case ItemDef::Use::Repartition: s.flag("MOVE A STAT POINT"); break;
        case ItemDef::Use::PlayCryptogram: s.flag("CRACK A QUOTE IN VAULT"); break;
        case ItemDef::Use::GuaranteeDefrag: s.flag("MAINT: SURE DEFRAG"); break;
    }
    if (const ThemeDef* t = themeForChip(d.id)) s.add("THEME", "%s", t->name);
}

}  // namespace

SpecRows specRows(const ItemDef& d) {
    SpecBuilder s;
    for (const ItemEffect& e : d.effects) addEffectRows(s, e);
    if (d.combatHeal) s.add("HEAL", "%d", d.combatHeal);
    if (d.preEncounterXp) {
        s.flag("SKIPS NEXT WILD FIGHT");
        s.add("XP", "%d", d.preEncounterXp);
    }
    addHandOffRows(s, d);
    return s.out;
}

static void addModRows(SpecBuilder& s, ModEffect kind, int mag, int mag2) {
    switch (kind) {
        case ModEffect::None: break;
        case ModEffect::PowerPct: s.add("POWER", "%+d%%", mag); break;
        case ModEffect::Defense: s.add("DEF", "%+d", mag); break;
        case ModEffect::MaxHealth:
            s.add("MAX HP", "%+d", mag);
            if (mag2) s.add("SPEED", "-%d", mag2);
            break;
        case ModEffect::Speed:
            s.add("SPEED", "%+d", mag);
            if (mag2) s.add("POWER", "-%d%%", mag2);
            break;
        case ModEffect::PostBattleBits: s.add("WIN BITS", "%+d", mag); break;
        case ModEffect::RaidMirror: s.flag("SURVIVES 1 FATAL HIT"); break;
        case ModEffect::FatigueFragCut:
            s.add("FATIGUE FRAG", "-%d%%", mag);
            break;
        case ModEffect::Thorns: s.add("THORNS", "%d", mag); break;
        case ModEffect::DeathBlast: s.add("ON KO", "%d", mag); break;
        case ModEffect::MaxHitCapPct: s.add("HIT CAP", "%d%%HP", mag); break;
        case ModEffect::LoadBalance:
            s.add("SPLIT OVER", "%d%%HP", mag);
            s.add("DEFER", "%d%%", mag2);
            break;
        case ModEffect::WatchdogClamp:
            s.add("FREEZE CAP", "%dTURN", mag);
            break;
        case ModEffect::FaradayCut: s.add("DOT", "-%d%%", mag); break;
        case ModEffect::ScrambleWard: s.flag("NO SCRAMBLE"); break;
        case ModEffect::RivalModPowerPct: s.add("POWER/RIVAL MOD", "%+d%%", mag); break;
        case ModEffect::StealGuardPct: s.add("STEALS", "-%d%%", mag); break;
        case ModEffect::PassiveJam: s.add("JAM", "%dTURN", mag); break;
        case ModEffect::CopyRivalMods: s.flag("COPIES RIVAL MODS"); break;
        case ModEffect::RegenPerTurn: s.add("REGEN", "%+d/TURN", mag); break;
        case ModEffect::ArmorPiercePct: s.add("PIERCE", "%d%%", mag); break;
        case ModEffect::FirstStrikeRankMult: s.flag("1ST HIT x ATK RANK"); break;
        case ModEffect::AttackCountPowerPct:
            s.add("POWER/ATK", "%+d%%", mag);
            break;
        case ModEffect::DefendCountDefense:
            s.add("DEF/DEFEND", "%+d", mag);
            break;
        case ModEffect::FirstHitCutPct:
            s.add("1ST HIT CUT", "%d%%", mag);
            break;
        case ModEffect::LowHealthPowerPct:
            s.add("BELOW", "%d%%HP", mag);
            s.add("POWER", "%+d%%", mag2);
            break;
        case ModEffect::GambleBattlePowerPct:
            s.add("CHANCE", "%d%%", mag);
            s.add("POWER", "%+d%%", mag2);
            break;
        case ModEffect::ConditionalThorns:
            s.add("BELOW", "%d%%HP", mag2);
            s.add("THORNS", "%d", mag);
            break;
        case ModEffect::StealAmplifyPct:
            s.add("REEL", "%+d%%", mag);
            break;
        case ModEffect::BackdoorFoothold:
            s.add("MARKS", "%+d", mag);
            break;
        case ModEffect::ExtortionLedger:
            s.add("DEF", "%+d", mag);
            s.add("OWED POWER", "%+d%%", mag2);
            break;
        case ModEffect::ReplicaWorthPct:
            s.add("COPY WORTH", "%+d%%", mag);
            break;
        case ModEffect::PolymorphEffectPct:
            // Stat POINTS for each kind of effect, so no % sign.
            s.add("PER EFFECT", "%+d", mag);
            break;
        case ModEffect::OpeningTraps: s.add("TRAPS SET", "%+d", mag); break;
        case ModEffect::DeeperStrips: s.add("STRIPS DEF", "%+d", mag); break;
        case ModEffect::CopyThorns: s.flag("COPY THORNS"); break;
        case ModEffect::OpeningCopies: s.add("COPIES OUT", "%+d", mag); break;
        case ModEffect::MoreLockedTricks: s.add("LOCKS", "%+d", mag); break;
        case ModEffect::FirstHookTrust:
            s.add("1ST HOOK TRUST", "%+d", mag);
            if (mag2) s.add("1ST HOOK HP", "-%d%%", mag2);
            break;
        case ModEffect::RegrownTrust: s.add("REGROWN TRUST", "%+d", mag); break;
        case ModEffect::BubbleNoSpill:
            s.flag("BUBBLE: NO SPILL");
            if (mag2) s.add("REGROWS", "-%d TURN", mag2);
            break;
        case ModEffect::HandoverMaxHealthPct: s.add("HP PER TRUST", "-%d%%", mag); break;
        case ModEffect::OpeningLessons: s.add("LEARNED", "%+d", mag); break;
    }
}

SpecRows specRows(const ModDef& d) {
    SpecBuilder s;
    addModRows(s, d.effectKind, d.magnitude, d.magnitude2);
    if (d.affinityBonus) s.add("ON LINE", "%+d", d.affinityBonus);
    addModRows(s, d.lineEffect, d.lineMagnitude, d.lineMagnitude2);
    return s.out;
}

SpecRows specRows(const MoveDef& d) {
    SpecBuilder s;
    // A trap and a Phishing defend brace nothing, and lead with what they do.
    if (!d.trapArm && !moveWorksOnBubble(d)) s.add(moveKindTag(d.kind), "%d", d.power);
    if (moveIsPureRider(d)) s.flag("PASSES SHIELDS");
    if (d.channelTurns > 1) s.add("CHANNEL", "%d", d.channelTurns);
    if (d.speedRefundPct) s.add("TEMPO", "%d%%", d.speedRefundPct);
    // Not DOT: the ENEMY's action sets this one off (poolRow).
    if (d.armorPiercePct) s.add("PIERCE", "%d%%", d.armorPiercePct);
    if (d.stackPowerPct) {
        s.add("POWER", "%+d%%", d.stackPowerPct);
        s.add("UP TO", "%+d%%", d.stackPowerCap);
    }
    if (d.hardenOnHit) s.add("HARDENS", "%+d", d.hardenOnHit);
    if (d.hardenCap) s.add("HARDENS TO", "%+d", d.hardenCap);
    if (d.armsRansom) s.flag("ARMS RANSOM");
    if (d.ransomRaisePct) s.add("RANSOM", "%+d%%", d.ransomRaisePct);
    if (d.stretchesRansom) s.flag("RANSOM +1 TURN");
    if (d.ransomCashPct) s.add("COLLECTS", "%d%%", d.ransomCashPct);
    if (d.lockTurns) s.add("FREEZE", "%d", d.lockTurns);
    if (d.scrambleTurns) s.add("SCRAMBLE", "%d", d.scrambleTurns);
    if (d.tearDownPct) s.add("TEAR DOWN", "%d%%", d.tearDownPct);
    if (d.replays) s.flag("REPLAY");
    if (d.dotDamage) s.add("DOT", "%dx%d", d.dotDamage, d.dotTurns);
    // Early, and short, so that it shares a line with the row above.
    if (d.stealMaxHpPct) s.add("MAX HP", "%d%%", d.stealMaxHpPct);
    if (d.stealPowerPct) s.add("SIPHON PWR", "%d%%", d.stealPowerPct);
    if (d.reels) s.flag("X TRUST");
    if (d.trustGain) s.add("TRUST", "%+d", d.trustGain);
    if (d.doublesCon) s.flag("NEXT TAKE X2");
    if (d.bubbleMendPct) s.add("MENDS", "%d%%", d.bubbleMendPct);
    if (d.bubbleThickPct) s.add("THICKER", "%+d%%", d.bubbleThickPct);
    if (d.bubbleSooner) {
        s.flag("COVERS TRUST");
        s.add("SOONER", "%d", d.bubbleSooner);
    }
    if (d.bubbleDot) s.add("BUBBLE ROT", "%dx%d", d.bubbleDot, d.bubbleDotTurns);
    if (d.stealDefensePct) s.add("SIPHON DEF", "%d%%", d.stealDefensePct);
    if (d.trapArm) s.add("REFLECT", "%d%%", d.trapReflectPct);
    if (d.trapArm && d.trapMarks > 1) s.add("MARKS", "%d", d.trapMarks);
    if (d.stripDefense) s.add("STRIPS DEF", "%d", d.stripDefense);
    if (d.stripPerMark) s.add("PER MARK", "%+d", d.stripPerMark);
    if (d.sleeps) s.flag("SLEEPER");
    // Named for the sort it spawns, with only the number that sort uses. Both are shares of the
    // parent.
    if (d.replicaSpawn) {
        const bool defender = d.kind == MoveDef::Kind::Defend;
        s.flag(defender ? "SPAWN DEF" : "SPAWN ATK");
        if (defender) s.add("COPY HP", "%d%%", d.replicaHealthPct);
        else s.add("COPY PWR", "%d%%", d.replicaPowerPct);
    }
    if (d.replicaClogPct) s.add("COPY SLOWS", "%d%%", d.replicaClogPct);
    if (d.powerPerCopy) s.add("PER COPY", "%+d", d.powerPerCopy);
    if (d.dotPerCopy) s.add("DOT/COPY", "%+d", d.dotPerCopy);
    if (d.copyMendPct) s.add("COPY MEND", "%d%%", d.copyMendPct);
    if (d.copiesGuard) s.flag("COPIES GUARD");
    return s.out;
}

SpecRows specRowsVersus(const SpecRows& now, const SpecRows& next) {
    SpecBuilder s;
    bool used[sizeof(now.rows) / sizeof(now.rows[0])] = {};
    auto match = [&](const SpecRow& r) {
        for (int i = 0; i < now.count; ++i)
            if (!used[i] && std::strcmp(now.rows[i].label, r.label) == 0) {
                used[i] = true;
                return i;
            }
        return -1;
    };
    for (int j = 0; j < next.count; ++j) {
        const SpecRow& r = next.rows[j];
        const int i = match(r);
        if (r.flag()) {
            if (i >= 0) s.flag(r.label);
            else s.add(r.label, "NEW");
        } else if (i < 0) {
            s.add(r.label, "- -> %s", r.value);
        } else if (std::strcmp(now.rows[i].value, r.value) == 0) {
            s.add(r.label, "%s", r.value);
        } else {
            s.add(r.label, "%s -> %s", now.rows[i].value, r.value);
        }
    }
    for (int i = 0; i < now.count; ++i) {
        if (used[i]) continue;
        if (now.rows[i].flag()) s.add(now.rows[i].label, "LOST");
        else s.add(now.rows[i].label, "%s -> -", now.rows[i].value);
    }
    return s.out;
}

EffectText statLine(const ItemDef& d) { return joinSpec(specRows(d)); }
EffectText statLine(const ModDef& d) { return joinSpec(specRows(d)); }
EffectText statLine(const MoveDef& d) { return joinSpec(specRows(d)); }

}  // namespace mal
