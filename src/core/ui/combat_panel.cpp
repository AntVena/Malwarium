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

// What a move hits for. A wildcard has no power until it rolls, and says so with the panel's
// mark for a quantity not in play.
struct MovePower {
    char text[8];
    explicit MovePower(const MoveDef& m) {
        if (moveIsWildcard(m)) std::snprintf(text, sizeof(text), "-");
        else std::snprintf(text, sizeof(text), "%d", m.power);
    }
};

// A picker row's right-hand TAG, written into `buf`.
const char* pickerRowTag(const Combat& combat, const ExploitPicker::Row& row, char* buf,
                         size_t cap) {
    switch (row.band) {
        case ExploitBand::Move: {
            const MoveDef* m = combat.player().moves[row.index];
            std::snprintf(buf, cap, "%s %s", moveKindTag(m->kind), MovePower(*m).text);
            return buf;
        }
        case ExploitBand::Item:
            std::snprintf(buf, cap, "+%d HP", combat.exploitItem(row.index).heal);
            return buf;
        case ExploitBand::Lock: return "LOCK";
        case ExploitBand::Crew: {
            const CrewExploit& ce = combat.offeredCrewExploit();
            crewExploitLabel(buf, cap, ce.kind, ce.magnitude);
            return buf;
        }
    }
    return "";
}

// One row of the picker: a name, which gives way to the short tag at its right.
struct PickerRow {
    const char* name;
    const char* tag;
    Pal ink;
};
void drawPickerRow(Framebuffer& fb, int y, const PickerRow& r, bool sel, int beat) {
    if (sel) drawRowCursor(fb, 14, y, palColor(Pal::ACCENT));
    const int tagX = kActiveW - 24 - textWidth(r.tag);
    drawText(fb, tagX, y, r.tag, palColor(Pal::INK_DIM));
    const int room = tagX - kMargin - 24;
    if (room > 0)
        drawTextMarquee(fb, {24, y, room}, {r.name, palColor(r.ink)}, beat, scrollWhen(sel));
}

}  // namespace

// The Exploit picker's box. It lists the bands or one band's rows (ExploitPicker), windowed
// to kExploitPickerRows so it cannot reach the hint band however deep the bag is.
void drawExploitPicker(Framebuffer& fb, const Combat& combat, int beat) {
    const ExploitPicker& picker = combat.picker();
    const bool bands = picker.atBands();
    const ExploitBand band = picker.row(picker.cursor()).band;
    const int first = bands ? 0 : picker.bandFirst(band);
    const int n = bands ? picker.bandCount() : picker.bandRows(band);
    const int pick = bands ? picker.bandPick() : picker.cursor() - first;
    const int visible = n < kExploitPickerRows ? n : kExploitPickerRows;
    const int scrollTop = listScrollTop(pick, n, kExploitPickerRows);
    const int boxH = 22 + visible * 14;
    const int boxY = 40;
    fb.fillRect(8, boxY, kActiveW - 16, boxH, palColor(Pal::TRACK));
    drawText(fb, 16, boxY + 4, bands ? "EXPLOIT" : exploitBandName(band),
             palColor(Pal::INK));
    if (n > visible) {
        char nt[24];
        std::snprintf(nt, sizeof(nt), "%d/%d", pick + 1, n);
        drawText(fb, kActiveW - 16 - textWidth(nt), boxY + 4, nt,
                 palColor(Pal::INK_DIM));
    }
    for (int slot = 0; slot < visible; ++slot) {
        const int row = scrollTop + slot;
        const int y = boxY + 18 + slot * 14;
        const bool sel = row == pick;
        const Pal ink = sel ? Pal::ACCENT : Pal::INK;
        char tag[16];
        if (bands) {
            const ExploitBand b = picker.bandAt(row);
            std::snprintf(tag, sizeof(tag), "x%d", picker.bandRows(b));
            drawPickerRow(fb, y, {exploitBandName(b), tag, ink}, sel, beat);
            continue;
        }
        // A row the pet cannot read, or that a ransom has, is dim and HELD, not hidden: that there is one is no secret,
        // only which.
        const int at = first + row;
        char scrambled[32];
        const char* name = picker.label(at, scrambled, sizeof(scrambled));
        if (picker.legible(at))
            drawPickerRow(fb, y,
                          {name, pickerRowTag(combat, picker.row(at), tag, sizeof(tag)), ink}, sel,
                          beat);
        else
            drawPickerRow(fb, y, {name, picker.row(at).held ? "LOCKED" : "HELD", Pal::INK_DIM}, sel,
                          beat);
    }
}

namespace {

constexpr int kPanelSepH = 6;      // the hairline between the VS grid and the Exploits
constexpr int kPanelFooterGap = 3; // ahead of the KIT page's legend

// The stat panel's write head, which every row goes through. A row with no room is counted and
// not drawn. A MEASURING head draws nothing and leaves `y` where the page's rows end.
struct PanelCursor {
    enum class Pass : uint8_t { Measure, Draw };

    Framebuffer& fb;
    Pass pass;
    int textX, textR, floor, beat;
    int y = kCombatPanelFirstRow;
    int dropped = 0;

