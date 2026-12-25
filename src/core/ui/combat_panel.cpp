// combat_panel.cpp: the two boxes the fight lays over its own stage: the A+C Exploit picker
// and the B stat panel's VS and KIT pages.
#include <algorithm>
#include <cstdio>

#include "core/model/combat.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/ui/combat_frame.h"
#include "core/ui/theme.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// A level-2 picker row's right-hand TAG, written into `buf`. `i` is the real flat row.
const char* overrideRowTag(const Combat& combat, int i, char* buf, size_t cap) {
    const int moveN = combat.overrideMoveCount();
    const auto& items = combat.overrideItems();
    const int itemN = static_cast<int>(items.size());
    const int lockN = combat.overrideLockCount();
    if (i < moveN) {                              // a move row
        const MoveDef* m = combat.player().moves[i];
        // The kind AND the power. What an operator is deciding here is which move to
        // spend the turn on, and the two questions that answers are what KIND of thing
        // it is and how hard it hits. A wildcard becomes whatever it rolls and so has no
        // power to print; it takes the same dash the KIT page uses for a quantity not in
        // play.
        if (moveIsWildcard(*m))
            std::snprintf(buf, cap, "%s -", moveKindTag(m->kind));
        else
            std::snprintf(buf, cap, "%s %d", moveKindTag(m->kind), m->power);
        return buf;
    }
    if (i < moveN + itemN) {                      // a USE-ITEM row
        std::snprintf(buf, cap, "+%d HP", items[i - moveN].heal);
        return buf;
    }
    // A LOCK row is tagged as what committing does rather than as what the move is: the
    // kind tag is already on its own row above, and what an operator is deciding here is
    // whether to stop rolling.
    if (i < moveN + itemN + lockN) return "LOCK";
    const CrewExploit& ce = combat.overrideCrew();   // the crew Exploit row
    crewExploitLabel(buf, cap, ce.kind, ce.magnitude);
    return buf;
}

}  // namespace

// Override picker overlay. TWO LEVELS (Combat::overrideAtBands). Level 1 lists the bands
// this fight has (moves, combat-usable items, the metamorphic LOCK rows, the crew
// Exploit) and is never more than four rows. Level 2 lists one band's rows, windowed to
// kOverridePickerRows so the box cannot reach the hint band however deep the bag is. The
// cursor is `overridePick` (a flat row index) inside a band and `overrideBandPick` on the
// band list.
void drawOverridePicker(Framebuffer& fb, const Combat& combat, int beat) {
    const bool bands = combat.overrideAtBands();
    // What the box is listing right now, and where in it the cursor sits. At level 2
    // the rows are one band's contiguous run, so `first` shifts every index below
    // into the flat list the commit path reads.
    const OverrideBand band = combat.overrideBandOf(combat.overridePick());
    const int first = bands ? 0 : combat.overrideBandFirst(band);
    const int n = bands ? combat.overrideBandCount() : combat.overrideBandRows(band);
    const int pick = bands ? combat.overrideBandPick() : combat.overridePick() - first;
    const int visible = n < kOverridePickerRows ? n : kOverridePickerRows;
    const int scrollTop = listScrollTop(pick, n, kOverridePickerRows);
    const int boxH = 22 + visible * 14;
    const int boxY = 40;
    fb.fillRect(8, boxY, kActiveW - 16, boxH, palColor(Pal::TRACK));
    // The title names the LEVEL: the picker itself over the band list, the band
    // itself over its rows. A band whose rows outrun the window carries the cursor's
    // place in it, the same readout the MODS and MOVE pickers put there: without it
    // a windowed list gives no sign there is more of it.
    drawText(fb, 16, boxY + 4, bands ? "EXPLOIT" : overrideBandName(band),
             palColor(Pal::INK));
    if (n > visible) {
        char nt[24];
        std::snprintf(nt, sizeof(nt), "%d/%d", pick + 1, n);
        drawText(fb, kActiveW - 16 - textWidth(nt), boxY + 4, nt,
                 palColor(Pal::INK_DIM));
    }
    // Every row here is the same shape: a NAME from content, and a short fixed TAG
    // right-aligned inside the box. So the name yields to the tag, travelling inside
    // what's left of the row while it's the focused one and clipped when it isn't. A
    // crew Exploit's name is the longest thing this list ever shows.
    auto pickerRow = [&](int y, const char* name, Rgb565 nameCol, const char* tag,
                         bool sel) {
        const int tagX = kActiveW - 24 - textWidth(tag);
        drawText(fb, tagX, y, tag, palColor(Pal::INK_DIM));
        const int room = tagX - kMargin - 24;
        if (room > 0) drawTextMarquee(fb, {24, y, room}, {name, nameCol}, beat, scrollWhen(sel));
    };
    for (int slot = 0; slot < visible && scrollTop + slot < n; ++slot) {
        const int row = scrollTop + slot;              // index within what is listed
        const int y = boxY + 18 + slot * 14;
        const bool sel = row == pick;
        if (sel) drawRowCursor(fb, 14, y, palColor(Pal::ACCENT));
        const Rgb565 nameC = sel ? palColor(Pal::ACCENT) : palColor(Pal::INK);
        if (bands) {                                  // level 1: a band row
            // The tag is the band's DEPTH, uniformly. Giving the crew band its
            // Exploit's tag instead would put two kinds of fact in one column.
            const OverrideBand b = combat.overrideBandAt(row);
            char tag[8];
            std::snprintf(tag, sizeof(tag), "x%d", combat.overrideBandRows(b));
            pickerRow(y, overrideBandName(b), nameC, tag, sel);
            continue;
        }
        // DISPLAY row -> the real flat row. Identity unless a scramble holds, in
        // which case the list the operator is looking at is not the list Combat
        // commits against (Combat::overrideRealRow).
        const int disp = first + row;
        // A row the pet cannot read is drawn dim and tagged, not hidden: the shape of
        // the list is not the secret, which of its rows is which is. Dual-coded, so
        // the tag says HELD and the colour is only emphasis.
        const bool held = !combat.overrideRowLegible(disp);
        char scrambled[32];
        const char* label = combat.overrideRowLabel(disp, scrambled, sizeof(scrambled));
        char tag[16];
        pickerRow(y, label, held ? palColor(Pal::INK_DIM) : nameC,
                  held ? "HELD"
                       : overrideRowTag(combat, combat.overrideRealRow(disp), tag,
                                        sizeof(tag)),
                  sel);
    }
}

