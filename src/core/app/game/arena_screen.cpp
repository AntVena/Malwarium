#include "core/app/game/arena_screen.h"

#include <algorithm>
#include <cstdio>

#include "tunables.h"
#include "core/app/game_internal.h"   // levelStatName
#include "core/app/operator.h"
#include "core/content/content_crews.h"
#include "core/content/content_tournament.h"
#include "core/content/effect_text.h"
#include "core/content/registry.h"
#include "core/model/loadout.h"
#include "core/model/move_loadout.h"
#include "core/model/pet.h"
#include "core/model/pvp_battle.h"
#include "core/model/tournament.h"
#include "core/model/tourney_run.h"
#include "core/render/canvas.h"
#include "core/render/framebuffer.h"
#include "core/render/font.h"
#include "core/render/palette.h"
#include "core/render/scenes.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/prose_page.h"
#include "core/ui/stat_rows.h"
#include "core/ui/tourney_screen.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {
// It is only ever open over a run, so a missing one draws as an empty bracket.
const TourneyRun& runOf(const ArenaHost& host) {
    static const TourneyRun kNone{};
    const TourneyRun* r = host.tourneyRun();
    return r ? *r : kNone;
}

// The scout sheet's is lower, for its portrait.
inline int tourneyReaderTop(TourneyView v) {
    return v == TourneyView::Scout ? kDockScoutTop : kDockBriefTop;
}
}  // namespace

namespace {

// The widest word it holds, so the levels beside it line up.
inline int slotTagWidth() { return textWidth("NEXT"); }

// As a percentage, which can be checked against its Health bar in the fight.
void exploitTell(const ExploitCue& cue, char* buf, int n) {
    if (cue.atHealthPct >= 100) std::snprintf(buf, n, "FROM TURN 1");
    else if (cue.watch == ExploitWatch::Either)
        std::snprintf(buf, n, "ANYONE AT %d%%", cue.atHealthPct);
    else std::snprintf(buf, n, "AT %d%% HEALTH", cue.atHealthPct);
}

}  // namespace

void ArenaScreen::draw(Framebuffer& fb, const ArenaHost& host) const {
    switch (view_) {
        case TourneyView::Scout: drawScout(fb, host); return;
        case TourneyView::Brief: drawBrief(fb, host); return;
        case TourneyView::Bracket: break;
    }
    drawBracket(fb, host);
}

namespace {

// The band's right label. CHAMPION and ELIMINATED are places in the bracket too.
void bracketPlace(const TourneyRun& run, char* buf, int n) {
    if (run.phase == TourneyPhase::Champion) std::snprintf(buf, n, "CHAMPION");
    else if (run.phase == TourneyPhase::Eliminated) std::snprintf(buf, n, "ELIMINATED");
    else std::snprintf(buf, n, "%s %d/%d", kWeightClasses[tourneyClass(run.seed)].name,
                       run.round + 1, kTourneyRounds);
}

// The operator's own reads like every other, so all eight compare.
void drawEntrant(Framebuffer& fb, const ArenaHost& host, int slot, int y, bool focused) {
    const TourneyRun& run = runOf(host);
    const bool live = (run.alive & (1u << slot)) != 0;
    const bool mine = slot == run.playerSlot();
    const TourneyCard card = tourneyCard(run.seed, slot);
    const char* name = mine ? host.operatorRecord().hackerTag : card.handle;
    // Knocked out, and not being read: only the strike through where the name was.
    if (!live && !focused) {
        fb.fillRect(kDockTextX, y + kDockOutRowH / 2, textWidth(name), 1,
                    palColor(Pal::INK_DIM));
        return;
    }
    if (focused) {
        fb.fillRect(kDockTextX - 3, y - 2, kActiveW - kDockTextX - 1,
                    kDockLiveRowH - 1, palColor(Pal::TRACK));
        drawRowCursor(fb, 2, y, palColor(Pal::ACCENT));
    }
    const Rgb565 ink = live ? palColor(Pal::INK) : palColor(Pal::INK_DIM);
    drawText(fb, kDockTextX, y, name, ink);
    if (!live)   // the same strike the collapsed rows carry, through the name
        fb.fillRect(kDockTextX, y + kFontH / 2, textWidth(name), 1,
                    palColor(Pal::INK_DIM));
    char lvl[12];
    std::snprintf(lvl, sizeof(lvl), "L%d", mine ? host.petRecord().level : card.level);
    // A word and not a colour, since the accent is the focus.
    const char* tagText = !live                        ? "OUT"
                          : slot == run.opponentSlot() ? "NEXT"
                          : mine                       ? "YOU"
                                                       : "";
    const int tagX = kActiveW - kMargin - slotTagWidth();
    if (tagText[0]) drawText(fb, tagX, y, tagText, ink);
    drawText(fb, tagX - 6 - textWidth(lvl), y, lvl, palColor(Pal::INK_DIM));
}

}  // namespace

