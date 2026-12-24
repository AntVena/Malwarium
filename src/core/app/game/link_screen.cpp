#include "core/app/game/link_screen.h"

#include <cstdio>

#include "core/app/game/peers_screen.h"   // PeerRow, drawPeerBlock
#include "core/app/game/radio_band.h"
#include "core/app/settings.h"
#include "core/model/pet.h"
#include "core/model/pvp_session.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/duel_card.h"
#include "core/ui/layout.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {
// How many operators fit between `top` and the hint rule. The status lines above the list
// push it down, so it is counted each draw.
int visibleBlocks(int top) {
    return 1 + (kHackerHintRuleY - top - kLineH * 3) / kPeerBlockH;
}
constexpr int kMaxRows = 32;

// The live operators, who are the ones a duel can be offered to: a remembered operator
// cannot be challenged, since a duel needs both devices powered, present and on the same
// rendezvous channel. peerRows lists them first.
int challengeable(const LinkHost& host, PeerRow* rows) {
    const int n = host.peerRows(rows, kMaxRows);
    int live = 0;
    while (live < n && rows[live].live) ++live;
    return live;
}
}  // namespace

void LinkScreen::onButton(LinkHost& host, const ButtonEvent& ev) {
    const PvpSession* s = host.linkPlay().session();
    switch (s ? s->phase : PvpPhase::Idle) {
        case PvpPhase::Invited:
            // The consent gate. B accepts, C refuses; A is inert so a stray cycle press
            // can never answer for the human.
            if (ev.button == Button::B) host.linkPlay().accept(host);
            else if (ev.button == Button::C) host.linkPlay().decline(host);
            return;
        case PvpPhase::Inviting:
        case PvpPhase::Arming:
            if (ev.button == Button::C) host.linkPlay().cancel(host);   // give up waiting
            return;
        case PvpPhase::Result:
            host.linkPlay().dismissVerdict(host);           // any button
            return;
        case PvpPhase::Caught:                              // not a choice
        case PvpPhase::Fighting:                            // the combat screen owns input
            return;
        case PvpPhase::Idle:
            onList(host, ev);
            return;
    }
}

void LinkScreen::onList(LinkHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::C) { host.leaveToCarousel(); return; }
    PeerRow rows[kMaxRows];
    const int n = challengeable(host, rows);
    if (n == 0) return;                                     // empty state: A/B inert
    if (row_ >= n) row_ = 0;
    if (ev.button == Button::A) row_ = stepRow(row_, n, +1);
    else if (ev.button == Button::B) host.linkPlay().challenge(host, rows[row_].key);
}

bool LinkScreen::listUp(const LinkHost& host) const {
    const PvpSession* s = host.linkPlay().session();
    return !s || s->phase == PvpPhase::Idle;
}

void LinkScreen::stepList(const LinkHost& host, int dir) {
    PeerRow rows[kMaxRows];
    const int n = challengeable(host, rows);
    row_ = stepRow(n > 0 ? row_ % n : row_, n, dir);
}

void LinkScreen::draw(Framebuffer& fb, const LinkHost& host) const {
    if (const PvpSession* s = host.linkPlay().session(); s && s->phase == PvpPhase::Result) {
        DuelVerdictView v;
        host.linkPlay().sides(host, &v.local, &v.rival);
        v.verdict = host.linkPlay().verdict();
        v.step = s->verdictStep;
        v.beat = host.screenBeat();
        drawDuelVerdict(fb, v);
        return;
    }
    drawHeaderBand(fb, "LINK");
    drawRadioBand(fb, host.settingsRecord().ap ? RadioBlock::Ap : RadioBlock::None, "LINKING");

    // Every open session takes over the body: what the operator needs to know is the
    // state of the one session, not a list they cannot act on.
    if (const PvpSession* s = host.linkPlay().session()) drawSession(fb, *s);
    else drawList(fb, host);
}