namespace {

// The stat panel's write head. Every row goes through it, and every row can DECLINE to
// draw: a fight with enough going on to overflow the box must lose its last line rather
// than overprint the fight underneath it.
//
// The same page run through a MEASURING head draws nothing and leaves `y` where its rows
// end, which is how the box is cut to a page before the page is drawn.
constexpr int kPanelSepH = 6;      // the hairline between the VS grid and the Exploits
constexpr int kPanelFooterGap = 3; // ahead of the KIT page's legend
struct PanelCursor {
    enum class Pass : uint8_t { Measure, Draw };

    Framebuffer& fb;
    Pass pass;
    int textX, textR, floor, beat;
    int y = kCombatPanelFirstRow;
    int dropped = 0;

    // Whether to draw the next row here. A row with nowhere to go is counted, and a
    // measured one only takes its room.
    bool place() {
        if (pass == Pass::Measure) next();
        else if (y + kFontH > floor) ++dropped;
        else return true;
        return false;
    }
    void next() { y += kCombatPanelPitch; }
    void row(int indent, const char* s, Pal col) {
        if (!place()) return;
        drawText(fb, textX + indent, y, s, palColor(col));
        next();
    }
    // A name/value pair inside the PANEL's own margins: drawLabelValue anchors to the
    // screen's, which would hang the value outside this box.
    void pair(int indent, const char* label, Pal lc, const char* value, Pal vc) {
        if (!place()) return;
        drawLabelValueIn(fb, {textX + indent, y, textR - textX - indent}, {label, palColor(lc)},
                         {value, palColor(vc)}, beat, Overflow::Clip);
        next();
    }
    // The hairline between the two fighters' blocks: the same inset rule the header
    // draws, so "these rows belong to that name" is stated by the same mark on both
    // pages rather than by a gap the eye has to measure.
    void sep() {
        if (pass == Pass::Draw && y + 2 < floor)
            fb.fillRect(textX, y + 2, textR - textX, 1, palColor(Pal::PAPER));
        y += kPanelSepH;
    }
};

// One VS row: a tag, then each fighter's value for it.
struct VsTag {
    const SpriteData* glyph;
    Rgb565 glyphCol;
    const char* label;
};
struct VsCell {
    const char* text;
    Pal ink;
};
void drawVsRow(PanelCursor& p, const VsTag& tag, VsCell local, VsCell rival) {
    if (!p.place()) return;
    const int col2R = p.textR;                    // the rival's column, hard right
    const int col1R = p.textR - 9 * kFontAdvance; // ...and the local pet's
    // The glyph is the quick read and the WORD beside it is what makes the row readable
    // to someone who has not learned the glyphs. Without art the word takes the glyph's
    // place, so a missing master still leaves a labelled row.
    int labelX = p.textX;
    if (tag.glyph) {
        drawSpriteTinted(p.fb, *tag.glyph, 0, p.textX, p.y, tag.glyphCol);
        labelX += tag.glyph->frameW + 3;
    }
    drawText(p.fb, labelX, p.y, tag.label, palColor(Pal::INK_DIM));
    // A dash, never a blank: a fighter that is not stunned and a stun the panel failed
    // to report must not look the same.
    const auto cell = [&p](int right, VsCell v) {
        const char* text = v.text[0] ? v.text : "-";
        drawText(p.fb, right - textWidth(text), p.y, text,
                 palColor(v.text[0] ? v.ink : Pal::INK_DIM));
    };
    cell(col1R, local);
    cell(col2R, rival);
    p.next();
}

// The armed crew Exploit is the one thing that cannot be a shared VS row: each side
// carries a DIFFERENT one, so the tag is per-fighter and there is no column for it to
// live in. It gets a line of its own, under the grid.
void drawExploitRow(PanelCursor& p, const char* who, const Combatant& c) {
    if (!c.crewExploit.live()) return;
    if (!p.place()) return;
    char ce[16];
    crewExploitLabel(ce, sizeof(ce), c.crewExploit.kind, c.crewExploit.count());
    char line[40];
    std::snprintf(line, sizeof(line), "%s  %s", who, ce);
    drawText(p.fb, p.textX, p.y, line, palColor(Pal::ACCENT));
    p.next();
}

// VS, the head-to-head. One grid, built by combatVsGrid. The rows it emits are already in
// decision order, so a box that runs out loses the least of it.
void drawVsPage(PanelCursor& p, const CombatFrame& f) {
    const Combatant& pl = f.pl;
    const Combatant& en = f.en;
    // Whose column is whose, in the operator's own captions for the two seats.
    drawVsRow(p, {nullptr, 0, ""}, {f.v.sides.localLabel, Pal::INK},
              {f.v.sides.rivalLabel, Pal::INK});
    const CombatVsGrid g = combatVsGrid(pl, en);
    for (int i = 0; i < g.n; ++i) {
        // Health is the only row carrying a zone: a fighter in the Critical band is the
        // one fact here that changes what you do next.
        const bool hp = g.r[i].kind == CombatVsKind::Health;
        const bool lCrit = hp && healthZone(pl) == Zone::Critical;
        const bool rCrit = hp && healthZone(en) == Zone::Critical;
        drawVsRow(p, {combatVsGlyph(g.r[i].kind), combatVsColor(g.r[i].kind), g.r[i].tag},
                  {g.r[i].local, lCrit ? Pal::HOT : Pal::INK},
                  {g.r[i].rival, rCrit ? Pal::HOT : Pal::INK});
    }
    if (pl.crewExploit.live() || en.crewExploit.live()) {
        p.sep();
        drawExploitRow(p, f.v.sides.localLabel, pl);
        drawExploitRow(p, f.v.sides.rivalLabel, en);
    }
}

// KIT, what the RIVAL can do and what it is worth. The rival's list ONLY: the pet's own
// moves are on the A+C command picker, which is where they are chosen from and where
// their powers are already read. A boss fields up to seven moves, so both lists together
// would overrun the panel and drop the rival's last rows, the ones a player opened this
// page for.
void drawKitPage(PanelCursor& p, const CombatFrame& f) {
    const Combatant& en = f.en;
    // Who the block belongs to, as the operator's own caption for the seat.
    char hp[20];
    std::snprintf(hp, sizeof(hp), "HP %d/%d", combatVitals(en).health, en.maxHealth);
    const bool crit = healthZone(en) == Zone::Critical;
    p.pair(0, f.v.sides.rivalLabel, Pal::INK, hp, crit ? Pal::HOT : Pal::INK);
    for (size_t i = 0; i < en.moves.size(); ++i) {
        const MoveDef* m = en.moves[i];
        if (!m) continue;
        // Every row opens with a two-character GUTTER, marked or not, so the kind tags
        // and the names beneath them stay in columns instead of stepping in and out by
        // whether a row happens to be a prize. A marker that moved the text it marks
        // would cost more legibility than it bought.
        //
        // The mark is a glyph rather than a word for width: the row already carries a
        // kind tag, a name and a number inside 24 characters. The legend below is where
        // the word goes, once, instead of on every row.
        const bool learnable = f.v.prizes.marked(i);
        char name[44];
        std::snprintf(name, sizeof(name), "%s%s %s", learnable ? "+ " : "  ",
                      moveKindTag(m->kind), m->displayName);
        char pw[8];
        // A wildcard row becomes whatever it rolls, so it HAS no power to print, and a
        // number here would be the one readout on this page that lies. The dash is the
        // same mark the VS page uses for a quantity not in play.
        if (moveIsWildcard(*m)) std::snprintf(pw, sizeof(pw), "-");
        else std::snprintf(pw, sizeof(pw), "%d", m->power);
        // The move it is CHANNELLING is the one thing here that is not a standing fact,
        // and the most urgent: a wind-up is a hit already on its way. It takes the colour
        // when a row is both, which costs the prize nothing: the gutter mark is a
        // separate channel and is still there to be read.
        const bool winding = static_cast<int>(i) == en.channelMoveIdx;
        const Pal nameCol = winding     ? Pal::WARN
                            : learnable ? Pal::CALM
                                        : Pal::INK_DIM;
        // No row indent: the gutter IS the indent setting these under the name above,
        // and paying for both would spend two characters of a 24-character line saying
        // one thing.
        p.pair(0, name, nameCol, pw, Pal::INK_DIM);
    }
    // The Exploit the rival is CARRYING but has not fired (an arena rival arms its own).
    // The moment it waits for was on the bracket's match card, before the bout.
    if (en.autoExploit.label && !en.autoExploitFired)
        p.pair(16, en.autoExploit.label, Pal::ACCENT, crewExploitTag(en.autoExploit.kind),
               Pal::ACCENT);
    // What the gutter mark means, spelt out once under the list that uses it, and only
    // when something is marked, so the line answers a question the page has just raised
    // rather than standing as chrome.
    if (f.v.prizes.mask) {
        p.y += kPanelFooterGap;            // a footer of the list, not a row in it
        p.row(0, "+ WIN TO LEARN", Pal::CALM);
    }
}

}  // namespace

