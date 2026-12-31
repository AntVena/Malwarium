#include "core/ui/arcade_screen.h"

#include <cstdio>

#include "tunables.h"
#include "core/content/registry.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// The cabinet page's bands, fixed so that every cabinet's page reads alike: its copy, the dial, and
// what a run pays.
constexpr int kCabIconY = 28;
constexpr int kCabBlurbY = 30;
constexpr int kCabBlurbBottom = 74;
constexpr int kCabDialY = 84;
constexpr int kCabDialBlurbY = kCabDialY + kLineH;
constexpr int kCabDialBlurbLines = 2;
constexpr int kCabPaysY = 128;
constexpr int kCabBonusY = kCabPaysY + kLineH;
constexpr int kCabTreatY = kCabBonusY + kLineH;
constexpr int kCabHotY = kCabTreatY + kLineH;

// The payout's rows under its two big ones.
constexpr int kPaidHappyY = 144;
constexpr int kPaidTreatY = kPaidHappyY + kLineH;
constexpr int kPaidCacheY = kPaidTreatY + kLineH;
constexpr int kPaidHotY = kPaidCacheY + kLineH + 4;

}  // namespace

void drawArcadeList(Framebuffer& fb, const ContentRegistry& reg, const ArcadeListView& v) {
    drawHeaderBand(fb, "GAMES");
    int at = 0;
    while (at < v.n - 1 && v.rows[at] != v.cursor) ++at;
    const int top = listScrollTop(at, v.n, kVisibleRows);
    for (int slot = 0; slot < kVisibleRows && top + slot < v.n; ++slot) {
        const int i = v.rows[top + slot];
        const ArcadeGameDef& d = arcadeGames()[i];
        const bool hot = i == v.hot;
        const bool favourite = i == v.favourite;
        // HOT or FAV stands in the tally's place: the longest name leaves room for one word. The
        // cabinet's own page keeps the record.
        char tally[16];
        if (hot) std::snprintf(tally, sizeof(tally), "HOT");
        else if (favourite) std::snprintf(tally, sizeof(tally), "FAV");
        else if (v.tallies[i].plays > 0)
            std::snprintf(tally, sizeof(tally), "x%d", v.tallies[i].plays);
        else std::snprintf(tally, sizeof(tally), "NEW");
        drawIconRow(fb, kRowTop + slot * kRowH, rowFocus(i, v.cursor),
                    reg.sprite(d.iconName), d.displayName,
                    {tally, palColor(hot || favourite ? Pal::ACCENT : Pal::INK_DIM)}, v.beat);
    }
    drawScrollbar(fb, kRowTop, kVisibleRows * kRowH, v.n, top, kVisibleRows);
    drawHintBand(fb, "A NEXT  B OPEN  C BACK");
}

