// stat_log.cpp: STAT's AUDIT LOG page (stat_pages.h).
#include "core/model/event_log.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/prose_page.h"
#include "core/ui/stat_frame.h"
#include "core/ui/stat_pages.h"
#include "core/ui/widgets.h"
#include "generated/assets.h"

namespace mal {

namespace {

// 3 glyphs cover the 5 v1 event types (glyph economy).
const SpriteData* logGlyph(LogEventType t) {
    switch (t) {
        case LogEventType::ItemGained:
        case LogEventType::ItemUsed: return &ASSET_ICON_LOG_EVENT_ITEM;
        case LogEventType::CareMistake: return &ASSET_ICON_LOG_EVENT_WARN;
        case LogEventType::CombatWon:
        case LogEventType::CombatLost: return &ASSET_ICON_LOG_EVENT_COMBAT;
    }
    return &ASSET_ICON_LOG_EVENT_ITEM;
}

// STAT AUDIT LOG: the rolling event history newest-first, each a type glyph + terse
// text. The lifetime/uptime footer lives on the Hacker PROFILE slot, so this page is the
// log alone and shows the whole ring.
void drawAuditLog(Framebuffer& fb, const EventLog& log, StatPager pager) {
    drawStatHeader(fb, "AUDIT LOG", pager);

    // A full page to itself, so it shows the WHOLE ring newest-first rather than a
    // slice of it: the log holds eight and eight is what a page of this pitch fits, so
    // nothing the device remembered is off the bottom of the one screen that reports it.
    constexpr int kLogRowH = 22;
    const int shown = log.size();
    if (shown == 0) {
        // A full page's worth of empty space read as an unfinished screen rather
        // than an empty list: every other empty-state in the app ("- NO PETS -",
        // "- SYSTEM CLEAN -") sits inside a page with other content around it, but
        // this page has nothing else on it. Centered in the space a populated log
        // would fill, with a second line saying what fills it, instead of pinned
        // to the top of a void.
        constexpr int kCenterY = (30 + kProseBottom) / 2 - kFontH;
        drawText(fb, kMargin, kCenterY, "- NO EVENTS YET -", palColor(Pal::INK_DIM));
        drawText(fb, kMargin, kCenterY + 16, "FILLS IN AS YOU PLAY.",
                 palColor(Pal::INK_DIM));
        drawStatHintBand(fb);
        return;
    }
    for (int i = 0; i < shown; ++i) {            // newest first
        const LogEntry& e = log.at(i);
        const int y = 30 + i * kLogRowH;
        drawSprite(fb, *logGlyph(e.type), 0, kMargin, y);
        drawText(fb, kMargin + 16, y + 2, e.text, palColor(Pal::INK));
    }
    drawStatHintBand(fb);
}

class LogPage final : public StatPage {
public:
    const char* title() const override { return "AUDIT LOG"; }
    void draw(Framebuffer& fb, const StatSources& s, StatPager pager, int /*scrollTop*/,
              int /*beat*/) const override {
        drawAuditLog(fb, s.log, pager);
    }
    void indexRows(const StatSources& s, std::vector<StatIndexRow>& out) const override {
        out.push_back(s.log.size() > 0 ? pageIndexRow(*this, "%d", s.log.size())
                                       : pageIndexRow(*this, "EMPTY"));
    }
};

const LogPage kLog;

}  // namespace

const StatPage& kStatLogPage = kLog;

}  // namespace mal
