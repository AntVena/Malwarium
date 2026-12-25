#include "core/ui/combat_screen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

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

// The initiative tick: a bar in that gutter, on the side that acts NEXT. The fighters do
// not simply alternate (Speed decides, and a fast pet takes two in a row) on a screen
// whose one decision is whether to spend the Exploit before the next blow lands. ACCENT,
// because which one is up IS the token's meaning; presence and position carry it in
// grayscale and the colour only repeats them.
constexpr int kTurnTickW = 3, kTurnTickX = kCombatGaugeX - 8;
void drawTurnTick(Framebuffer& fb, int y, int h) {
    fb.fillRect(kTurnTickX, y, kTurnTickW, h, palColor(Pal::ACCENT));
}

// Where one fighter's passive strip goes, and how big its pips are.
struct PassiveStrip {
    Rect bar;
    int pipW, pipH;
};
constexpr int kPipGap = 2;

// How full a bar stands for a pool that can outgrow max Health: not a literal ratio, since
// 1-e^-x saturates toward a full bar without ever overflowing it.
float poolFill(int pool, const Combatant& c) {
    return c.maxHealth > 0 ? 1.0f - std::exp(-static_cast<float>(pool) / c.maxHealth) : 0.f;
}

// Obfuscation shield (Phishing, combat.h shieldHp). Once the pool genuinely exceeds max
// Health the leading edge churns with ink-white flecks, so "there's more here than this bar
// can draw" reads too.
void drawShieldPool(Framebuffer& fb, const Combatant& c, const PassiveStrip& at, int beat) {
    const Rect& bar = at.bar;
    const float fill = poolFill(c.shieldHp, c);
    if (c.shieldHp > c.maxHealth) drawChurningBar(fb, bar, fill, palColor(Pal::TEAM_BLUE), beat);
    else drawProgressBar(fb, bar, fill, palColor(Pal::TEAM_BLUE));
    // Frenzy ribs. The churn says "this pool is bigger than the bar can draw": a statement
    // about SIZE, live every frame the pool is over max Health. The frenzy is a different
    // claim (the pet has committed to spending the wall) and it OUTLASTS the churn, holding
    // until the pool pops, so the two cannot share one tell. Ribs rather than a hue shift
    // because this strip is read in grayscale like every other gauge: the count is the
    // signal, and it climbs 1..4 with the lean. Cut out of the fill and drawn past its end,
    // so the count holds while the pool under it is spent.
    const int leanPct = phishFrenzyLeanPct(c);
    if (leanPct <= 0 || bar.h <= 2) return;
    const int ribs = 1 + leanPct * 3 / kPhishFrenzyLeanMaxPct;
    const int fillEnd = bar.x + 1 + barFillW(bar, fill);
    for (int i = 0; i < ribs; ++i) {
        const int x = bar.x + 2 + (bar.w - 4) * (i + 1) / (ribs + 1);
        fb.fillRect(x, bar.y + 1, 1, bar.h - 2,
                    palColor(x < fillEnd ? Pal::PAPER : Pal::TEAM_BLUE));
    }
}

// A count with no magnitude reads as pips, one per slot, not as a bar.
Rect countPip(const PassiveStrip& at, int i) {
    return {at.bar.x + i * (at.pipW + kPipGap * 2), at.bar.y, at.pipW + kPipGap, at.pipH};
}

// Worm replication slots (combat.h wormReplicaCount): "how much replication is left" is the
// worm's whole resource. The two kinds are told apart by FILL, not by hue: a defender's pip
// is solid and an attacker's is a hollow outline, because which sort is standing decides
// what the other sort is worth (wormReplicaDamage) and that has to survive grayscale.
void drawReplicaPips(Framebuffer& fb, const Combatant& c, const PassiveStrip& at) {
    for (int i = 0; i < kWormReplicaSlots; ++i) {
        const Rect p = countPip(at, i);
        const bool live = i < c.wormReplicaCount;
        fb.fillRect(p.x, p.y, p.w, p.h, palColor(live ? Pal::ACCENT : Pal::INK_DIM));
        if (live && !c.wormReplicas[i].defender && p.w > 2 && p.h > 2)
            fb.fillRect(p.x + 1, p.y + 1, p.w - 2, p.h - 2, palColor(Pal::PAPER));
    }
}