void drawArcadeCabinet(Framebuffer& fb, const ContentRegistry& reg,
                       const ArcadeGameDef& def, const ArcadeCabinetView& v) {
    const int plays = v.tally.plays, wins = v.tally.wins, best = v.tally.best;

    // A cabinet that keeps a SCORE has no finish line, so its best is what there is to beat.
    char rec[28];
    if (best > 0 && def.scoring == ArcadeScoring::Incremental)
        std::snprintf(rec, sizeof(rec), "BEST %d   %d-%d", best, wins, plays - wins);
    else
        std::snprintf(rec, sizeof(rec), "%d-%d", wins, plays - wins);
    drawHeaderBand(fb, def.displayName, rec);

    const SpriteData* ic = reg.sprite(def.iconName);
    if (ic) drawSprite(fb, *ic, 0, kMargin, kCabIconY);
    const int blurbX = ic ? kMargin + kRowIcon + 6 : kMargin;
    drawTextWrapped(fb,
                    {blurbX, kCabBlurbY, kActiveW - kMargin - blurbX, kLineH,
                     (kCabBlurbBottom - kCabBlurbY) / kLineH},
                    {def.blurb, palColor(Pal::INK)});

    char dial[24];
    std::snprintf(dial, sizeof(dial), "< %s >", arcadeDifficultyName(v.difficulty));
    drawText(fb, kMargin, kCabDialY, "DIFFICULTY:", palColor(Pal::INK_DIM));
    drawText(fb, kMargin + textWidth("DIFFICULTY:") + 8, kCabDialY, dial,
             palColor(Pal::ACCENT));
    drawTextWrapped(fb,
                    {kMargin, kCabDialBlurbY, kActiveW - 2 * kMargin, kLineH,
                     /*maxLines=*/kCabDialBlurbLines},
                    {def.difficultyBlurb, palColor(Pal::INK_DIM)});

    char pays[36];
    std::snprintf(pays, sizeof(pays), "PAYS %d BITS + %d HAPPY", kArcadePlayBits,
                  v.happy);
    drawText(fb, kMargin, kCabPaysY, pays, palColor(Pal::INK));
    char bonus[40];
    if (def.scoring == ArcadeScoring::Incremental)
        std::snprintf(bonus, sizeof(bonus), "UP TO %d MORE ON SCORE",
                      arcadeSkillBits(v.difficulty));
    else
        std::snprintf(bonus, sizeof(bonus), "%d MORE IF YOU WIN",
                      arcadeSkillBits(v.difficulty));
    drawText(fb, kMargin, kCabBonusY, bonus, palColor(Pal::INK_DIM));
    drawText(fb, kMargin, kCabTreatY, "WIN: +1 TREAT", palColor(Pal::INK_DIM));
    if (v.hotCache) {
        char hot[40];
        std::snprintf(hot, sizeof(hot), "HOT: WIN %s", v.hotCache);
        drawText(fb, kMargin, kCabHotY, hot, palColor(Pal::ACCENT));
    }

    drawHintBand(fb, "A DIFF  B START  C BACK");
}

void drawArcadeResult(Framebuffer& fb, const ArcadeGameDef& def, const ArcadeResultView& v) {
    drawHeaderBand(fb, def.displayName);

    drawTextCentered(fb, 48, v.won ? "CLEARED" : "RUN ENDED",
                     palColor(v.won ? Pal::ACCENT : Pal::INK), 2);

    if (v.scoreMax > 0) {
        // Past the line "24 / 10" would read as a bug, and the score to beat is what is left.
        const bool past = v.score >= v.scoreMax;
        char line[32];
        if (past && v.newBest)
            std::snprintf(line, sizeof(line), "SCORE %d - NEW BEST", v.score);
        else if (past && v.best > 0)
            std::snprintf(line, sizeof(line), "SCORE %d   BEST %d", v.score, v.best);
        else
            std::snprintf(line, sizeof(line), "SCORE %d / %d", v.score, v.scoreMax);
        drawTextCentered(fb, 84, line, palColor(Pal::INK_DIM));
    }

    char bitsLine[24];
    std::snprintf(bitsLine, sizeof(bitsLine), "+%d BITS", v.bits);
    drawTextCentered(fb, 116, bitsLine, palColor(Pal::ACCENT), 2);
    char happyLine[36];
    std::snprintf(happyLine, sizeof(happyLine), v.favourite ? "+%d HAPPINESS: FAVOURITE!"
                                                            : "+%d HAPPINESS", v.happy);
    drawTextCentered(fb, kPaidHappyY, happyLine, palColor(v.favourite ? Pal::ACCENT : Pal::INK));
    if (v.treat) {
        char treat[40];
        std::snprintf(treat, sizeof(treat), "+1 %s", v.treat);
        drawTextCentered(fb, kPaidTreatY, treat, palColor(Pal::INK));
    }
    if (v.cache) {
        char prize[32];
        std::snprintf(prize, sizeof(prize), "+1 %s", v.cache);
        drawTextCentered(fb, kPaidCacheY, prize, palColor(Pal::ACCENT));
        char next[40];
        std::snprintf(next, sizeof(next), "HOT NOW: %s", v.nowHot);
        drawTextCentered(fb, kPaidHotY, next, palColor(Pal::INK_DIM));
    }

    drawHintBand(fb, "B CONTINUE");
}

}  // namespace mal
