#include "core/ui/cfg_pickers.h"

#include <cstdio>

#include "core/is_index.h"
#include "tunables.h"
#include "core/content/content_backgrounds.h"   // the rows the BACKGROUND picker lists
#include "core/content/content_themes.h"        // ...and the rows the THEME picker does
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/expl_rows.h"
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

// A picker row's standing, drawn as the word on its right and the colour of the row.
// Something not earned yet is LOCKED, whatever else it is.
enum class Standing : uint8_t { Open, Active, Locked };
Standing standingOf(bool locked, bool active) {
    return locked ? Standing::Locked : active ? Standing::Active : Standing::Open;
}
InkedText standingInk(Standing s, const char* text) {
    return {text, palColor(s == Standing::Locked   ? Pal::INK_DIM
                           : s == Standing::Active ? Pal::ACCENT
                                                   : Pal::INK)};
}
InkedText standingTag(Standing s) {
    return standingInk(s, s == Standing::Locked   ? "LOCKED"
                          : s == Standing::Active ? "ACTIVE"
                                                  : "");
}

// One choice: its name, and what it is in place of, on the plate while it has the cursor.
void choiceRow(Framebuffer& fb, int y, const char* name, Standing standing, RowFocus focus,
               int beat = 0) {
    if (focus == RowFocus::Focused) drawFocusPlate(fb, y - 2, 20, y + 4);
    drawLabelValue(fb, 24, y + 4, standingInk(standing, name), standingTag(standing), beat,
                   scrollWhen(focus));
}

constexpr int kChoicePitch = 24;
template <typename NameOf>
void choiceRows(Framebuffer& fb, int top, int n, int pick, int current, NameOf nameOf) {
    for (int i = 0; i < n; ++i)
        choiceRow(fb, top + i * kChoicePitch, nameOf(i), standingOf(false, i == current),
                  rowFocus(i, pick));
}

}  // namespace

const char* uiModeName(UiMode m) {
    switch (m) {
        case UiMode::IconsLabel: return "ICONS+LABEL";
        case UiMode::IconsOnly: return "ICONS ONLY";
        case UiMode::TextOnly: return "TEXT ONLY";
    }
    return "?";
}

namespace {

// A theme painted in itself: its own paper as the plate, then the five values that decide
// what a screen looks like on top of it. Ink, the focus accent, and the calm/warn/hot
// ladder in its order. The plate is ruled in the LIVE theme's ink-dim so its edge reads
// even when the row being offered is the one already applied and its paper matches the
// screen it is drawn on.
void drawSwatches(Framebuffer& fb, int x, int y, int theme, Standing standing) {
    constexpr Pal kSwatch[] = {Pal::INK, Pal::ACCENT, Pal::CALM, Pal::WARN, Pal::HOT};
    constexpr int kSwatchW = 8, kSwatchGap = 2, kPad = 4;
    constexpr int kSwatches = static_cast<int>(sizeof(kSwatch) / sizeof(kSwatch[0]));
    constexpr int kPlateW = kSwatches * kSwatchW + (kSwatches - 1) * kSwatchGap + 2 * kPad;
    fb.fillRect(x - 1, y - 1, kPlateW + 2, 12, palColor(Pal::INK_DIM));
    fb.fillRect(x, y, kPlateW, 10, palColorIn(theme, Pal::PAPER));
    for (int i = 0; i < kSwatches; ++i)
        fb.fillRect(x + kPad + i * (kSwatchW + kSwatchGap), y + 2, kSwatchW, 6,
                    palColorIn(theme, kSwatch[i]));
    // A locked row is struck through its own swatches: a shape, not a shade, so a
    // grayscale screenshot still says which sets are out of reach.
    if (standing == Standing::Locked)
        for (int dash = x; dash < x + kPlateW; dash += 2)
            fb.fillRect(dash, y + 4, 1, 2, palColor(Pal::INK_DIM));
}

}  // namespace

void drawThemePicker(Framebuffer& fb, int pick, int equipped, uint32_t unlockedMask) {
    drawHeaderBand(fb, "THEME");
    if (!isIndex(pick, kThemeCount)) pick = 0;
    // One line of copy, belonging to whichever row is FOCUSED: the same shape the
    // BACKGROUND picker uses, and what makes walking the locked rows worth doing.
    drawText(fb, kMargin, 30, kThemes[pick].earnedBy, palColor(Pal::INK_DIM));

    // Taller rows than a settings list because each carries two lines: what the set is
    // called, and what it looks like. Its own pitch and its own visible count, both
    // named here rather than borrowed from layout.h, since neither is the grid's.
    constexpr int kThemeRowH = 30;
    constexpr int kThemeTop = 46;
    constexpr int kThemeVisible = (kActiveH - kHintBandH - kThemeTop) / kThemeRowH;

    const int scrollTop = listScrollTop(pick, kThemeCount, kThemeVisible);
    for (int v = 0; v < kThemeVisible && scrollTop + v < kThemeCount; ++v) {
        const int r = scrollTop + v;
        const int y = kThemeTop + v * kThemeRowH;
        const bool locked = (unlockedMask & (1u << r)) == 0;
        if (r == pick) drawFocusPlate(fb, y, kThemeRowH - 4, y + 4);
        const Standing standing = standingOf(locked, r == equipped);
        drawLabelValue(fb, 22, y + 3, standingInk(standing, kThemes[r].name),
                       standingTag(standing), /*beat=*/0, Overflow::Clip);

        drawSwatches(fb, 22, y + 15, palThemeByName(kThemes[r].palette), standing);
    }

    drawScrollbar(fb, kThemeTop, kThemeVisible * kThemeRowH, kThemeCount, scrollTop, kThemeVisible);
    drawHintBand(fb, "A NEXT  B SET  C BACK");
}