// Trojan traps (combat.h trojanTrapCount): one pip per armed trap, up to the cap.
void drawTrapPips(Framebuffer& fb, const Combatant& c, const PassiveStrip& at) {
    for (int i = 0; i < kTrojanTrapCap; ++i) {
        const Rect p = countPip(at, i);
        fb.fillRect(p.x, p.y, p.w, p.h,
                    palColor(i < c.trojanTrapCount ? Pal::WARN : Pal::INK_DIM));
    }
}

// Ransom pool (Ransomware, combat.h ransomPool): damage the passive is HOLDING. Green
// because none of it has been taken yet: the Health gauge below is telling the truth while
// this is up. Floored so the first small hit held still draws a visible sliver: "there is a
// bill" has to read before "how big". The pips count the turns still owed.
void drawRansomPool(Framebuffer& fb, const Combatant& c, const PassiveStrip& at) {
    const Rect& bar = at.bar;
    drawProgressBar(fb, bar, std::max(0.06f, poolFill(c.ransomPool, c)), palColor(Pal::CALM));
    for (int i = 0; i < kRansomHoldTurns; ++i)
        fb.fillRect(bar.x + bar.w + 6 + i * (at.pipW + kPipGap), bar.y, at.pipW, at.pipH,
                    palColor(i < c.ransomTurnsLeft ? Pal::CALM : Pal::INK_DIM));
}

// One combatant's live line-passive state, drawn immediately outside its Health gauge. Both
// fighters get one: a passive changes who wins, so hiding the opponent's would leave the
// player watching a fight decided by something they cannot see. A pet has exactly ONE line,
// so these states are mutually exclusive and share the strip rather than stacking rows.
void drawPassiveStrip(Framebuffer& fb, const Combatant& c, const PassiveStrip& at, int beat) {
    if (c.shieldHp > 0) drawShieldPool(fb, c, at, beat);
    else if (c.wormReplicaCount > 0) drawReplicaPips(fb, c, at);
    else if (c.trojanTrapCount > 0) drawTrapPips(fb, c, at);
    else if (c.ransomPool > 0) drawRansomPool(fb, c, at);
}

// The Exploits left, and the chord that spends one: the override pip (UI_OVERRIDE_PIP) is
// bright while one is ready and greyed once they are spent. With more than one use a small
// "xN" count of what remains rides alongside, so the extra allowance reads without colour.
// Returns where whatever stands to its left has to stop.
int drawExploitCount(Framebuffer& fb, const Combat& combat) {
    const SpriteData& pip = combat.overrideReady() ? ASSET_ICON_OVERRIDE_PIP
                                                      : ASSET_ICON_OVERRIDE_PIP_SPENT;
    const int pipX = kActiveW - kMargin - pip.frameW;
    drawSprite(fb, pip, 0, pipX, 6);
    int hintX = pipX;
    if (combat.overrideUsesTotal() > 1) {
        char cnt[8];
        std::snprintf(cnt, sizeof(cnt), "x%d", combat.overrideUsesLeft());
        hintX -= 3 + textWidth(cnt);
        drawText(fb, hintX, 6, cnt, palColor(Pal::INK));
    }
    const int chordX = hintX - 4 - textWidth("A+C");
    drawText(fb, chordX, 6, "A+C", palColor(Pal::INK_DIM));
    // A full cell of air off the chord hint: what is beside it is dim too, so a tighter gap
    // runs the two together into one unreadable "LV ??? A+C".
    return chordX - kFontAdvance;
}