void ArenaScreen::drawBracket(Framebuffer& fb, const ArenaHost& host) const {
    const TourneyRun& run = runOf(host);
    // The screen's background, so the band goes over it.
    drawScene(fb, SceneId::PirateBayou, host.screenBeat(), kDockGround);
    char where[16];
    bracketPlace(run, where, sizeof(where));
    drawHeaderBandOver(fb, kTourneyName, where);

    // Under the rows, so a highlight never breaks a line of it.
    drawDockTies(fb, run.alive, cursor_, std::min<int>(run.round, kTourneyRounds - 1),
                 run.playerSlot());
    for (int slot = 0; slot < kTourneySlots; ++slot)
        drawEntrant(fb, host, slot, dockRowY(run.alive, slot, cursor_), slot == cursor_);

    drawFoot(fb, host);

    if (runOf(host).phase == TourneyPhase::Ready) {
        // Two rounds have shown the gestures by the time there is a move to announce over them.
        if (const MoveDef* m = runOf(host).learnt) {
            char learnt[32];
            std::snprintf(learnt, sizeof(learnt), "LEARNT %s", m->displayName);
            drawText(fb, kMargin, kDockGestureY, learnt, palColor(Pal::INK));
        } else {
            drawButtonHint(fb, kMargin, kDockGestureY, "HOLD B SCOUT  A+C BRIEF",
                           palColor(Pal::INK_DIM));
        }
        drawHintBand(fb, "A NEXT   B BOUT   C BACK");
    } else {
        drawHintBand(fb, "ANY BUTTON");
    }
}

namespace {

// Who it is, what it is, what it carries, and when it will use that.
struct DockCard {
    char line[kDockCardLines][32] = {};
};
DockCard dockCard(const TourneyRun& run, const CreatureDef* opponent) {
    DockCard copy;
    const int opp = run.opponentSlot();
    if (run.phase == TourneyPhase::Champion) {
        // What was paid, one to a line. The band already says CHAMPION.
        std::snprintf(copy.line[0], sizeof(copy.line[0]), "TITLE TAKEN");
        if (run.purse) {
            std::snprintf(copy.line[1], sizeof(copy.line[1]), "+%d BITS", run.purse->bits);
            std::snprintf(copy.line[2], sizeof(copy.line[2]), "+%d XP", run.purse->xp);
            std::snprintf(copy.line[3], sizeof(copy.line[3]),
                          "%s%s", run.purse->mod ? "+" : "",
                          run.purse->mod ? run.purse->mod->displayName : "MOD: NO ROOM");
        } else {
            std::snprintf(copy.line[1], sizeof(copy.line[1]), "PURSE PAID");
        }
    } else if (run.phase == TourneyPhase::Eliminated) {
        // With nobody on the dock, the words have the whole width.
        std::snprintf(copy.line[0], sizeof(copy.line[0]), "KNOCKED OUT OF THE DRAW");
        std::snprintf(copy.line[1], sizeof(copy.line[1]), "THE BRACKET GOES ON");
        if (run.learnt)
            std::snprintf(copy.line[2], sizeof(copy.line[2]), "LEARNT %s", run.learnt->displayName);
    } else if (opp >= 0) {
        std::snprintf(copy.line[0], sizeof(copy.line[0]), "%s",
                      tourneyCard(run.seed, opp).handle);
        std::snprintf(copy.line[1], sizeof(copy.line[1]), "%s  L%d",
                      opponent ? opponent->displayName : "UNKNOWN",
                      static_cast<int>(run.opponent.spec.level));
        // The only form of it that fits.
        std::snprintf(copy.line[2], sizeof(copy.line[2]), "%s",
                      crewExploitTag(run.opponent.exploit.kind));
        exploitTell(run.opponent.cue, copy.line[3], sizeof(copy.line[3]));
    }
    return copy;
}

// Before a bout, only the opponent: a wide Daemon and the words beside it fill the screen. A
// champion is your own pet, alone. Nobody after a knockout, or while the field is too full to seat
// one.
const SpriteData* dockSeated(const ArenaHost& host, const CreatureDef* opponent) {
    const TourneyRun& run = runOf(host);
    if (!dockFaceoffFits(run.alive)) return nullptr;
    if (run.phase == TourneyPhase::Champion) {
        const CreatureDef* own = host.petRecord().creature;
        return own ? host.content().creatureSprite(*own) : nullptr;
    }
    return opponent ? host.content().sprite(opponent->spriteName) : nullptr;
}

}  // namespace

