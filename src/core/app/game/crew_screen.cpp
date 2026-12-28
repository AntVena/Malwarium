#include "core/app/game/crew_screen.h"

#include <algorithm>
#include <cstdio>

#include "core/app/operator.h"
#include "core/content/content_crews.h"
#include "core/content/effect_text.h"  // effectText: the Exploit's description prose
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/theme.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

// The Hacker face's CREW slot: who you run with, and the HOME NETWORK that membership hangs off.
// Its views (CrewView) go Hub, a side's roster, one crew's page, with the network picker over the
// Hub. C walks back up them and leaves only from the Hub.
//
// A side is always told by its word and its glyph's shape as well as its tint.

namespace mal {

namespace {
constexpr int kGlyph = 16;   // ICON_TEAM_RED / ICON_TEAM_BLUE are 16x16

// The Hub's allegiance card, as tall with no crew as with one, so enlisting never moves the two
// sides under the cursor.
constexpr int kCardTop = 50;
constexpr int kCardH = 46;
constexpr int kCardPad = 6;
constexpr int kCardTextTop = kCardTop + 6;
constexpr int kSideTop = kCardTop + kCardH + 12;
constexpr int kSideH = 38;

// A roster row: name, a motto of up to two lines, the Exploit's meter, and a gap.
constexpr int kTeamRowH = 60;
constexpr int kTeamVisibleRows = 3;

constexpr int kDetailMottoY = 28;
// The longest motto in the table takes three.
constexpr int kDetailMottoLines = 3;
constexpr int kDetailRule = 66;
constexpr int kDetailExploitY = 72;
constexpr int kDetailProseTop = kDetailExploitY + kLineH * 2 + 2;
constexpr int kDetailStandingY = kActiveH - 46;
static_assert(kDetailProseTop + kCrewProseLines * kLineH <= kDetailStandingY,
              "the description runs into the page's last line");

// The Exploit's meter as a word, NEGATE x2, which is what compares one crew with another.
struct ExploitTag {
    char text[16];
    explicit ExploitTag(const CrewDef& c) {
        crewExploitLabel(text, sizeof(text), c.exploit.kind, c.exploit.magnitude);
    }
};

// The card with a crew on it: the name and the side beside its glyph, then the Exploit you carry.
void drawAllegiance(Framebuffer& fb, const CrewDef& mine, int x, int right, int beat) {
    const Rgb565 side = teamColor(mine.team);
    drawSpriteTinted(fb, teamGlyph(mine.team), 0, x, kCardTextTop - 2, side);
    const int tx = x + kGlyph + 6;
    drawTextMarquee(fb, {tx, kCardTextTop, right - tx}, {mine.displayName, side}, beat,
                    Overflow::Scroll);
    drawLabelValueIn(fb, {tx, kCardTextTop + kLineH, right - tx}, {crewTeamName(mine.team), side},
                     {ExploitTag(mine).text, palColor(Pal::ACCENT)}, beat, Overflow::Clip);
    drawTextMarquee(fb, {x, kCardTextTop + kLineH * 2, right - x},
                    {mine.exploit.name, palColor(Pal::INK)}, beat, Overflow::Clip);
}

// The card without one, and what to do about it.
void drawUnaffiliated(Framebuffer& fb, int x, const Operator& op) {
    drawText(fb, x, kCardTextTop, "UNAFFILIATED", palColor(Pal::INK_DIM));
    drawText(fb, x, kCardTextTop + kLineH, "no crew, no exploit", palColor(Pal::INK_DIM));
    const bool hasNet = op.hasHomeNetwork();
    drawText(fb, x, kCardTextTop + kLineH * 2,
             hasNet ? "PICK A SIDE BELOW" : "SET A HOME NET FIRST",
             palColor(hasNet ? Pal::INK : Pal::WARN));
}

void drawSideRow(Framebuffer& fb, CrewTeam team, int y, RowFocus focus, const CrewDef* mine) {
    const Rgb565 side = teamColor(team);
    if (focus == RowFocus::Focused) drawRowCursor(fb, 2, y + 5, palColor(Pal::ACCENT));
    drawSpriteTinted(fb, teamGlyph(team), 0, kMargin + 8, y, side);
    const int nameX = kMargin + 8 + kGlyph + 8;
    drawText(fb, nameX, y + 2, crewTeamName(team), side);
    char sub[32];
    const int n = crewTeamCount(team);
    std::snprintf(sub, sizeof(sub), "%s - %d CREW%s", crewTeamDoctrine(team), n,
                  n == 1 ? "" : "S");
    drawText(fb, nameX, y + 2 + kLineH, sub, palColor(Pal::INK_DIM));
    if (mine && mine->team == team) drawTextRight(fb, y + 2, "YOURS", side);
}

enum class Membership : uint8_t { Outside, Joined };
void drawCrewRow(Framebuffer& fb, const CrewDef& c, int y, RowFocus focus, Membership member,
                 int beat) {
    const bool focused = focus == RowFocus::Focused;
    if (focused) drawRowCursor(fb, 2, y + 1, palColor(Pal::ACCENT));
    const int tx = kMargin + 10;
    const int w = kActiveW - kMargin - tx;
    // Bold only while focused (VISUAL_LANGUAGE §2.3): in grayscale the side's colour sits at the
    // motto's dim level.
    drawTextMarquee(fb, {tx, y, w},
                    {c.displayName, focused ? teamColor(c.team) : palColor(Pal::INK),
                     focused ? FontFace::Bold : FontFace::Regular},
                    beat, scrollWhen(focus));
    const int mottoEnd = drawTextWrapped(fb, {tx, y + kLineH, w, kLineH, 2},
                                         {c.tagline, palColor(Pal::INK_DIM)});
    // Under the motto's LAST line: at the foot of the row it read as a crew of its own.
    const int tagY = std::max(mottoEnd, y + kLineH * 2);
    drawText(fb, tx, tagY, ExploitTag(c).text, palColor(Pal::INK));
    if (member == Membership::Joined) drawTextRight(fb, tagY, "JOINED", palColor(Pal::ACCENT));
}

}  // namespace

// --- Input ------------------------------------------------------------------

void CrewScreen::stepList(const CrewHost& host, int dir) {
    switch (view_) {
        case CrewView::Hub: hubRow_ = stepRow(hubRow_, kHubRows, dir); break;
        case CrewView::Team: teamRow_ = stepRow(teamRow_, crewTeamCount(team_), dir); break;
        case CrewView::Picker: picker_.step(host, dir); break;
        case CrewView::Detail: break;
    }
}

void CrewScreen::onButton(CrewHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::C) {
        switch (view_) {
            case CrewView::Detail: view_ = CrewView::Team; break;
            case CrewView::Team:
            case CrewView::Picker: view_ = CrewView::Hub;  break;
            case CrewView::Hub:    host.leaveToCarousel(); return;
        }
        return;
    }