void drawBackgrounds(Framebuffer& fb, int pick, uint32_t ownedMask, int equipped,
                     int beat) {
    drawHeaderBand(fb, "BACKGROUND");

    // One line of copy, and it belongs to whichever row is FOCUSED, which is what lets
    // the list carry a table's worth of rows without a hint per row, and what makes
    // walking the locked ones worth doing. AUTO's line says what AUTO does; every other
    // row's is its own `earnedBy`.
    const char* why = "MATCHES YOUR PET";
    if (pick > 0 && pick <= kBackgroundCount) why = kBackgrounds[pick - 1].earnedBy;
    drawText(fb, kMargin, 30, why, palColor(Pal::INK_DIM));

    const int rows = kBackgroundCount + 1;              // AUTO, then the table
    const int scrollTop = listScrollTop(pick, rows, kVisibleRows);
    for (int v = 0; v < kVisibleRows && scrollTop + v < rows; ++v) {
        const int r = scrollTop + v;
        const int y = 46 + v * 22;
        const bool locked = r > 0 && (ownedMask & (1u << (r - 1))) == 0;
        const char* name = r == 0 ? "AUTO" : kBackgrounds[r - 1].name;
        choiceRow(fb, y, name, standingOf(locked, r == equipped), rowFocus(r, pick), beat);
    }

    drawScrollbar(fb, 44, kVisibleRows * 22, rows, scrollTop, kVisibleRows);
    drawHintBand(fb, "A NEXT  B USE  C BACK");
}

void drawUiModeToggle(Framebuffer& fb, int pick, UiMode current) {
    drawHeaderBand(fb, "UI MODE");
    static constexpr UiMode kModes[] = {UiMode::IconsLabel, UiMode::IconsOnly, UiMode::TextOnly};
    int active = -1;
    for (int i = 0; i < 3; ++i)
        if (kModes[i] == current) active = i;
    choiceRows(fb, 40, 3, pick, active, [](int i) { return uiModeName(kModes[i]); });
    drawHintBand(fb, "A CYCLE  B SET  C BACK");
}

namespace {

void drawLevelPicker(Framebuffer& fb, const char* title, int pick, int current,
                     int levels, int percent) {
    drawHeaderBand(fb, title);
    if (pick < 0) pick = 0;
    if (pick >= levels) pick = levels - 1;

    const int barW = 20, gap = 6, maxH = 90;
    const int gridW = levels * barW + (levels - 1) * gap;
    const int x0 = (kActiveW - gridW) / 2;
    const int baseY = 130;
    for (int i = 0; i < levels; ++i) {
        const int bx = x0 + i * (barW + gap);
        const int h = maxH * (i + 1) / levels;
        const int by = baseY - h;
        // Empty track behind every bar (so the step ladder is visible even unfilled).
        fb.fillRect(bx, baseY - maxH, barW, maxH, palColor(Pal::TRACK));
        if (i <= pick)
            fb.fillRect(bx, by, barW, h,
                        i == pick ? palColor(Pal::ACCENT) : palColor(Pal::INK_DIM));
        if (i == current)
            fb.fillRect(bx, baseY + 3, barW, 3, palColor(Pal::INK));
    }

    char pct[12];
    std::snprintf(pct, sizeof(pct), "%d%%", percent);
    drawTextCentered(fb, 30, pct, palColor(Pal::INK));
    drawHintBand(fb, "A LEVEL  B SET  C BACK");
}

} // namespace

void drawBrightness(Framebuffer& fb, int pick, int current) {
    drawLevelPicker(fb, "BRIGHTNESS", pick, current, kBrightnessLevels,
                    brightnessPercent(pick));
}

void drawVolume(Framebuffer& fb, int pick, int current) {
    drawLevelPicker(fb, "VOLUME", pick, current, kVolumeLevels, volumePercent(pick));
}

void drawSoundMode(Framebuffer& fb, int pick, SoundMode current) {
    drawHeaderBand(fb, "SOUND");
    if (!isIndex(pick, kSoundModeCount)) pick = 0;
    static const char* const kWhat[kSoundModeCount] = {
        "CLICKS, JINGLES, ALERTS.",
        "LOCKOUT + FAILING ONLY.",
        "SILENT. NO ALERTS EITHER.",
    };
    drawText(fb, kMargin, 30, kWhat[pick], palColor(Pal::INK_DIM));
    choiceRows(fb, 52, kSoundModeCount, pick, static_cast<int>(current),
               [](int i) { return soundModeName(static_cast<SoundMode>(i)); });
    drawHintBand(fb, "A CYCLE  B SET  C BACK");
}

