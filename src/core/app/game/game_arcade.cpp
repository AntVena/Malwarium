#include "core/app/game.h"

#include <cstdio>

#include "tunables.h"
#include "core/content/content_arcade.h"
#include "core/content/items/pools.h"
#include "core/model/lcg.h"
#include "core/ui/prose_page.h"

// game_arcade.cpp (GAMES): the arcade cabinets, a menu and a till. A cabinet starts a minigame that
// exists elsewhere, waits for it to end as it always ends, and pays. No game knows the arcade is
// there: the start call hands it the goal and the pace.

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
        case Nav::PortKnock:    return arcadeGameByKind(ArcadeGameKind::PortKnock);
        default:                return nullptr;
    }
}

std::vector<ProseRow> Game::gameBriefRows() const {
    std::vector<ProseRow> out;
    const ArcadeGameDef* def = gameBriefDef();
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
    gameBrief_.open();
}

void Game::closeGameBrief() {
    gameBrief_.close();
}

void Game::toggleGameBrief() {
    if (gameBrief_.isOpen()) closeGameBrief();
    else openGameBrief();
}

// Called first by every minigame's input handler: true when the overlay took the press.
bool Game::onGameBriefInput(const ButtonEvent& ev) {
    if (!gameBrief_.isOpen()) return false;
    gameBrief_.onButton(gameBriefRows(), ev);
    return true;
}

void Game::drawGameBrief(Framebuffer& fb) const {
    gameBrief_.draw(fb, gameBriefDef()->displayName, gameBriefRows(), beat_);
}

// --- One cabinet (L3) ------------------------------------------------------

int Game::playStepMs(int baseMs) const {
    if (!arcade_ && !maint_) return baseMs;
    const int pct = atDifficulty(runDifficulty(), kArcadeSpeedPctEasy, kArcadeSpeedPctMedium,
                                 kArcadeSpeedPctHard);
    return baseMs * pct / 100;
}

void Game::openDetail() { show(Nav::Detail); }
void Game::closeDetail() { show(Nav::Submenu); }

void Game::startArcadeRun(int cabinet, ArcadeDifficulty dial) {
    if (!player_.op.tallies.cabinetOffered(cabinet)) return;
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
        case ArcadeGameKind::PortKnock:
            startPortKnock(dial);
            break;
        case ArcadeGameKind::Cryptogram: {
            // Only a SOLVED quote: the cabinet is a re-run, never a free way through the pool. It
            // is offered once enough are solved (ArcadeUnlock::QuotesSolved).
            const int quote = pickQuote(QuotePick::Solved);
            startCryptogram(quote, cryptogramExtraReveals(
                atDifficulty(dial, CryptogramTier::Easy, CryptogramTier::Medium,
                             CryptogramTier::Hard)));
            break;
        }
    }
    playSound(Sound::ArcadeStart);
}

void Game::quitArcadeRun() {
    arcade_.reset();
    show(Nav::Detail);
}

void Game::ensureFavouriteCabinet() {
    PetUpgrades& likes = player_.pet.upgrades;
    if (likes.favouriteCabinet) return;
    const ArcadeGameDef* pool[kArcadeMaxCabinets] = {};
    uint32_t n = 0;
    for (int i = 0; i < arcadeGameCount(); ++i)
        if (favouriteCabinetEligible(arcadeGames()[i])) pool[n++] = &arcadeGames()[i];
    likes.favouriteCabinet = pool[(lcgAdvance(rng_) >> 16) % n];
}

// --- The till --------------------------------------------------------------

void Game::finishArcadeRun(bool won, int score, int scoreMax) {
    // A finish only ever comes from a board a cabinet started.
    const ArcadeRun run = *arcade_;
    arcade_.reset();
    ArcadeTally& tally = player_.op.tallies.arcade[run.cabinet];
    ArcadeResult result = run.settled(won, score, scoreMax, tally.best);
    ensureFavouriteCabinet();
    PetUpgrades& likes = player_.pet.upgrades;
    const int favourite = static_cast<int>(likes.favouriteCabinet - arcadeGames());
    result.favourite = run.cabinet == favourite;
    if (result.favourite && !likes.cabinetFound) {
        likes.cabinetFound = true;
        log_.pushf(LogEventType::ItemUsed, "FAV %s", likes.favouriteCabinet->displayName);
    }
    if (won) result.treat = takeDrawn(kArcadeTreatPool, kArcadeTreatPoolCount);
    if (won && run.cabinet == player_.op.tallies.hotCabinet) {
        result.cacheId = arcadeHotCacheId(run.difficulty);
        takeFoundCache(result.cacheId);
        player_.op.tallies.moveHotCabinet(lcgAdvance(rng_) >> 16, favourite);
        result.nowHot = player_.op.tallies.hotCabinet;
    }
    arcadeScreen_.showResult(result);
    player_.op.bits += result.bits;
    player_.pet.model.setHappiness(player_.pet.model.happiness() +
                                    arcadeHappy(result.favourite));

    ++tally.plays;
    if (won) ++tally.wins;
    if (result.newBest) tally.best = score;
    if (won) cueEmote(Emote::Tune);
    gainBond(BondSource::Games, kBondGameBp);
    markSaveDirty();
    show(Nav::ArcadeResult);
    playSound(result.newBest ? Sound::NewBest : won ? Sound::GameWin : Sound::GameLose);
}

}  // namespace mal