void ArenaScreen::drawFoot(Framebuffer& fb, const ArenaHost& host) const {
    const TourneyRun& run = runOf(host);
    const CreatureDef* opponent =
        run.phase == TourneyPhase::Ready && run.opponentSlot() >= 0
            ? host.content().creature(run.opponent.spec.creatureId) : nullptr;
    const SpriteData* s = dockSeated(host, opponent);
    // The opponent faces the words about it, and a champion faces out.
    const Facing facing = run.phase == TourneyPhase::Champion ? Facing::Right : Facing::Left;
    const Mirror mirror = s ? spriteMirrorToFace(*s, facing) : Mirror::None;
    if (s)
        drawSpriteUpscaled(fb, {*s, idleFrame(*s, host.screenBeat()), dockSeatX(*s, mirror),
                            dockSeatY(*s), 1, 1, /*row=*/0, mirror});
    const int w = dockCardW(s, mirror);
    const int top = s ? kDockCardTop : kDockTextCardTop;

    const DockCard copy = dockCard(run, opponent);
    for (int i = 0; i < kDockCardLines; ++i) {
        if (!copy.line[i][0]) continue;
        drawTextMarquee(fb, {kMargin, top + i * kDockCardLineH, w},
                        {copy.line[i], palColor(i == 0 ? Pal::INK : Pal::INK_DIM)},
                        host.screenBeat(),
                        Overflow::Scroll);
    }
}

void ArenaScreen::drawBrief(Framebuffer& fb, const ArenaHost& host) const {
    drawHeaderBand(fb, kTourneyName, "BRIEF");
    drawProseRows(fb, {briefRows(), scroll_, kDockBriefTop, host.screenBeat(),
                       "B MORE   C BACK"});
}

void ArenaScreen::drawScout(Framebuffer& fb, const ArenaHost& host) const {
    // The LOADOUT page under a header of its own: whose kit it is, what they are, and the drawing.
    const int slot = cursor_;
    const bool self = slot == runOf(host).playerSlot();
    drawHeaderBand(fb, self ? host.operatorRecord().hackerTag : tourneyCard(runOf(host).seed, slot).handle,
                   "SCOUT");
    const CreatureDef* c = host.content().creature(scouted_.spec.creatureId);
    const SpriteData* s = c ? host.content().sprite(c->spriteName) : nullptr;
    Mirror mirror = Mirror::None;
    if (s) {
        mirror = spriteMirrorToFace(*s, Facing::Left);
        drawSpriteUpscaled(fb, {*s, idleFrame(*s, host.screenBeat()), dockSeatX(*s, mirror),
                            kDockPortraitFootY - s->h, 1, 1, /*row=*/0, mirror});
    }
    const int w = dockCardW(s, mirror);
    drawTextMarquee(fb, {kMargin, kDockSubY, w},
                    {c ? c->displayName : "UNKNOWN", palColor(Pal::INK)}, host.screenBeat(),
                    Overflow::Scroll);
    char lvl[16];
    std::snprintf(lvl, sizeof(lvl), "LEVEL %d",
                  static_cast<int>(scouted_.spec.level));
    drawText(fb, kMargin, kDockSubY + kLineH, lvl, palColor(Pal::INK_DIM));
    const char* state = !(runOf(host).alive & (1u << slot)) ? "OUT OF THE DRAW"
                        : slot == runOf(host).opponentSlot() ? "YOU FACE THIS"
                        : self                          ? "THIS IS YOURS"
                                                        : "STILL IN";
    drawTextMarquee(fb, {kMargin, kDockSubY + 2 * kLineH, w}, {state, palColor(Pal::INK_DIM)},
                    host.screenBeat(), Overflow::Scroll);
    fb.fillRect(0, kDockScoutTop - 6, kActiveW, 1, palColor(Pal::TRACK));
    drawProseRows(fb, {scoutRows(host), scroll_, kDockScoutTop, host.screenBeat(),
                       "B MORE   C BACK"});
}

// --- The two readers' row models ---------------------------------------------