    // Whether to draw the next row here.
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
    void pair(int indent, const char* label, Pal lc, const char* value, Pal vc) {
        if (!place()) return;
        drawLabelValueIn(fb, {textX + indent, y, textR - textX - indent}, {label, palColor(lc)},
                         {value, palColor(vc)}, beat, Overflow::Clip);
        next();
    }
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
    // The word is beside the glyph for whoever has not learned the glyphs.
    int labelX = p.textX;
    if (tag.glyph) {
        drawSpriteTinted(p.fb, *tag.glyph, 0, p.textX, p.y, tag.glyphCol);
        labelX += tag.glyph->frameW + 3;
    }
    drawText(p.fb, labelX, p.y, tag.label, palColor(Pal::INK_DIM));
    // A dash, never a blank, which would look like a value the panel failed to report.
    const auto cell = [&p](int right, VsCell v) {
        const char* text = v.text[0] ? v.text : "-";
        drawText(p.fb, right - textWidth(text), p.y, text,
                 palColor(v.text[0] ? v.ink : Pal::INK_DIM));
    };
    cell(col1R, local);
    cell(col2R, rival);
    p.next();
}

// Each side's armed crew Exploit is a different one, so it is no row of the shared grid.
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

Pal healthInk(const Combatant& c) {
    return healthZone(c) == Zone::Critical ? Pal::HOT : Pal::INK;
}

// VS, the head-to-head. The grid's rows are in decision order, so a box that runs out loses the
// least of it.
void drawVsPage(PanelCursor& p, const CombatFrame& f) {
    const Combatant& pl = f.pl;
    const Combatant& en = f.en;
    drawVsRow(p, {nullptr, 0, ""}, {f.v.sides.localLabel, Pal::INK},
              {f.v.sides.rivalLabel, Pal::INK});
    const CombatVsGrid g = combatVsGrid(pl, en);
    for (int i = 0; i < g.n; ++i) {
        const auto& r = g.r[i];
        const bool health = r.kind == CombatVsKind::Health;
        drawVsRow(p, {combatVsGlyph(r.kind), combatVsColor(r.kind), r.tag},
                  {r.local, health ? healthInk(pl) : Pal::INK},
                  {r.rival, health ? healthInk(en) : Pal::INK});
    }
    if (pl.crewExploit.live() || en.crewExploit.live()) {
        p.sep();
        drawExploitRow(p, f.v.sides.localLabel, pl);
        drawExploitRow(p, f.v.sides.rivalLabel, en);
    }
}

// One of the rival's moves. Every row opens on a two-character gutter, marked or not, so the
// kinds and names stay in columns. The colour goes to a move being wound up, a hit already on
// its way, before one that can be won: that one still has its mark.
void drawKitRow(PanelCursor& p, const MoveDef& m, bool learnable, bool winding, bool held) {
    char name[44];
    std::snprintf(name, sizeof(name), "%s%s %s", learnable ? "+ " : "  ", moveKindTag(m.kind),
                  m.displayName);
    p.pair(0, name, winding ? Pal::WARN : learnable ? Pal::CALM : Pal::INK_DIM,
           held ? "LOCKED" : MovePower(m).text, held ? Pal::CALM : Pal::INK_DIM);
}

// KIT, what the RIVAL can do and what it is worth. The pet's own moves are on the A+C picker,
// and a boss's seven leave no room for them here.
void drawKitPage(PanelCursor& p, const CombatFrame& f) {
    const Combatant& en = f.en;
    char hp[20];
    std::snprintf(hp, sizeof(hp), "HP %d/%d", combatVitals(en).health, en.maxHealth);
    p.pair(0, f.v.sides.rivalLabel, Pal::INK, hp, healthInk(en));
    for (size_t i = 0; i < en.moves.size(); ++i)
        if (en.moves[i])
            drawKitRow(p, *en.moves[i], f.v.prizes.marked(i),
                       static_cast<int>(i) == en.channelMoveIdx,
                       static_cast<int>(i) == en.heldMoveIdx);
    // The Exploit the rival is CARRYING but has not fired (an arena rival arms its own).
    // The moment it waits for was on the bracket's match card, before the bout.
    if (en.autoExploit.label && !en.autoExploitFired)
        p.pair(16, en.autoExploit.label, Pal::ACCENT, crewExploitTag(en.autoExploit.kind),
               Pal::ACCENT);
    if (f.v.prizes.mask) {
        p.y += kPanelFooterGap;
        p.row(0, "+ WIN TO LEARN", Pal::CALM);
    }
}

}  // namespace

// Stat panel (B cycles: closed, VS, KIT, closed; kCombatStatPages says what each is for), 24
// characters wide, which gates hold the content of these rows to.
//
// It hangs from a fixed top with its floor cut to the page, so a status arriving mid-fight
// extends it downward and no row already drawn moves.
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
    fb.fillRect(textX, kCombatPanelTop + 14, textR - textX, 1, palColor(Pal::PAPER));

    // A page too deep for the box gives its last line to saying how much is missing.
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
