#include "core/app/game.h"

#include <cstdio>

#include "tunables.h"
#include "core/content/content_arcade.h"
#include "core/content/content_quotes.h"
#include "core/ui/prose_page.h"

// game_arcade.cpp (GAMES): the arcade cabinets, a menu and a till. A cabinet starts a minigame that
// exists elsewhere, waits for it to end as it always ends, and pays. No game knows the arcade is
// there: the goal and the pace a run needs are handed to it at the start call.
//
// The payout is mostly flat; kArcadePlayBits in tunables.h says why.

namespace mal {

// --- Mid-play RULES overlay --------------------------------------------------

const ArcadeGameDef* Game::gameBriefDef() const {
    switch (nav_) {
        case Nav::Stacker:      return arcadeGameByKind(ArcadeGameKind::Stacker);
        case Nav::Fragger:      return arcadeGameByKind(ArcadeGameKind::Fragger);
        case Nav::Isolation:    return arcadeGameByKind(ArcadeGameKind::Isolation);
        case Nav::Decryption:   return arcadeGameByKind(ArcadeGameKind::Decryption);
        case Nav::Cryptogram:   return arcadeGameByKind(ArcadeGameKind::Cryptogram);
        case Nav::ModalEggPick: return arcadeGameByKind(ArcadeGameKind::Clutch);
        case Nav::Chroma:       return arcadeGameByKind(ArcadeGameKind::Chroma);
        default:                return nullptr;
    }
}

std::vector<ProseRow> Game::gameBriefRows() const {
    std::vector<ProseRow> out;
    const ArcadeGameDef* def = gameBriefDef();
    if (!def) return out;
    // A hatch says first what the egg stakes on the board, which is less than it looks.
    if (hatchGameLive()) out.push_back(hatchBriefLeadRow());
    for (int i = 0; i < def->briefCount; ++i) {
        ProseRow r;
        r.label = def->brief[i].heading;
        std::snprintf(r.body.buf, sizeof(r.body.buf), "%s", def->brief[i].text);
        out.push_back(r);
    }
    return out;
}

void Game::openGameBrief() {
    if (!gameBriefDef()) return;
    gameBrief_.open();
    dirty_ = true;
}

void Game::closeGameBrief() {
    gameBrief_.close();
    dirty_ = true;
}

void Game::toggleGameBrief() {
    if (gameBrief_.isOpen()) closeGameBrief();
    else openGameBrief();
}

// Called first by every minigame's input handler: true when the overlay took the press.
bool Game::onGameBriefInput(const ButtonEvent& ev) {
    if (!gameBrief_.isOpen()) return false;
    if (gameBrief_.onButton(gameBriefRows(), ev)) dirty_ = true;
    return true;
}

void Game::drawGameBrief(Framebuffer& fb) const {
    const ArcadeGameDef* def = gameBriefDef();
    gameBrief_.draw(fb, def ? def->displayName : "RULES", gameBriefRows(), beat_);
}

// --- The cabinet list (L2) -------------------------------------------------
//
// A locked cabinet is ABSENT, as in the Rig Shop (RigAccount::offered): a menu does not advertise a
// door the player has no key to. The cursor stays a ROSTER index (ArcadeScreen::row).

bool Game::arcadeCabinetOffered(int i) const {
    if (i < 0 || i >= arcadeGameCount()) return false;
    switch (arcadeGames()[i].unlock) {
        case ArcadeUnlock::Always: return true;
        case ArcadeUnlock::QuotesSolved: return player_.op.tallies.quotesSolved() >=
            kQuoteArcadeUnlockWins;
    }
    return true;
}

int Game::arcadeOfferedRows(int* out, int max) const {
    int n = 0;
    for (int i = 0; i < arcadeGameCount() && n < max; ++i)
        if (arcadeCabinetOffered(i)) out[n++] = i;
    return n;
}

// --- One cabinet (L3) ------------------------------------------------------

int Game::playStepMs(int baseMs) const {
    if (!arcade_ && !(maint_ && maint_->boardLive())) return baseMs;
    const int pct = atDifficulty(runDifficulty(), kArcadeSpeedPctEasy, kArcadeSpeedPctMedium,
                                 kArcadeSpeedPctHard);
    const int ms = baseMs * pct / 100;
    return ms < 1 ? 1 : ms;
}

void Game::openDetail() { show(Nav::Detail); }
void Game::closeDetail() { show(Nav::Submenu); }

void Game::startArcadeRun(int cabinet, ArcadeDifficulty dial) {
    if (!arcadeCabinetOffered(cabinet)) return;
    arcade_ = ArcadeRun::started(cabinet, dial);
    const ArcadeGameKind kind = arcadeGames()[arcade_->cabinet].kind;
    switch (kind) {
        case ArcadeGameKind::Stacker:
        case ArcadeGameKind::Fragger:
            // As MAINT starts them. FRAGGER is ENDLESS: kFraggerWinScore is the till's line.
            beginPlayedGame(kind);
            break;
        case ArcadeGameKind::Clutch:
            static_assert(kArcadeClutchRoundsHard <= kEggPickMaxRounds);
            startEggPick(atDifficulty(dial, kArcadeClutchRoundsEasy, kArcadeClutchRoundsMedium,
                                      kArcadeClutchRoundsHard));
            break;
        case ArcadeGameKind::Isolation:
            // ENDLESS: kArcadeIsolationWinBytes is the till's line.
            startIsolation(/*goalDots=*/0);
            break;
        case ArcadeGameKind::Decryption:
            startDecryption(dial);
            break;
        case ArcadeGameKind::Chroma:
            // ENDLESS. The dial is the window's pace, and HARD also turns switching on.
            startChroma(/*rounds=*/0, playStepMs(kChromaWindowMs),
                        dial == ArcadeDifficulty::Hard ? ChromaWater::Switching
                                                       : ChromaWater::Steady);
            break;
        case ArcadeGameKind::Cryptogram: {
            // Only a SOLVED quote: the cabinet is a re-run, never a free way through the pool.
            const int quote = pickQuote(QuotePick::SolvedOnly);
            if (quote < 0) {
                arcade_.reset();
                return;
            }
            startCryptogram(quote, cryptogramExtraReveals(
                atDifficulty(dial, CryptogramTier::Easy, CryptogramTier::Medium,
                             CryptogramTier::Hard)));
            break;
        }
    }
    dirty_ = true;
    playSound(Sound::ArcadeStart);
}

// --- The till --------------------------------------------------------------

void Game::finishArcadeRun(bool won, int score, int scoreMax) {
    // A finish only ever comes from a board a cabinet started.
    const ArcadeRun run = *arcade_;
    arcade_.reset();
    const ArcadeResult result = run.settled(won, score, scoreMax, arcadeBest(run.cabinet));
    arcadeScreen_.showResult(result);
    player_.op.bits += result.bits;
    player_.pet.model.setHappiness(player_.pet.model.happiness() + kArcadePlayHappy);

    ++player_.op.tallies.arcadePlays[run.cabinet];
    if (won) ++player_.op.tallies.arcadeWins[run.cabinet];
    if (result.newBest) player_.op.tallies.arcadeBest[run.cabinet] = score;
    if (won) cueEmote(Emote::Tune);
    gainBond(BondSource::Games, kBondGameBp);
    markSaveDirty();

    cursor_ = carouselSlotOf(SubmenuId::Games);
    show(Nav::ArcadeResult);
    playSound(result.newBest ? Sound::NewBest : won ? Sound::GameWin : Sound::GameLose);
}

}  // namespace mal