    switch (view_) {
        case CrewView::Hub: onHub(host, ev.button); break;
        case CrewView::Picker:
            if (ev.button == Button::A) stepList(host, +1);
            else if (picker_.choose(host)) view_ = CrewView::Hub;
            break;
        case CrewView::Team: onTeam(host, ev.button); break;
        case CrewView::Detail: onDetail(host, ev.button); break;
    }
}

void CrewScreen::onHub(const CrewHost& host, Button button) {
    if (button == Button::A) {
        stepList(host, +1);
    } else if (hubRow_ == 0) {   // HOME NET row -> the modal
        view_ = CrewView::Picker;
        picker_.open();
    } else {                     // a side -> its roster
        team_ = hubRow_ == 1 ? CrewTeam::Red : CrewTeam::Blue;
        teamRow_ = 0;
        view_ = CrewView::Team;
    }
}

void CrewScreen::onTeam(const CrewHost& host, Button button) {
    if (button == Button::A) {
        stepList(host, +1);
        return;
    }
    detail_ = crewByTeam(team_, teamRow_);
    view_ = CrewView::Detail;
}

void CrewScreen::onDetail(CrewHost& host, Button button) {
    if (!crew(detail_)) {
        view_ = CrewView::Team;
        return;
    }
    if (button != Button::B) return;   // the one verb on this page
    if (host.operatorRecord().crewIndex == detail_) host.leaveCrew();
    else host.joinCrew(detail_);       // no-op without a home network
}

// --- Rendering ---------------------------------------------------------------

// The header is tinted by the side on the two deeper views.
void CrewScreen::draw(Framebuffer& fb, const CrewHost& host) const {
    switch (view_) {
        case CrewView::Hub:
            drawHeaderBand(fb, "CREW");
            drawHub(fb, host);
            return;
        case CrewView::Picker:
            picker_.draw(fb, host);
            return;
        case CrewView::Team:
            drawHeaderBand(fb, crewTeamName(team_), crewTeamDoctrine(team_),
                           palColor(Pal::INK_DIM),
                           teamColor(team_));
            drawTeam(fb, host);
            return;
        case CrewView::Detail: {
            const CrewDef* c = crew(detail_);
            if (!c) { drawHeaderBand(fb, "CREW"); return; }
            drawHeaderBand(fb, c->displayName, crewTeamName(c->team), teamColor(c->team),
                           teamColor(c->team));
            drawDetail(fb, host);
            return;
        }
    }
}

// --- Hub ----------------------------------------------------------------------

