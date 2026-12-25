#include "core/ui/stat_points_screen.h"

#include <cstdio>

#include "core/content/defs.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {
// The two stat pickers' purpose lines: the whole action spelled out in text rather than
// implied by the cursor.
void drawPurpose(Framebuffer& fb, const char* first, const char* second) {
    drawText(fb, kMargin, 30, first, palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 42, second, palColor(Pal::INK_DIM));
}

// One stat of either picker: its word, and what it has to say opposite. A row the step
// cannot use is dim and never takes the cursor.
struct StatRow {
    int stat;
    const char* readout;
    bool eligible;
};
void drawStatRow(Framebuffer& fb, const StatRow& r, RowFocus focus) {
    const int y = 66 + r.stat * 22;
    const Rgb565 c = palColor(r.eligible ? Pal::INK : Pal::INK_DIM);
    if (r.eligible && focus == RowFocus::Focused)
        drawRowCursor(fb, kMargin, y, palColor(Pal::ACCENT));
    drawText(fb, kMargin + 12, y, levelStatWord(r.stat), c);
    drawTextRight(fb, y, r.readout, c);
}
}  // namespace

void drawRollbackPicker(Framebuffer& fb, const int points[4], int cursor) {
    drawHeaderBand(fb, "ROLLBACK");
    drawPurpose(fb, "SHED 1 STAT (-1 LVL) TO", "RE-ROLL IT");

    for (int i = 0; i < 4; ++i) {
        const bool eligible = points[i] > 0;
        char pts[12] = "";
        if (eligible) std::snprintf(pts, sizeof(pts), "+%d", points[i]);
        drawStatRow(fb, {i, eligible ? pts : "CAN'T REDUCE", eligible}, rowFocus(i, cursor));
    }

    drawHintBand(fb, "A NEXT  B SHED  C CANCEL");
}

void drawRepartitionPicker(Framebuffer& fb, const int points[4], int cursor, int from) {
    const bool picking = from < 0;            // step one: which stat gives the point up
    drawHeaderBand(fb, "REPARTITION");
    // The purpose lines also carry the STEP, which is the one thing a two-step picker has to
    // say and a four-row list cannot show on its own.
    char head[32];
    const char* title = "MOVE 1 EARNED POINT";
    if (!picking) {
        std::snprintf(head, sizeof(head), "FROM %s -1", levelStatWord(from));
        title = head;
    }
    drawPurpose(fb, title, picking ? "PICK WHAT PAYS FOR IT" : "PICK WHERE IT GOES");

    for (int i = 0; i < 4; ++i) {
        // What counts as a legal row changes with the step. Taking a point needs one to
        // take (the Rollback rule); RECEIVING one has no such bar: a stat sitting at
        // zero is exactly the one an operator reaches for this item to fill.
        const bool eligible = picking ? points[i] > 0 : i != from;
        const bool sel = (i == cursor);

        // The right column is the readout, and at the TO step it shows the TRADE rather
        // than a state: the two rows the commit would change each read `now>after`, so
        // the cost and the gain are both on screen before B is pressed.
        char val[12];
        const char* readout = val;
        if (!picking && i == from) {
            std::snprintf(val, sizeof(val), "%d>%d", points[i], points[i] - 1);
        } else if (!picking && sel) {
            std::snprintf(val, sizeof(val), "%d>%d", points[i], points[i] + 1);
        } else if (eligible) {
            std::snprintf(val, sizeof(val), "+%d", points[i]);
        } else {
            readout = "NONE TO MOVE";   // FROM step only: nothing on this stat to pick up
        }
        drawStatRow(fb, {i, readout, eligible}, rowFocus(i, cursor));
    }

    const char* hint = picking ? "A NEXT  B FROM  C CANCEL" : "A NEXT  B MOVE  C BACK";
    drawHintBand(fb, hint);
}

}  // namespace mal