void drawTitles(Framebuffer& fb, int focusSector, uint32_t unlockedMask,
                int equippedSector, int beat) {
    drawHeaderBand(fb, "TITLE");
    drawText(fb, kMargin, 30, "EARNED BY CLEARING ZONES.", palColor(Pal::INK_DIM));

    // Row 0 is NONE (sector -1); rows 1..kExplSectors are each sector's Title.
    // A locked Title is greyed + tagged LOCKED (and is not a valid focus/equip);
    // the equipped one is tagged ACTIVE. The row cursor marks the current focus.
    for (int r = 0; r <= kExplSectors; ++r) {
        const int sector = r - 1;                    // -1 = NONE
        const int y = 52 + r * 22;
        const bool locked = sector >= 0 && (unlockedMask & (1u << sector)) == 0;
        const char* name = sector < 0 ? "NONE" : sectorTitle(sector);
        choiceRow(fb, y, name, standingOf(locked, sector == equippedSector),
                  rowFocus(sector, focusSector), beat);
    }
    drawHintBand(fb, "A NEXT  B EQUIP  C BACK");
}

namespace {

// A ladder of modes: each rung a name and what it costs or does, the live one ACTIVE.
struct Rung {
    const char* name;
    const char* hint;
};
void drawLadder(Framebuffer& fb, const Rung (&rungs)[3], int pick, int current) {
    for (int i = 0; i < 3; ++i) {
        const int y = 74 + i * 28;
        if (i == pick) drawFocusPlate(fb, y - 2, 26, y + 4);
        const Standing standing = standingOf(false, i == current);
        drawLabelValue(fb, 24, y, standingInk(standing, rungs[i].name), standingTag(standing),
                       /*beat=*/0, Overflow::Clip);
        drawText(fb, 24, y + 12, rungs[i].hint, palColor(Pal::INK_DIM));
    }
    drawHintBand(fb, "A CYCLE  B SET  C BACK");
}

}  // namespace

void drawAuditMode(Framebuffer& fb, int pick, int current) {
    drawHeaderBand(fb, "AUDIT");

    // Each step of the escalating ladder spells out
    // what it does + its battery cost, so raising it is an informed, affirmative
    // choice. PASSIVE only (no deauth/injection); the top step writes to SD.
    drawText(fb, kMargin, 30, "MORE = MORE BATTERY.", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 42, "PASSIVE / AUTHORIZED USE.", palColor(Pal::WARN));

    static const Rung kRungs[3] = {{"OFF", "RADIO IDLE"},
                                   {"SCAN", "HEAR NETS, +RANK"},
                                   {"SCAN + CAPTURE", "+ HANDSHAKE -> PCAP"}};
    drawLadder(fb, kRungs, pick, current);
}

void drawApToggle(Framebuffer& fb, int pick, OnOff current) {
    drawHeaderBand(fb, "PEDIA AP");

    // The 'Pedia local Access Point: hosts a small Wi-Fi network + web page (no
    // internet). Naming the SSID + URL here is the whole affordance: connect,
    // then browse. The SSID is a device value (config.h), so kept generic here.
    drawText(fb, kMargin, 30, "HOSTS A LOCAL WI-FI + PAGE.", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 42, "JOIN 'MALWARIUM' NETWORK.", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 54, "ON SHOWS A QR TO CONNECT.", palColor(Pal::ACCENT));

    choiceRows(fb, 80, 2, pick, static_cast<int>(current),
               [](int i) { return i == 1 ? "ON" : "OFF"; });
    drawHintBand(fb, "A TOGGLE  B SET  C BACK");
}

void drawLinkMode(Framebuffer& fb, int pick, int current, const LinkNotes& notes) {
    drawHeaderBand(fb, "LINK MODE");
    drawText(fb, kMargin, 30, "ON AIR, IT BROADCASTS", palColor(Pal::WARN));
    drawText(fb, kMargin, 42, "YOUR TAG, PET AND CREW.", palColor(Pal::WARN));
    const Rung rungs[3] = {{"OFF", "RADIO IDLE"},
                           {"RESPONSIVE",
                            "WAKES FOR HOME NET FLAGS"},
                           {"ON", "ALWAYS. COSTS BATTERY"}};
    drawLadder(fb, rungs, pick, current);
    // What RESPONSIVE guards, and the way to choose it: B here, or on RESPONSIVE with none.
    const int y = 162;
    if (pick == kLinkHomeRow) drawFocusPlate(fb, y - 4, 18, y);
    const bool set = notes.homeNet[0] != '\0';
    drawLabelValue(fb, 24, y, {"HOME NET", palColor(Pal::INK)},
                   {set ? notes.homeNet : "PICK ONE",
                    palColor(set ? Pal::INK_DIM : Pal::WARN)}, notes.beat,
                   scrollWhen(pick == kLinkHomeRow));
    if (notes.peersOnly)
        drawText(fb, kMargin, 184, "SCAN OFF: MEETS ON PEERS", palColor(Pal::WARN));
}

} // namespace mal