// Enemy header: name + level + override pip.
//
// Difficulty pips already showed once, on the pre-fight encounter intro
// (drawEncounterIntro, walk_screens.cpp), so this HUD skips them.
//
// A fight that granted no Exploit at all (a linked duel) names neither the pip nor its
// chord, and the level takes the room.
void drawCombatHeader(Framebuffer& fb, const CombatFrame& f) {
    int hintX = kActiveW - kMargin;
    if (f.combat.overrideUsesTotal() > 0) hintX = drawExploitCount(fb, f.combat);
    // Level readout: "???" for Sim dummies/bosses (never level-tagged) so the gap reads
    // as "unranked", never as a misleading "Lv 0".
    //
    // It rides the NAME's row because that is the row it belongs to (what a rival IS, as
    // against what it currently has left) and because the row below it is two gauges
    // wide. The pip hangs a full 16px cell into that lower row, so a readout parked at
    // the end of it would be drawn straight through by the pip's disc.
    char lvBuf[8];
    if (f.en.hasLevel) std::snprintf(lvBuf, sizeof(lvBuf), "Lv %d", f.en.level);
    else std::snprintf(lvBuf, sizeof(lvBuf), "Lv ???");
    const int lvX = hintX - textWidth(lvBuf);
    drawText(fb, lvX, kTitleY, lvBuf, palColor(Pal::INK_DIM));
    // The name takes what the level leaves, and travels when it cannot fit: a boss's
    // name is the longest thing this row ever carries and the level behind it is fixed.
    drawTextMarquee(fb, {kMargin, kTitleY, lvX - 6 - kMargin}, {f.en.name, palColor(Pal::INK)},
                    f.v.beat, Overflow::Scroll);
}

// Enemy Health (neutral: emptying is good) + channel wind-up. Reuses the y-band the
// encounter-intro header gives its difficulty pips.
//
// THE SAME WIDGET AS THE PET'S OWN, at the same x and width, so the two read as one
// comparison rather than two unrelated instruments: position says whose a gauge is, and
// the shared shape is what makes them comparable.
//
// What stays different is the one thing that IS different: the pet's carries the danger
// ramp and its Critical pulse, and the rival's is a neutral ink, because the same amount
// of rival Health is good or bad news depending on which side you read it from. That also
// keeps ACCENT off a status quantity (VISUAL_LANGUAGE 1.3): the picker's cursor is ACCENT,
// and a rival Health bar wearing it would read as the selection.
void drawRivalGauge(Framebuffer& fb, const CombatFrame& f) {
    const Combatant& en = f.en;
    drawText(fb, kMargin, kCombatRivalGaugeY + 1, f.v.sides.rivalLabel,
             palColor(Pal::INK_DIM));
    drawGauge(fb, {kCombatGaugeX, kCombatRivalGaugeY, kCombatGaugeW, kCombatGaugeH},
              {healthPct(en), Zone::Ok, GaugeInk::Neutral, PulsePhase::Bright}, f.v.beat);
    if (f.ongoing && !f.localTurnNext)
        drawTurnTick(fb, kCombatRivalGaugeY, kCombatGaugeH);
    // Its numeric, on the same right edge as the pet's: a bar alone cannot tell 3 left from
    // 30, and the panel's VS and KIT pages print it anyway.
    char ehp[16];
    std::snprintf(ehp, sizeof(ehp), "%d", combatVitals(en).health);
    drawText(fb, kCombatGaugeX + kCombatGaugeW + 6, kCombatRivalGaugeY + 1, ehp,
             palColor(Pal::INK));
    // The rival's passive strip, shrunk, tucked under its Health bar: the same visual
    // language as the pet's own, at less weight. Its line passive decides the fight just
    // as much as yours does, and in a duel the rival's owner is on the other device.
    // Drawn smaller than the player's own.
    const Rect strip{kCombatGaugeX, kCombatRivalGaugeY + kCombatGaugeH + 2, kCombatGaugeW, 3};
    drawPassiveStrip(fb, en, {strip, /*pipW=*/4, /*pipH=*/3}, f.v.beat);
    // UI_MOVE_CHANNEL cue, read off the RIVAL rather than Combat's enemy accessor, so the
    // wind-up warning still describes the pet you're looking at when the roles are swapped.
    const MoveDef* topChannel =
        (en.channelMoveIdx >= 0 && en.channelMoveIdx < static_cast<int>(en.moves.size()))
            ? en.moves[en.channelMoveIdx] : nullptr;
    if (topChannel) {
        char buf[28];
        std::snprintf(buf, sizeof(buf), "WINDUP %s %d", topChannel->displayName,
                      en.channelLeft);
        drawText(fb, kMargin, 33, buf, palColor(Pal::WARN));
    }
}

