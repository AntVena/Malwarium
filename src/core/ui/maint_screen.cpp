#include "core/ui/maint_screen.h"

#include <cstdio>

#include "tunables.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/widgets.h"
#include "generated/assets.h"

namespace mal {

namespace {

// AV's status preview: ghost / debuff count / clean.
void avStatus(const PetModel& m, char* out, int n) {
    if (m.hasGhost()) std::snprintf(out, n, "GHOST");
    else if (m.debuffs() > 0) std::snprintf(out, n, "%d DEBUFF", m.debuffs());
    else std::snprintf(out, n, "CLEAN");
}

// The disk map both processes animate (ANIM_DEFRAG / ANIM_AV_SWEEP). Its three cell
// states differ in SHAPE (plain track, hollow frame, solid block), so the map reads in
// grayscale without leaning on the hues laid over it.
constexpr int kMapCols = 17;
constexpr int kMapRows = 5;
constexpr int kMapCells = kMapCols * kMapRows;
constexpr int kCellW = 10;
constexpr int kCellH = 8;
constexpr int kCellGap = 2;
constexpr int kMapX = (kActiveW - (kMapCols * (kCellW + kCellGap) - kCellGap)) / 2;
constexpr int kMapY = 64;

// A fixed scatter rather than one off the pet's state: the map is a picture of the
// process, and the numbers that matter are the bar's and the outcome toast's.
uint32_t cellHash(int i) {
    uint32_t h = static_cast<uint32_t>(i) * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    return h ^ (h >> 13);
}
bool cellUsed(int i) { return cellHash(i) % 100 < 45; }
bool cellInfected(int i) { return cellUsed(i) && (cellHash(i) >> 8) % 7 == 0; }

int cellX(int i) { return kMapX + (i % kMapCols) * (kCellW + kCellGap); }
int cellY(int i) { return kMapY + (i / kMapCols) * (kCellH + kCellGap); }

void drawFreeCell(Framebuffer& fb, int i) {
    fb.fillRect(cellX(i), cellY(i), kCellW, kCellH, palColor(Pal::TRACK));
}
void drawHollowCell(Framebuffer& fb, int i, Rgb565 c) {
    drawFreeCell(fb, i);
    strokeRect(fb, cellX(i), cellY(i), kCellW, kCellH, 1, c);
}
void drawSolidCell(Framebuffer& fb, int i, Rgb565 c) {
    fb.fillRect(cellX(i), cellY(i), kCellW, kCellH, c);
}

// Block-shuffle: the used blocks furthest out are lifted to the front of the disk, so
// at progress `t` the first k cells are one contiguous run and the stragglers are what
// the rest of the bar still has to move. The cell the next block lands in is lit.
void drawDefragMap(Framebuffer& fb, float t) {
    int used[kMapCells];
    int n = 0;
    for (int i = 0; i < kMapCells; ++i)
        if (cellUsed(i)) used[n++] = i;
    const int k = static_cast<int>(t * n);
    const int stillScattered = n - k;
    for (int i = 0; i < kMapCells; ++i) drawFreeCell(fb, i);
    for (int j = 0; j < stillScattered; ++j)
        if (used[j] >= k) drawHollowCell(fb, used[j], palColor(Pal::FRAG_HI));
    for (int i = 0; i < k; ++i) drawSolidCell(fb, i, palColor(Pal::CALM));
    if (k < n) drawSolidCell(fb, k, palColor(Pal::ACCENT));
}

// Scan-sweep: a beam walks the columns left to right. Files ahead of it are unchecked
// (hollow); behind it they are clean (solid), and an infected one is quarantined: its
// cell emptied and crossed out, which is the one mark the scan leaves that a solid or
// hollow cell cannot be mistaken for.
void drawAvMap(Framebuffer& fb, float t) {
    const int beamCol = static_cast<int>(t * kMapCols);
    for (int i = 0; i < kMapCells; ++i) {
        const bool scanned = i % kMapCols < beamCol;
        if (!cellUsed(i)) {
            drawFreeCell(fb, i);
        } else if (!scanned) {
            drawHollowCell(fb, i, palColor(Pal::INK_DIM));
        } else if (cellInfected(i)) {
            drawFreeCell(fb, i);
            const Rgb565 hot = palColor(Pal::HOT);
            for (int d = 0; d < kCellH; ++d) {
                const int x = cellX(i) + 1 + d;
                fb.fillRect(x, cellY(i) + d, 1, 1, hot);
                fb.fillRect(x, cellY(i) + kCellH - 1 - d, 1, 1, hot);
            }
        } else {
            drawSolidCell(fb, i, palColor(Pal::CALM));
        }
    }
    if (beamCol < kMapCols) {
        const int x = kMapX + beamCol * (kCellW + kCellGap) - kCellGap;
        fb.fillRect(x, kMapY - 2, 2,
                    kMapRows * (kCellH + kCellGap) - kCellGap + 4, palColor(Pal::ACCENT));
    }
}

}  // namespace

void drawMaintList(Framebuffer& fb, const PetModel& m, int cursor, int beat) {
    drawHeaderBand(fb, "MAINT");

    const SpriteData* icons[2] = {&ASSET_ICON_MAINT_DEFRAG, &ASSET_ICON_MAINT_AV};
    const char* labels[2] = {"DEFRAGMENTATION", "ANTIVIRUS"};
    char status[2][16];
    std::snprintf(status[0], sizeof(status[0]), "FRAG %d", m.fragmentation());
    avStatus(m, status[1], sizeof(status[1]));

    for (int i = 0; i < 2; ++i) {
        const int y = kRowTop + i * kRowH;
        if (i == cursor) drawRowSelection(fb, y, kRowH);
        drawSprite(fb, *icons[i], 0, 16, y + (kRowH - kRowIcon) / 2);
        const int textY = y + (kRowH - kFontH) / 2;
        const int statusX = kActiveW - kMargin - textWidth(status[i]);
        drawText(fb, statusX, textY, status[i], palColor(Pal::INK_DIM));
        // The status owns the right end, so the process name yields to it and scrolls
        // when focused (widgets.h): DEFRAGMENTATION spelled out is what the row is for,
        // so it is not the half that gets cut.
        drawTextMarquee(fb, 40, textY, statusX - kMargin - 40, labels[i],
                        palColor(Pal::INK), beat, scrollWhen(i == cursor));
    }
    drawHintBand(fb, "A NEXT  B OPEN  C BACK");
}

namespace {

// The played row's tag: the dial setting and what it multiplies the payout by, so the
// stakes and the reward read together before B commits to either.
void formatPlayTag(char* out, size_t cap, ArcadeDifficulty d) {
    std::snprintf(out, cap, "%s x%d", arcadeDifficultyName(d), arcadeRewardMult(d));
}

// The payment picker's fences (VISUAL_LANGUAGE §4.1), shared by DEFRAG and AV so the two
// pages agree however many readout lines and methods each has: the first row sits
// kPickGapAbove under the last readout, rows keep kPickPitch, and the verdict sits
// kPickGapBelow under the last row. Both gaps are wider than the pitch, which is what
// fences the pick off. The fail-cost footnote hangs kFootnoteDy under the verdict.
constexpr int kPickGapAbove = 22;
constexpr int kPickPitch = 18;
constexpr int kPickGapBelow = 28;
constexpr int kFootnoteDy = 14;

int pickRowY(int lastReadoutY, int row) {
    return lastReadoutY + kPickGapAbove + row * kPickPitch;
}

// What a failed QUICK defrag or AV scan costs, said where the gamble is taken: the price
// is a care ERROR as well as the Fragmentation, which is the half a new player would
// never guess.
void formatFailCost(char* out, size_t cap) {
    std::snprintf(out, cap, "FAIL: +%d FRAG, +1 ERROR", kMaintFailPenalty);
}

// One row of the pick: what the method is called and the terms it runs on, in words
// (n% FAIL / GUARANTEED / NO TOOL / the dial) so the row reads in grayscale.
void drawMethodRow(Framebuffer& fb, int y, MaintMethod method, const MaintActionView& v) {
    const bool focus = v.method == method;
    if (focus) drawRowCursor(fb, kMargin, y, palColor(Pal::ACCENT));
    const char* label = "";
    char tag[16];
    Pal tagCol = Pal::INK_DIM;
    switch (method) {
        case MaintMethod::Quick:
            label = "QUICK";
            std::snprintf(tag, sizeof(tag), "%d%% FAIL", v.failPct);
            break;
        case MaintMethod::Tool:
            label = "USE 1 TOOL";
            std::snprintf(tag, sizeof(tag), "%s", v.toolCount > 0 ? "GUARANTEED" : "NO TOOL");
            tagCol = v.toolCount > 0 ? Pal::CALM : Pal::WARN;
            break;
        case MaintMethod::Played:   // never fails; the run sets the size of the clean
            label = v.played.name;
            formatPlayTag(tag, sizeof(tag), v.played.difficulty);
            break;
    }
    drawLabelValue(fb, kMargin + 12, y, label, palColor(focus ? Pal::ACCENT : Pal::INK), tag,
                   palColor(tagCol), 0, Overflow::Clip);
}

// Under the readouts, the same on both pages: the methods as a pick (A switches, B runs the
// focused one), then the armed action or what stops it. The action line names the ACTION;
// the band below names the buttons, and offers B only when it runs something.
void drawPickAndVerdict(Framebuffer& fb, const MaintActionView& v, int lastReadoutY) {
    const bool defrag = v.kind == MaintKind::Defrag;
    const int rows = maintMethodCount(v.kind);
    for (int i = 0; i < rows; ++i)
        drawMethodRow(fb, pickRowY(lastReadoutY, i), maintMethodAt(v.kind, i), v);

    const int y = pickRowY(lastReadoutY, rows - 1) + kPickGapBelow;
    switch (v.answer) {
        case MaintAnswer::NothingToDo:
            drawText(fb, kMargin, y, defrag ? "- NOTHING TO DEFRAGMENT -" : "- SYSTEM CLEAN -",
                     palColor(Pal::INK_DIM));
            break;
        case MaintAnswer::NotEnoughBits:
            drawText(fb, kMargin, y, "- NOT ENOUGH BITS -", palColor(Pal::WARN));
            break;
        case MaintAnswer::NoTool:
            drawText(fb, kMargin, y, "- NO DEFRAG TOOL -", palColor(Pal::WARN));
            break;
        case MaintAnswer::CanRun:
            drawRowCursor(fb, kMargin, y, palColor(Pal::ACCENT));
            drawText(fb, kMargin + 12, y, defrag ? "RUN" : "SCAN", palColor(Pal::ACCENT));
            // The price of the gamble, as a footnote to the action that takes it, only
            // while QUICK is armed: the one method that can fail.
            if (v.method == MaintMethod::Quick) {
                char failCost[40];
                formatFailCost(failCost, sizeof(failCost));
                drawText(fb, kMargin + 12, y + kFootnoteDy, failCost, palColor(Pal::INK_DIM));
            }
            break;
    }
    if (v.answer != MaintAnswer::CanRun) drawHintBand(fb, "A SWITCH  C BACK");
    else drawHintBand(fb, defrag ? "A SWITCH  B RUN  C BACK" : "A SWITCH  B SCAN  C BACK");
}

void drawDefragAction(Framebuffer& fb, const PetModel& m, const MaintActionView& v) {
    char line[40];
    const int mult = arcadeRewardMult(v.played.difficulty);
    drawHeaderBand(fb, "DEFRAGMENTATION");
    // The headline effect is the FOCUSED method's, because the three don't pay the
    // same: two take a fixed bite, and the played one is paid per unit its game
    // reports. Naming the fixed number on a screen where it can be wrong would be
    // worse than naming nothing.
    if (v.method == MaintMethod::Played) {
        if (v.played.bitsUnit)
            std::snprintf(line, sizeof(line), "%s -%d FRAG, %s +%d B", v.played.unit,
                          kPlayFragPerUnit * mult, v.played.bitsUnit,
                          kPlayBitsPerUnit * mult);
        else
            std::snprintf(line, sizeof(line), "PER %s: -%d FRAG.", v.played.unit,
                          kPlayFragPerUnit * mult);
        drawText(fb, kMargin, 34, line, palColor(Pal::INK));
    } else {
        std::snprintf(line, sizeof(line), "REDUCES FRAGMENTATION BY %d.",
                      kDefragReduction);
        drawText(fb, kMargin, 34, line, palColor(Pal::INK));
    }
    // Everything under the headline is a READOUT, and dim is what says so: the
    // same job it does on ITEMS and MODS, where the magnitude grid under the name is
    // dim and the prose above it is INK. Colouring these by row instead made dim
    // alternate down the page and mark no group at all, which spent the one
    // separation channel that survives grayscale on texture. The two pairs are
    // fenced by pitch instead: frag facts, then what you have to spend, 16px apart
    // where each pair keeps 12.
    std::snprintf(line, sizeof(line), "CURRENT FRAG: %d", m.fragmentation());
    drawText(fb, kMargin, 50, line, palColor(Pal::INK_DIM));
    // this pet's running defrag tally (persists through freeze/thaw),
    // surfaced here and nowhere else.
    std::snprintf(line, sizeof(line), "DEFRAGS DONE: %d", v.defragCount);
    drawText(fb, kMargin, 62, line, palColor(Pal::INK_DIM));
    // stage-scaled Bits cost + the wallet, both spelled out so the affordability
    // reads in grayscale (COST N B / HAVE N B). It goes WARN when the wallet is
    // short, which is how a FAILING gate reads on MODS too: dim while it passes,
    // lit the moment it is the thing stopping you.
    std::snprintf(line, sizeof(line), "COST %d B   HAVE %d B", v.cost, v.walletBits);
    drawText(fb, kMargin, 78, line,
             palColor(v.walletBits >= v.cost ? Pal::INK_DIM : Pal::WARN));
    // The tool count is a WALLET line, not a pick: it belongs beside HAVE %d B at
    // the readout pitch, above the list, rather than trailing the list at the list's
    // own pitch, where a dim unindented row still reads as a fourth thing to land
    // the cursor on.
    constexpr int kLastReadoutY = 90;
    std::snprintf(line, sizeof(line), "HELD DEFRAG TOOLS: %d", v.toolCount);
    drawText(fb, kMargin, kLastReadoutY, line, palColor(Pal::INK_DIM));
    drawPickAndVerdict(fb, v, kLastReadoutY);
}

void drawAvAction(Framebuffer& fb, const PetModel& m, const MaintActionView& v) {
    char line[40];
    const int mult = arcadeRewardMult(v.played.difficulty);
    drawHeaderBand(fb, "ANTIVIRUS");
    // The prose follows the focused method, as DEFRAG's headline does: a Quick scan
    // is all-or-nothing, and a played one pays per unit until it is won.
    if (v.method == MaintMethod::Played) {
        std::snprintf(line, sizeof(line), "PER %s: -%d FRAG UP TO %d", v.played.unit,
                      kPlayFragPerUnit * mult, kAvReduction);
        drawText(fb, kMargin, 34, line, palColor(Pal::INK));
        drawText(fb, kMargin, 50, "WIN IT FOR A FULL SCAN:", palColor(Pal::INK));
        drawText(fb, kMargin, 62, "DEBUFFS + GHOST CLEARED.", palColor(Pal::INK));
    } else {
        drawText(fb, kMargin, 34, "SCANS + REMOVES ROGUE PROCS.", palColor(Pal::INK));
        std::snprintf(line, sizeof(line), "-%d FRAG. CLEARS DEBUFFS +", kAvReduction);
        drawText(fb, kMargin, 50, line, palColor(Pal::INK));
        drawText(fb, kMargin, 62, "REPLICATION GHOST.", palColor(Pal::INK));
    }
    char status[16];
    avStatus(m, status, sizeof(status));
    constexpr int kLastReadoutY = 78;
    std::snprintf(line, sizeof(line), "STATUS: %s", status);
    drawText(fb, kMargin, kLastReadoutY, line, palColor(Pal::INK_DIM));
    drawPickAndVerdict(fb, v, kLastReadoutY);
}

}  // namespace

void drawMaintAction(Framebuffer& fb, const PetModel& m, const MaintActionView& v) {
    if (v.kind == MaintKind::Defrag) drawDefragAction(fb, m, v);
    else drawAvAction(fb, m, v);
}

void drawMaintProcess(Framebuffer& fb, MaintKind kind, float t) {
    drawHeaderBand(fb, kind == MaintKind::Defrag ? "DEFRAGMENTATION" : "ANTIVIRUS");
    if (kind == MaintKind::Defrag) drawDefragMap(fb, t);
    else drawAvMap(fb, t);
    drawText(fb, kMargin, 126,
             kind == MaintKind::Defrag ? "DEFRAGMENTING..." : "SCANNING...",
             palColor(Pal::INK));
    drawProgressBar(fb, kMargin, 144, kActiveW - 2 * kMargin, 12, t,
                    palColor(Pal::ACCENT));
}

void drawMaintOutcome(Framebuffer& fb, MaintKind kind, MaintOutcome outcome,
                      int fragRemoved, int bitsEarned) {
    const bool defrag = kind == MaintKind::Defrag;
    drawHeaderBand(fb, defrag ? "DEFRAGMENTATION" : "ANTIVIRUS");
    char line[40];
    const char* msg = line;
    Rgb565 col = palColor(Pal::CALM);
    if (outcome == MaintOutcome::Failed) {
        std::snprintf(line, sizeof(line), "%s FAILED  +%d FRAG", defrag ? "DEFRAG" : "AV",
                      kMaintFailPenalty);
        col = palColor(Pal::HOT);
    } else if (outcome == MaintOutcome::Partial) {
        // A played run that came up short still cleaned something, and says so in the
        // same words a full run does: the difference is the adjective and the number,
        // not a failure notice, because nothing failed.
        if (fragRemoved > 0) {
            std::snprintf(line, sizeof(line), "PARTIAL %s  -%d FRAG",
                          defrag ? "DEFRAG" : "SCAN", fragRemoved);
        } else {
            msg = defrag ? "NO FRAGMENTS SHOT.  NO CHANGE." : "NO BLOCKS PLACED.  NO CHANGE.";
            col = palColor(Pal::INK_DIM);
        }
    } else if (!defrag) {
        msg = "AV COMPLETE  SYSTEM CLEAN";
    } else {
        std::snprintf(line, sizeof(line), "DEFRAG COMPLETE  -%d FRAG", fragRemoved);
    }
    drawText(fb, kMargin, 100, msg, col);
    if (bitsEarned > 0) {
        std::snprintf(line, sizeof(line), "+%d BITS", bitsEarned);
        drawText(fb, kMargin, 116, line, palColor(Pal::ACCENT));
    }
}

}  // namespace mal