void CrewScreen::drawHub(Framebuffer& fb, const CrewHost& host) const {
    const Operator& op = host.operatorRecord();
    const bool hasNet = op.hasHomeNetwork();
    const bool homeSel = hubRow_ == 0;
    if (homeSel) drawRowCursor(fb, 2, kContextY + 1, palColor(Pal::ACCENT));
    const char* homeVal = hasNet ? op.homeNetworkName : "NOT SET";
    drawLabelValue(fb, kMargin + 10, kContextY,
                   {"HOME NET", homeSel ? palColor(Pal::INK) : palColor(Pal::INK_DIM)},
                   {homeVal, hasNet ? palColor(Pal::INK) : palColor(Pal::WARN)},
                   host.screenBeat(), scrollWhen(homeSel));
    fb.fillRect(0, kContextRule, kActiveW, 1, palColor(Pal::TRACK));

    fb.fillRect(kMargin, kCardTop, kActiveW - 2 * kMargin, kCardH, palColor(Pal::TRACK));
    const int cx = kMargin + kCardPad;
    const int cRight = kActiveW - kMargin - kCardPad;
    const CrewDef* mine = crew(op.crewIndex);
    if (mine) drawAllegiance(fb, *mine, cx, cRight, host.screenBeat());
    else drawUnaffiliated(fb, cx, op);

    drawSideRow(fb, CrewTeam::Red, kSideTop, rowFocus(1, hubRow_), mine);
    drawSideRow(fb, CrewTeam::Blue, kSideTop + kSideH, rowFocus(2, hubRow_), mine);

    drawHackerHint(fb, "A NEXT  C BACK", "B OPEN");
}

// --- Team roster ---------------------------------------------------------------

void CrewScreen::drawTeam(Framebuffer& fb, const CrewHost& host) const {
    const int n = crewTeamCount(team_);
    const int scrollTop = listScrollTop(teamRow_, n, kTeamVisibleRows);
    for (int v = 0; v < kTeamVisibleRows && scrollTop + v < n; ++v) {
        const int i = crewByTeam(team_, scrollTop + v);
        drawCrewRow(fb, kCrews[i], kRowTop + v * kTeamRowH, rowFocus(scrollTop + v, teamRow_),
                    host.operatorRecord().crewIndex == i ? Membership::Joined
                                                         : Membership::Outside,
                    host.screenBeat());
    }
    if (n > kTeamVisibleRows) {
        const int trackH = std::min(kTeamVisibleRows * kTeamRowH, kHackerHintRuleY - 2 - kRowTop);
        drawScrollbar(fb, kRowTop, trackH, n, scrollTop, kTeamVisibleRows);
    }
    drawHackerHint(fb, "A NEXT  C BACK", "B OPEN");
}

// --- Crew detail ---------------------------------------------------------------

void CrewScreen::drawDetail(Framebuffer& fb, const CrewHost& host) const {
    const CrewDef* c = crew(detail_);
    if (!c) return;
    const Rgb565 side = teamColor(c->team);
    const bool joined = host.operatorRecord().crewIndex == detail_;
    const bool hasNet = host.operatorRecord().hasHomeNetwork();

    drawSpriteTinted(fb, teamGlyph(c->team), 0, kMargin,
                     kDetailMottoY - 3, side);
    const int mottoX = kMargin + kGlyph + 8;
    drawTextWrapped(fb,
                    {mottoX, kDetailMottoY, kActiveW - kMargin - mottoX, kLineH, kDetailMottoLines},
                    {c->tagline, palColor(Pal::INK_DIM)});
    fb.fillRect(kMargin, kDetailRule, kActiveW - 2 * kMargin, 1, palColor(Pal::TRACK));

    // Its meter shares the heading's line, since the longest name fills one.
    drawLabelValue(fb, kMargin, kDetailExploitY, {"EXPLOIT", palColor(Pal::INK_DIM)},
                   {ExploitTag(*c).text, palColor(Pal::INK)}, host.screenBeat(),
                   Overflow::Clip);
    // Bold (VISUAL_LANGUAGE §2.3): in grayscale its accent is lost between the lines around it.
    drawTextMarquee(fb, {kMargin, kDetailExploitY + kLineH, kActiveW - 2 * kMargin},
                    {c->exploit.name, palColor(Pal::ACCENT), FontFace::Bold}, host.screenBeat(),
                    Overflow::Scroll);
    const EffectText prose = effectText(c->exploit);
    drawTextWrapped(fb,
                    {kMargin, kDetailProseTop, kActiveW - 2 * kMargin, kLineH, kCrewProseLines},
                    {prose.c_str(), palColor(Pal::INK)});

    if (joined) drawText(fb, kMargin, kDetailStandingY, "JOINED", palColor(Pal::ACCENT));
    else if (!hasNet)
        drawText(fb, kMargin, kDetailStandingY, "NEEDS A HOME NET", palColor(Pal::WARN));

    drawHackerHint(fb, "C BACK", joined ? "B LEAVE" : "B ENLIST",
                   joined || hasNet ? VerbState::Ready : VerbState::Unavailable);
}

}  // namespace mal