std::vector<ProseRow> ArenaScreen::scoutRows(const ArenaHost& host) const {
    // Built as STAT's LOADOUT page is, so a move reads the same wherever it is met.
    std::vector<ProseRow> out;
    const CreatureDef* pet = host.content().creature(scouted_.spec.creatureId);
    if (!pet) return out;
    MoveLoadout moves;
    ModSlots mods;
    buildPvpLoadouts(host.content(), scouted_.spec, moves, mods);
    out = buildLoadoutRows(host.content(), moves, mods, pet->stage);
    addLineTrait(out, pet->line);

    // And what a loadout has no column for: where the levels went, and the Exploit.
    ProseRow stats;
    stats.kind = RowKind::Header;
    stats.label = "STATS";
    out.push_back(stats);
    for (int i = 0; i < kLevelStatCount; ++i) {
        ProseRow r;
        r.label = levelStatName(i);
        setProseTag(r, "+%d", scouted_.spec.statPoints[i]);
        out.push_back(r);
    }
    if (scouted_.exploit.kind != CrewExploitKind::None) {
        ProseRow head;
        head.kind = RowKind::Header;
        head.label = "EXPLOIT";
        out.push_back(head);
        ProseRow r;
        r.label = scouted_.exploit.label;
        setProseTag(r, "%s", crewExploitTag(scouted_.exploit.kind));
        // The crew's own words for it, as the CREW screen has them.
        for (int c = 0; c < kCrewCount; ++c)
            if (crew(c)->exploit.kind == scouted_.exploit.kind)
                r.body = effectText(crew(c)->exploit);
        out.push_back(r);
    }
    return out;
}

std::vector<ProseRow> ArenaScreen::briefRows() {
    std::vector<ProseRow> out;
    out.reserve(static_cast<size_t>(kTourneyBriefCount));
    for (int i = 0; i < kTourneyBriefCount; ++i) {
        ProseRow r;
        r.label = kTourneyBrief[i].heading;
        std::snprintf(r.body.buf, sizeof(r.body.buf), "%s", kTourneyBrief[i].text);
        out.push_back(r);
    }
    return out;
}

namespace {
// The pet they brought. The seed rolls nobody for this slot.
TourneyFighter ownFighter(const ArenaHost& host) {
    TourneyFighter f;
    petFighter(host.petRecord(), host.operatorRecord().hackerTag, &f.spec);
    f.exploit = crewExploit(crew(host.operatorRecord().crewIndex));
    return f;
}
}  // namespace

void ArenaScreen::openScout(const ArenaHost& host) {
    const TourneyRun& run = runOf(host);
    // Built here on the press, since it walks the whole move and mod tables, and kept while the
    // sheet is open.
    scouted_ = cursor_ == run.playerSlot()
                   ? ownFighter(host)
                   : tourneyEntrant(host.content(), run.seed, cursor_);
    view_ = TourneyView::Scout;
    scroll_ = 0;
}

// --- Input -------------------------------------------------------------------

// Held, B reads the focused entrant. The tap fights the bout.
bool ArenaScreen::holdB(ArenaHost& host, uint32_t heldMs) {
    if (view_ != TourneyView::Bracket || heldMs < kScreenHoldMs) return false;
    openScout(host);
    return true;
}

void ArenaScreen::releaseB(ArenaHost& host) {
    if (view_ != TourneyView::Bracket) return;
    host.startTourneyMatch();
}

bool ArenaScreen::bracketIsList(const ArenaHost& host) const {
    return view_ == TourneyView::Bracket && runOf(host).phase == TourneyPhase::Ready;
}

void ArenaScreen::stepList(const ArenaHost&, int dir) {
    cursor_ = stepRow(cursor_, kTourneySlots, dir);
}

void ArenaScreen::onButton(ArenaHost& host, const ButtonEvent& ev) {
    // The two readers only scroll and go back.
    if (view_ != TourneyView::Bracket) {
        const std::vector<ProseRow> rows = view_ == TourneyView::Scout
                                               ? scoutRows(host)
                                               : briefRows();
        const int total = static_cast<int>(rows.size());
        // By the window that was showing, and round again at the end.
        if (ev.button == Button::B && total > 0) {
            const int shown = proseRowsFitting(rows, scroll_, tourneyReaderTop(view_));
            scroll_ = nextWindowTop(scroll_, shown, total);
        } else if (ev.button == Button::C || ev.chordAC) {
            view_ = TourneyView::Bracket;
        }
        return;
    }
    // There is no fourth key for it.
    if (ev.chordAC) {
        view_ = TourneyView::Brief;
        scroll_ = 0;
        return;
    }
    // Any key leaves a finished run: nothing here can be lost by it.
    if (runOf(host).phase != TourneyPhase::Ready) {
        host.abandonArena();
        return;
    }
    if (ev.button == Button::A) {
        // Whose sheet a held B opens. The bracket picks who you fight.
        stepList(host, +1);
    } else if (ev.button == Button::B) {
        // A tap or a hold, settled on release (releaseB, holdB).
        host.armHoldB();
    } else if (ev.button == Button::C) {
        // Not a forfeit: the run is saved, and its EXPL row says which round.
        host.leaveArena();
    }
}

void ArenaScreen::open(int ownSlot) {
    view_ = TourneyView::Bracket;
    cursor_ = ownSlot;
}

}  // namespace mal
