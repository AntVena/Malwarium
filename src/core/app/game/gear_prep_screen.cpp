#include "core/app/game/gear_prep_screen.h"

#include <cstdio>

#include "core/app/operator.h"
#include "core/content/defs.h"
#include "core/content/effect_text.h"
#include "core/model/inventory.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// Two lines a row: the row's name with its setting on the right, and under it what the
// setting means right now. An item name is too long to share a line with its slot's name.
constexpr int kTop = 32;
constexpr int kPitch = 2 * kLineH + 4;
constexpr int kValueX = 24;

GearSlot slotOf(GearPrepRow r) { return r == GearPrepRow::Start ? GearSlot::Start : GearSlot::Device; }

const char* pickWord(GearPickKind k) {
    switch (k) {
        case GearPickKind::None: return "NONE";
        case GearPickKind::Best: return "BEST";
        case GearPickKind::Item: return "SET";
    }
    return "";
}

struct RowText {
    char name[16] = "";
    const char* setting = nullptr;   // right of the name; nullptr for none
    bool settingOn = false;          // ACCENT for a live switch, the word carries it too
    char value[32] = "";
};

// One zone's gear as the host holds it: what every row below reads.
struct GearView {
    const GearPrepHost& host;
    int zone;
    const EndlessGearWords& words() const { return kEndlessZones[zone]->gear; }
    const GearLoadout& loadout() const { return host.operatorRecord().gear[zone]; }
    const ItemDef* item(GearSlot s) const { return host.gearPickItem(zone, s); }
};

RowText slotRow(const GearView& v, GearSlot s) {
    RowText t;
    std::snprintf(t.name, sizeof(t.name), "%s",
                  s == GearSlot::Start ? v.words().startGear : v.words().deviceGear);
    const GearPick& p = v.loadout().pick(s);
    t.setting = pickWord(p.kind);
    // An Item pick that has run out still names its item, at x0, so the player sees why
    // nothing will arm.
    const ItemDef* d = p.kind == GearPickKind::Item ? p.item : v.item(s);
    if (p.kind == GearPickKind::None)
        std::snprintf(t.value, sizeof(t.value), "NOTHING ARMED");
    else if (d)
        std::snprintf(t.value, sizeof(t.value), "%s x%d", d->displayName,
                      v.host.inventory().count(d->id));
    else
        std::snprintf(t.value, sizeof(t.value), "NONE HELD");
    return t;
}

RowText rowText(const GearView& v, GearPrepRow r) {
    RowText t;
    switch (r) {
        case GearPrepRow::Go: {
            std::snprintf(t.name, sizeof(t.name), "%s NOW", v.words().verb);
            const char* start = v.item(GearSlot::Start) ? v.words().startGear : nullptr;
            const char* device = v.item(GearSlot::Device) ? v.words().deviceGear : nullptr;
            if (start && device)
                std::snprintf(t.value, sizeof(t.value), "ARMS %s + %s", start, device);
            else if (start || device)
                std::snprintf(t.value, sizeof(t.value), "ARMS THE %s", start ? start : device);
            else
                std::snprintf(t.value, sizeof(t.value), "NOTHING ARMED");
            return t;
        }
        case GearPrepRow::Start: return slotRow(v, GearSlot::Start);
        case GearPrepRow::Device: return slotRow(v, GearSlot::Device);
        case GearPrepRow::AutoRestart: {
            const bool on = v.loadout().autoRestart;
            std::snprintf(t.name, sizeof(t.name), "%s", v.words().autoRestart);
            t.setting = on ? "ON" : "OFF";
            t.settingOn = on;
            std::snprintf(t.value, sizeof(t.value), "%s",
                          on ? "A LOSS STARTS AGAIN" : "A LOSS ENDS IT");
            return t;
        }
    }
    return t;
}

// What the focused row does, at length, between the rows and the hint band.
void drawFocusNote(Framebuffer& fb, const GearView& v, GearPrepRow r, int top) {
    const int maxLines = (kActiveH - kHintBandH - top) / kLineH;
    const ItemDef* d = (r == GearPrepRow::Start || r == GearPrepRow::Device)
                           ? v.item(slotOf(r)) : nullptr;
    if (d) {
        const EffectText t = effectText(*d);
        drawTextWrapped(fb, {kMargin, top, kActiveW - 2 * kMargin, kLineH, maxLines},
                        {t.c_str(), palColor(Pal::INK_DIM)});
        return;
    }
    const char* note = "";
    switch (r) {
        case GearPrepRow::Go:
            note = "Arms the loadout below and goes. It stands for every run after.";
            break;
        case GearPrepRow::Start:
        case GearPrepRow::Device:
            note = "B steps the pick: none, the best you hold, then each item held.";
            break;
        case GearPrepRow::AutoRestart:
            note = "After a loss the next run starts by itself, with this loadout.";
            break;
    }
    drawTextWrapped(fb, {kMargin, top, kActiveW - 2 * kMargin, kLineH, maxLines},
                    {note, palColor(Pal::INK_DIM)});
}

}  // namespace

void GearPrepScreen::stepList(const GearPrepHost&, int dir) {
    row_ = stepRow(row_, kGearPrepRows, dir);
}

void GearPrepScreen::onButton(GearPrepHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::A) {
        row_ = stepRow(row_, kGearPrepRows, +1);
    } else if (ev.button == Button::B) {
        switch (static_cast<GearPrepRow>(row_)) {
            case GearPrepRow::Go: host.goWithLoadout(zone_); break;
            case GearPrepRow::Start: host.cycleGearPick(zone_, GearSlot::Start); break;
            case GearPrepRow::Device: host.cycleGearPick(zone_, GearSlot::Device); break;
            case GearPrepRow::AutoRestart: host.toggleAutoRestart(zone_); break;
        }
    } else if (ev.button == Button::C) {
        host.leaveGearPrep(backTo_);
    }
}

void GearPrepScreen::draw(Framebuffer& fb, const GearPrepHost& host) const {
    const GearView v{host, zone_};
    char line[32];
    std::snprintf(line, sizeof(line), "%s PREP", v.words().verb);
    drawHeaderBand(fb, line);
    for (int i = 0; i < kGearPrepRows; ++i) {
        const RowText t = rowText(v, static_cast<GearPrepRow>(i));
        const int y = kTop + i * kPitch;
        const bool focused = i == row_;
        if (focused) {
            fb.fillRect(4, y - 3, kActiveW - 8, kPitch - 2, palColor(Pal::TRACK));
            drawRowCursor(fb, kMargin, y, palColor(Pal::ACCENT));
        }
        drawText(fb, 24, y, t.name, palColor(focused ? Pal::INK : Pal::INK_DIM));
        if (t.setting)
            drawTextRight(fb, y, t.setting, palColor(t.settingOn ? Pal::ACCENT : Pal::INK_DIM));
        drawText(fb, kValueX, y + kLineH, t.value, palColor(Pal::INK_DIM));
    }
    const GearPrepRow focused = static_cast<GearPrepRow>(row_);
    drawFocusNote(fb, v, focused, kTop + kGearPrepRows * kPitch + 2);
    std::snprintf(line, sizeof(line), "A NEXT  B %s  C BACK",
                  focused == GearPrepRow::Go ? v.words().verb : "CHANGE");
    drawHintBand(fb, line);
}

}  // namespace mal