// Stat panel (B cycles: closed -> VS -> KIT -> closed). A live readout, boxed over the
// sprites so the always-on chrome stays clean. What each page is FOR is on
// kCombatStatPages in the header.
//
// THE PANEL IS 24 CHARACTERS WIDE, and everything is laid out against that number rather
// than a generous snprintf buffer. A row that outgrows it does not fail loudly (the
// marquee scrolls it), so the budget is held by gates over the content that reaches these
// rows. The token half WRAPS; the rest is columns.
//
// The box hangs from a FIXED TOP and its floor is cut to what the page has to say, capped
// at kCombatPanelBottom. Anchoring the top stops the box moving under a reader: the
// heading, the rule and every row already drawn stay put, and a status arriving mid-fight
// extends the FLOOR downward, where the new row was going anyway. The cap is sized to the
// deepest boss kit the ladder fields, held by test_combat_kit_page_holds_the_widest_boss;
// a shorter page stops there rather than drawing air over the stage.
void drawStatPanel(Framebuffer& fb, const CombatFrame& f) {
    const CombatView& v = f.v;
    const bool vs = v.statPage == 1;
    const int textX = 16, textR = kActiveW - 16;
    const auto page = [&](PanelCursor p) {
        if (vs) drawVsPage(p, f);
        else drawKitPage(p, f);
        return p;
    };
    // Where the last row's glyphs stop if every row is drawn, and the floor under them.
    const int rowsEnd = page({fb, PanelCursor::Pass::Measure, textX, textR, 0, v.beat}).y -
                        (kCombatPanelPitch - kFontH);
    const int boxBottom = std::min(kCombatPanelBottom, rowsEnd + 3);
    fb.fillRect(8, kCombatPanelTop, kActiveW - 16, boxBottom - kCombatPanelTop,
                palColor(Pal::TRACK));
    char head[16];
    std::snprintf(head, sizeof(head), "%s %d/%d", vs ? "VS" : "KIT", v.statPage,
                  kCombatStatPages);
    drawText(fb, textX, kCombatPanelTop + 4, head, palColor(Pal::INK));
    drawButtonHint(fb, textR - textWidth("B NEXT"), kCombatPanelTop + 4, "B NEXT",
                   palColor(Pal::INK_DIM));
    fb.fillRect(textX, kCombatPanelTop + 14, textR - textX, 1, palColor(Pal::PAPER));

    // Nothing may vanish without saying so: a row that could not be drawn is a fact the
    // operator cannot see, and a panel that simply stopped would look exactly like a fighter
    // with nothing left to report. A page too deep for the box gives its last line to saying
    // how much is missing, so the count never lands on top of a row.
    const bool tooDeep = rowsEnd > boxBottom;
    const int floor = boxBottom - (tooDeep ? kCombatPanelPitch : 0);
    const int dropped = page({fb, PanelCursor::Pass::Draw, textX, textR, floor, v.beat}).dropped;
    if (dropped > 0) {
        char more[24];
        std::snprintf(more, sizeof(more), "+%d MORE", dropped);
        drawText(fb, textX, boxBottom - kFontH, more, palColor(Pal::WARN));
    }
}

} // namespace mal