// Player Health: zoned gauge + numeric, with the full-size passive strip directly above.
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
}

void drawLastMove(Framebuffer& fb, const CombatFrame& f) {
    const Combat& combat = f.combat;
    if (!combat.lastMoveName()[0]) return;
    // The move is the news and the name only says whose it was, so a long rival's name gives
    // way and the move beside it is always whole.
    const char* who = f.lastByLocal ? f.v.sides.localLabel : f.en.name;
    char move[40];
    std::snprintf(move, sizeof(move), ": %s%s", combat.lastMoveName(),
                  combat.lastWasCharge() ? "..." : "");
    const int whoW = std::min(textWidth(who), kActiveW - 2 * kMargin - textWidth(move));
    const int y = kCombatLocalGaugeY + 15;
    drawTextMarquee(fb, {kMargin, y, whoW}, {who, palColor(Pal::INK_DIM)}, 0, Overflow::Clip);
    drawText(fb, kMargin + whoW, y, move, palColor(Pal::INK_DIM));
}

// Result beat (win/lose/flee). Win/Lose are stated from the LOCAL operator's side. In a
// duel the guest holds the enemy_ slot, so Combat's own verdict reads inverted there:
// same fight, same winner, opposite pronoun.
void drawResultBanner(Framebuffer& fb, const CombatFrame& f) {
    const Combat::Outcome outcome = f.combat.outcome();
    // A Draw is a loss from BOTH seats (Combat::lostOrDrawn), so it never inverts.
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
    // The banner sits across the sprite region, which is exactly where a beaten rival
    // comes apart, so while a dissolve is running it waits. The verdict is not being
    // withheld: the rival visibly losing IS the verdict, and the words land the moment
    // there is nothing left of it to cover. A fight with no outro (a loss, a duel, the
    // Sim) banners immediately.
    const bool dissolving =
        f.v.outro.kind != CombatOutro::Kind::None && f.v.outro.beat < kAbsorbTotalBeats;
    if (!result || dissolving) return;
    const int bannerY = kCombatSpriteShelf - 53;   // centered over the sprite region
    fb.fillRect(0, bannerY, kActiveW, 22, palColor(Pal::TRACK));
    drawTextCentered(fb, bannerY + 7, result, palColor(Pal::INK));
}

// The hint band: what each key does right now. The picker's three states are three
// different keyboards: at the band level B OPENS a section, inside one B spends the row.
void drawCombatHints(Framebuffer& fb, const CombatFrame& f) {
    const Combat& combat = f.combat;
    const char* pickerHint = combat.overrideAtBands()  ? "A NEXT B OPEN C CANCEL"
                             : combat.overrideBandCount() > 1
                                 ? "A NEXT B USE C BACK"
                                 : "A NEXT B USE C CANCEL";
    // A key that would do nothing is not offered: the chord goes with the last Exploit, and
    // RUN is never on the band of a fight there is no leaving.
    const char* playHint =
        combat.overrideReady()
            ? (f.v.sides.canRun ? "A+C CMD B STAT C RUN A SKIP" : "A+C CMD  B STAT  A SKIP")
            : (f.v.sides.canRun ? "B STAT  C RUN  A SKIP" : "B STAT  A SKIP");
    const char* hint = !f.ongoing             ? "B CONTINUE"
                       : combat.overrideOpen() ? pickerHint
                                               : playHint;
    drawHintBand(fb, hint);
}

}  // namespace

void drawCombat(Framebuffer& fb, const Combat& combat, const CombatView& v) {
    // The BACKGROUND pass. The stage's floor is kCombatSpriteShelf, the row the fighters
    // actually stand on, so the place is composed against that rather than against the
    // canvas, and the same place drawn on the habitat sits 44 rows lower.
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
    if (combat.overrideOpen()) drawOverridePicker(fb, combat, v.beat);
    else if (v.statPage > 0) drawStatPanel(fb, f);
    drawCombatHints(fb, f);
}

} // namespace mal
