#include "core/ui/combat_screen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/is_index.h"
#include "core/model/combat.h"
#include "core/render/absorb.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/scenes.h"
#include "core/render/sprite.h"
#include "core/ui/combat_frame.h"
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/gauges.h"
#include "core/ui/widgets.h"
#include "generated/assets.h"

namespace mal {

CombatFrame combatFrame(const Combat& combat, const CombatView& v) {
    const bool flip = v.sides.localIsEnemySide;
    const SpriteData* rivalSprite = flip ? v.playerSprite : v.enemySprite;
    const SpriteData* localSprite = flip ? v.enemySprite : v.playerSprite;
    return CombatFrame{combat,
                       v,
                       flip,
                       flip ? combat.player() : combat.enemy(),
                       flip ? combat.enemy() : combat.player(),
                       rivalSprite,
                       localSprite,
                       combat.lastByPlayer() != flip,
                       combat.outcome() == Combat::Outcome::Ongoing,
                       combat.playerTurnNext() != flip,
                       combatStage(localSprite, rivalSprite)};
}

namespace {

// Beside the gauge of whoever acts NEXT. Speed can give one of them two turns running, and the
// player is deciding whether to spend an Exploit before the next blow.
constexpr int kTurnTickW = 3, kTurnTickX = kCombatGaugeX - 8;
void drawTurnTick(Framebuffer& fb, int y, int h) {
    fb.fillRect(kTurnTickX, y, kTurnTickW, h, palColor(Pal::ACCENT));
}

struct PassiveStrip {
    Rect bar;
    int pipW, pipH;
};
constexpr int kPipGap = 2;

// For a pool that can outgrow max Health: 1-e^-x fills the bar and never overflows it.
float poolFill(int pool, const Combatant& c) {
    return c.maxHealth > 0 ? 1.0f - std::exp(-static_cast<float>(pool) / c.maxHealth) : 0.f;
}

// The turns or steps a line is counting, beside a bar that takes the strip itself.
void drawStepsBeside(Framebuffer& fb, const PassiveStrip& at, int lit, int of, Pal ink) {
    for (int i = 0; i < of; ++i)
        fb.fillRect(at.bar.x + at.bar.w + 6 + i * (at.pipW + kPipGap), at.bar.y, at.pipW, at.pipH,
                    palColor(i < lit ? ink : Pal::INK_DIM));
}

// Phishing. Past max Health the leading edge churns, since the bar cannot show how much more there
// is. The pips are the Trust, or with the bubble down how near the next one is.
void drawShieldPool(Framebuffer& fb, const Combatant& c, const PassiveStrip& at, int beat) {
    const Rect& bar = at.bar;
    const float fill = poolFill(c.shieldHp, c);
    if (c.shieldHp > c.maxHealth) drawChurningBar(fb, bar, fill, palColor(Pal::TEAM_BLUE), beat);
    else drawProgressBar(fb, bar, fill, palColor(Pal::TEAM_BLUE));
    if (!hasLinePassive(c.linePassives, LinePassive::Lure)) return;
    // An overfull bubble keeps the Trust and pays none of it: the waiting colour. A doubled one is
    // hot, for both of them to see.
    if (c.shieldHp > 0)
        drawStepsBeside(fb, at, c.trust, kPhishTrustMax,
                        c.liveTrust() <= 0 ? Pal::TEAM_BLUE
                        : c.conDoubled     ? Pal::HOT
                                           : Pal::ACCENT);
    else drawStepsBeside(fb, at, kPhishRegrowTurns - c.bubbleBackIn, kPhishRegrowTurns,
                         Pal::TEAM_BLUE);
}

// One of a count, a pip to a slot.
Rect countPip(const PassiveStrip& at, int i) {
    return {at.bar.x + i * (at.pipW + kPipGap * 2), at.bar.y, at.pipW + kPipGap, at.pipH};
}

// A defender is solid and an attacker hollow.
void drawReplicaPips(Framebuffer& fb, const Combatant& c, const PassiveStrip& at) {
    const int slots = c.disguise ? kDisguisePips : kWormReplicaSlots;
    for (int i = 0; i < slots; ++i) {
        const Rect p = countPip(at, i);
        const bool live = i < c.wormReplicaCount;
        fb.fillRect(p.x, p.y, p.w, p.h, palColor(live ? Pal::ACCENT : Pal::INK_DIM));
        if (live && !c.wormReplicas[i].defender)
            fb.fillRect(p.x + 1, p.y + 1, p.w - 2, p.h - 2, palColor(Pal::PAPER));
    }
}

// How far in a Trojan is. The traps still armed are on its status strip. All three turn red: the
// rival's next attack is its own.
void drawBackdoorPips(Framebuffer& fb, const Combatant& c, const PassiveStrip& at) {
    const Pal lit = Combat::backdoorOpen(c) ? Pal::HOT : Pal::WARN;
    for (int i = 0; i < kBackdoorMarks; ++i) {
        const Rect p = countPip(at, i);
        fb.fillRect(p.x, p.y, p.w, p.h,
                    palColor(i < c.backdoorMarks ? lit : Pal::INK_DIM));
    }
}

// Damage being HELD, green because none of it has landed. Never too thin to see, and the pips are
// the turns left on it.
void drawRansomPool(Framebuffer& fb, const Combatant& c, const PassiveStrip& at) {
    const Rect& bar = at.bar;
    drawProgressBar(fb, bar, std::max(0.06f, poolFill(c.ransomPool, c)), palColor(Pal::CALM));
    drawStepsBeside(fb, at, c.ransomTurnsLeft, kRansomHoldTurns + (c.ransomStretched ? 1 : 0),
                    Pal::CALM);
}

// Passing for Ransomware with nothing held yet: the turns already off the next one.
void drawRansomPips(Framebuffer& fb, const Combatant& c, const PassiveStrip& at) {
    for (int i = 0; i < kDisguisePips; ++i) {
        const Rect p = countPip(at, i);
        fb.fillRect(p.x, p.y, p.w, p.h, palColor(i < c.ransomPips ? Pal::CALM : Pal::INK_DIM));
    }
}

// Both fighters get the strip, since what the rival is doing decides the fight as much. A pet passes
// for one line at a time, but a ransom it holds outlasts the disguise, and comes first as the thing
// with a clock on it.
void drawPassiveStrip(Framebuffer& fb, const Combatant& c, const PassiveStrip& at, int beat) {
    if (c.ransomPool > 0) drawRansomPool(fb, c, at);
    else if (c.shieldHp > 0 || c.bubbleBackIn > 0) drawShieldPool(fb, c, at, beat);
    else if (c.wormReplicaCount > 0) drawReplicaPips(fb, c, at);
    else if (c.backdoorMarks > 0) drawBackdoorPips(fb, c, at);
    else if (c.ransomPips > 0) drawRansomPips(fb, c, at);
}

// LEARNED, how many different moves a Metamorphic pet has cast: the number its Chimera Splice climbs
// by. Right of the line's own strip, clear of the Health, and lit once the first one is out.
void drawLearned(Framebuffer& fb, const Combatant& c, int y) {
    if (!c.polymorphic || c.absorbedCount == 0) return;
    char buf[8];
    std::snprintf(buf, sizeof(buf), "x%d", c.absorbedCount);
    drawText(fb, kActiveW - kMargin - textWidth(buf), y, buf,
             palColor(c.chimeraSeen ? Pal::ACCENT : Pal::INK_DIM));
}

// The Exploits left. The bar names the chord that spends one. Returns where whatever is to the left
// has to stop.
int drawExploitCount(Framebuffer& fb, const Combat& combat) {
    const SpriteData& pip = combat.exploitReady() ? ASSET_ICON_OVERRIDE_PIP
                                                 : ASSET_ICON_OVERRIDE_PIP_SPENT;
    const int pipX = kActiveW - kMargin - pip.frameW;
    drawSprite(fb, pip, 0, pipX, 6);
    int hintX = pipX;
    if (combat.exploitsTotal() > 1) {
        char cnt[8];
        std::snprintf(cnt, sizeof(cnt), "x%d", combat.exploitsLeft());
        hintX -= 3 + textWidth(cnt);
        drawText(fb, hintX, 6, cnt, palColor(Pal::INK));
    }
    return hintX - 6;
}

// A linked duel has no Exploits, and the level takes that room.
void drawCombatHeader(Framebuffer& fb, const CombatFrame& f) {
    int hintX = kActiveW - kMargin;
    if (f.combat.exploitsTotal() > 0) hintX = drawExploitCount(fb, f.combat);
    // A Sim dummy or a boss has no level.
    char lvBuf[8];
    if (f.en.hasLevel) std::snprintf(lvBuf, sizeof(lvBuf), "Lv %d", f.en.level);
    else std::snprintf(lvBuf, sizeof(lvBuf), "Lv ???");
    const int lvX = hintX - textWidth(lvBuf);
    drawText(fb, lvX, kTitleY, lvBuf, palColor(Pal::INK_DIM));
    drawTextMarquee(fb, {kMargin, kTitleY, lvX - 6 - kMargin}, {f.en.name, palColor(Pal::INK)},
                    f.v.beat, Overflow::Scroll);
}

// The same gauge as the pet's, at the same x and width, so the two compare. It is a neutral ink,
// since the danger ramp would say the rival being low is bad news, and ACCENT is the cursor's.
void drawRivalGauge(Framebuffer& fb, const CombatFrame& f) {
    const Combatant& en = f.en;
    drawText(fb, kMargin, kCombatRivalGaugeY + 1, f.v.sides.rivalLabel,
             palColor(Pal::INK_DIM));
    drawGauge(fb, {kCombatGaugeX, kCombatRivalGaugeY, kCombatGaugeW, kCombatGaugeH},
              {healthPct(en), Zone::Ok, GaugeInk::Neutral, PulsePhase::Bright}, f.v.beat);
    if (f.ongoing && !f.localTurnNext)
        drawTurnTick(fb, kCombatRivalGaugeY, kCombatGaugeH);
    // A bar alone cannot tell 3 from 30.
    char ehp[16];
    std::snprintf(ehp, sizeof(ehp), "%d", combatVitals(en).health);
    drawText(fb, kCombatGaugeX + kCombatGaugeW + 6, kCombatRivalGaugeY + 1, ehp,
             palColor(Pal::INK));
    // Smaller than the player's own.
    const Rect strip{kCombatGaugeX, kCombatRivalGaugeY + kCombatGaugeH + 2, kCombatGaugeW, 3};
    drawPassiveStrip(fb, en, {strip, /*pipW=*/4, /*pipH=*/3}, f.v.beat);
    const MoveDef* topChannel =
        (isIndex(en.channelMoveIdx, static_cast<int>(en.moves.size())))
            ? en.moves[en.channelMoveIdx] : nullptr;
    if (topChannel) {
        char buf[28];
        std::snprintf(buf, sizeof(buf), "WINDUP %s %d", topChannel->displayName,
                      en.channelLeft);
        drawText(fb, kMargin, 33, buf, palColor(Pal::WARN));
    } else {
        drawLearned(fb, en, strip.y);   // a wind-up's name can need the whole row
    }
}

void drawLocalGauge(Framebuffer& fb, const CombatFrame& f) {
    const Combatant& pl = f.pl;
    const int phY = kCombatLocalGaugeY;
    drawText(fb, kMargin, phY, f.v.sides.localLabel, palColor(Pal::INK));
    const Rect strip{kCombatGaugeX, kCombatLocalPassiveY, kCombatGaugeW, kCombatLocalPassiveH};
    drawPassiveStrip(fb, pl, {strip, /*pipW=*/5, /*pipH=*/kCombatLocalPassiveH}, f.v.beat);
    drawGauge(fb, {kCombatGaugeX, phY, kCombatGaugeW, kCombatGaugeH},
              {healthPct(pl), healthZone(pl), GaugeInk::Zone, pulseAt(f.v.beat)});
    if (f.ongoing && f.localTurnNext) drawTurnTick(fb, phY, kCombatGaugeH);
    char hp[16];
    std::snprintf(hp, sizeof(hp), "%d", combatVitals(pl).health);
    drawText(fb, kCombatGaugeX + kCombatGaugeW + 6, phY, hp, palColor(Pal::INK));
    drawLearned(fb, pl, kCombatLocalPassiveY - 2);
}

void drawLastMove(Framebuffer& fb, const CombatFrame& f) {
    const Combat& combat = f.combat;
    if (!combat.lastMoveName()[0]) return;
    // A run that failed gives the rival a turn, and only the player ever runs. So the line can say
    // that in place of whose move it was.
    const bool cutOff = combat.lastCutOffRun();
    // A long name gives way, so the move is always whole.
    const char* who = cutOff ? "NO ESCAPE" : f.lastByLocal ? f.v.sides.localLabel : f.en.name;
    char move[40];
    std::snprintf(move, sizeof(move), ": %s%s", combat.lastMoveName(),
                  combat.lastWasCharge() ? "..." : "");
    const int whoW = std::min(textWidth(who), kActiveW - 2 * kMargin - textWidth(move));
    const int y = kCombatLocalGaugeY + 15;
    drawTextMarquee(fb, {kMargin, y, whoW}, {who, palColor(cutOff ? Pal::WARN : Pal::INK_DIM)}, 0,
                    Overflow::Clip);
    drawText(fb, kMargin + whoW, y, move, palColor(Pal::INK_DIM));
}

// From the LOCAL player's side. A duel's guest is in the enemy's seat, so there Combat's own
// verdict reads backwards.
void drawResultBanner(Framebuffer& fb, const CombatFrame& f) {
    const Combat::Outcome outcome = f.combat.outcome();
    // A Draw is a loss from both seats.
    const bool localLost = outcome == Combat::Outcome::Draw ||
                           (f.flip ? outcome == Combat::Outcome::Win
                                   : outcome == Combat::Outcome::Lose);
    const char* result = nullptr;
    switch (outcome) {
        case Combat::Outcome::Win:
        case Combat::Outcome::Lose:
        case Combat::Outcome::Draw:
            result = localLost ? "PET OVERWHELMED" : "TARGET CLEARED";
            break;
        case Combat::Outcome::Fled: result = "DISENGAGED"; break;
        case Combat::Outcome::Ongoing: break;
    }
    // It would cover the beaten rival coming apart, so it waits for that.
    const bool dissolving =
        f.v.outro.kind != CombatOutro::Kind::None && f.v.outro.beat < kAbsorbTotalBeats;
    if (!result || dissolving) return;
    const int bannerY = kCombatSpriteShelf - 53;   // centered over the sprite region
    fb.fillRect(0, bannerY, kActiveW, 22, palColor(Pal::TRACK));
    drawTextCentered(fb, bannerY + 7, result, palColor(Pal::INK));
}

// What B does to the stat panel: opens it, turns its page, and shuts it from the last.
const char* statVerb(int page) {
    return page == 0 ? "STAT" : page < kCombatStatPages ? "NEXT" : "HIDE";
}

// In the picker, B opens a section and then spends its row.
void drawCombatHints(Framebuffer& fb, const CombatFrame& f) {
    const Combat& combat = f.combat;
    const char* pickerHint = combat.picker().atBands()  ? "A NEXT B OPEN C CANCEL"
                             : combat.picker().bandCount() > 1
                                 ? "A NEXT B USE C BACK"
                                 : "A NEXT B USE C CANCEL";
    // A key that would do nothing is not offered.
    char playHint[32];
    std::snprintf(playHint, sizeof(playHint),
                  combat.exploitReady()
                      ? (f.v.sides.canRun ? "A+C CMD B %s C RUN A SKIP" : "A+C CMD  B %s  A SKIP")
                      : (f.v.sides.canRun ? "B %s  C RUN  A SKIP" : "B %s  A SKIP"),
                  statVerb(f.v.statPage));
    const char* hint = !f.ongoing             ? "B CONTINUE"
                       : combat.picker().isOpen() ? pickerHint
                                               : playHint;
    drawHintBand(fb, hint);
}

}  // namespace

void drawCombat(Framebuffer& fb, const Combat& combat, const CombatView& v) {
    // The place stands on the row the fighters do.
    if (!drawScene(fb, v.scene, v.beat, sceneGround(kCombatSpriteShelf)))
        fb.clear(palColor(Pal::PAPER));
    const CombatFrame f = combatFrame(combat, v);
    drawCombatHeader(fb, f);
    drawRivalGauge(fb, f);
    drawStage(fb, f);
    drawLocalGauge(fb, f);
    drawLastMove(fb, f);
    drawResultBanner(fb, f);
    // The picker and the stat panel share the box over the sprites; the picker wins.
    if (combat.picker().isOpen()) drawExploitPicker(fb, combat, v.beat);
    else if (v.statPage > 0) drawStatPanel(fb, f);
    drawCombatHints(fb, f);
}

} // namespace mal