void LinkScreen::drawSession(Framebuffer& fb, const PvpSession& s) const {
    const char* head = "";
    const char* sub = "";
    const char* secondary = "";
    const char* hint = "";
    const bool flag = s.staked();
    switch (s.phase) {
        case PvpPhase::Inviting:
            head = flag ? "CHASING THE FLAG" : "CHALLENGE SENT";
            sub = flag ? "" : "WAITING FOR ANSWER"; hint = "C CANCEL";
            break;
        case PvpPhase::Invited:
            head = "CHALLENGES YOU"; sub = "NO STAKES  NO EXPLOITS";
            secondary = "C REFUSE"; hint = "B FIGHT";
            break;
        case PvpPhase::Arming:
            head = "SYNCING FIGHT"; sub = "AGREEING ON THE SEED";
            if (!flag) hint = "C CANCEL";
            break;
        case PvpPhase::Fighting:
            head = "DUEL IN PROGRESS";
            break;
        case PvpPhase::Result:      // the verdict card (draw)
        case PvpPhase::Caught:      // never here: this screen is one the fight cuts into
        case PvpPhase::Idle:
            break;
    }
    drawText(fb, kMargin, 56, head, palColor(Pal::INK));
    drawText(fb, kMargin, 56 + kLineH, s.peerTag, palColor(Pal::ACCENT));
    if (sub[0]) drawText(fb, kMargin, 56 + kLineH * 2, sub, palColor(Pal::INK_DIM));
    drawHackerHint(fb, secondary, hint);
}

void LinkScreen::drawList(Framebuffer& fb, const LinkHost& host) const {
    // Whatever went wrong last time, the flag in hand, then the challengeable list.
    int listTop = 50;
    const char* status = host.linkPlay().status();
    if (status[0]) {
        drawText(fb, kMargin, listTop, status, palColor(Pal::WARN));
        listTop += kLineH;
    }
    if (const uint32_t secs = host.linkPlay().heldFlagSecs(host)) {
        char held[28];
        std::snprintf(held, sizeof(held), "HOLDING FLAG %u:%02u", static_cast<unsigned>(secs / 60),
                      static_cast<unsigned>(secs % 60));
        drawText(fb, kMargin, listTop, held, palColor(Pal::ACCENT));
        listTop += kLineH;
    }
    listTop += listTop == 50 ? 2 : 3;   // clear of the rule, or of the lines above
    const int visible = visibleBlocks(listTop);

    PeerRow rows[kMaxRows];
    const int n = challengeable(host, rows);
    if (n == 0) {
        drawRadioEmpty(fb, listTop, host.settingsRecord().ap ? RadioBlock::Ap : RadioBlock::None,
                       {"LINK CANT RUN", "NOBODY IN RANGE",
                        host.petRecord().creature ? "LISTENING..." : "AND NO PET TO FIGHT"});
    } else {
        const int sel = row_ < n ? row_ : 0;
        const int scrollTop = listScrollTop(sel, n, visible);
        for (int v = 0; v < visible && scrollTop + v < n; ++v) {
            const PeerRow& r = rows[scrollTop + v];
            const int rowY = listTop + v * kPeerBlockH;
            drawPeerBlock(fb, r, rowY,
                          rowFocus(scrollTop + v, sel));
            // A flag this device can contest reads FLAG in the accent; one it can't (no
            // capture, no scan match, locked out) reads dim, so the row still says why B
            // only offers a friendly duel.
            if (r.flag) {
                const bool open = host.linkPlay().peerFlagOpen(host, r.key, nullptr);
                drawText(fb, kActiveW - kMargin - textWidth("FLAG"), rowY, "FLAG",
                         open ? palColor(Pal::ACCENT) : palColor(Pal::INK_DIM));
            }
        }
        drawScrollbar(fb, listTop, visible * kPeerBlockH, n, scrollTop, visible);
    }

    // Ambient discovery borrows the audit scan's radio window, so finding nobody with the
    // scan off is the toggle working, not a fault. Saying so keeps a LINK-on/AUDIT-off
    // device from looking broken.
    if (host.linkAmbientStarved())
        drawText(fb, kMargin, kActiveH - 34, "AMBIENT NEEDS AUDIT SCAN", palColor(Pal::WARN));

    // FIGHT is what this screen is for, so it takes the accent verb (VISUAL_LANGUAGE
    // §4.2) whenever there is someone to fight; with nobody listed, BACK is all there is.
    const bool contest = n > 0 && host.linkPlay().peerFlagOpen(host, rows[row_ < n ? row_ : 0].key,
                                                               nullptr);
    drawHackerHint(fb, n > 0 ? "A NEXT  C BACK" : "",
                   n == 0 ? "C BACK" : contest ? "B CONTEST" : "B FIGHT");
}

}  // namespace mal
