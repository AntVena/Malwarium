#include "core/app/game/arcade_screen.h"

#include "tunables.h"
#include "core/app/operator.h"
#include "core/content/registry.h"
#include "core/ui/arcade_screen.h"
#include "core/ui/layout.h"

namespace mal {

void ArcadeScreen::stepList(const ArcadeHost& host, int dir) {
    row_ = stepRow(row_, arcadeGameCount(), dir,
                   [&host](int r) { return host.operatorRecord().tallies.cabinetOffered(r); });
}

void ArcadeScreen::onList(ArcadeHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::A) {
        stepList(host, +1);
    } else if (ev.button == Button::B) {
        if (host.operatorRecord().tallies.cabinetOffered(row_)) host.openDetail();
    } else if (ev.button == Button::C) {
        host.leaveToCarousel();
    }
}

void ArcadeScreen::onCabinet(ArcadeHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::A) {
        difficulty_ = static_cast<ArcadeDifficulty>(
            stepRow(static_cast<int>(difficulty_), kArcadeDifficulties, +1));
    } else if (ev.button == Button::B) {
        host.startArcadeRun(row_, difficulty_);
    } else if (ev.button == Button::C) {
        host.closeDetail();
    }
}

void ArcadeScreen::drawList(Framebuffer& fb, const ArcadeHost& host) const {
    int rows[kArcadeMaxCabinets] = {0};
    ArcadeListView v;
    v.rows = rows;
    v.n = host.operatorRecord().tallies.cabinetsOffered(rows);
    v.tallies = host.operatorRecord().tallies.arcade;
    v.cursor = row_;
    v.hot = host.operatorRecord().tallies.hotCabinet;
    v.beat = host.screenBeat();
    drawArcadeList(fb, host.content(), v);
}

void ArcadeScreen::drawCabinet(Framebuffer& fb, const ArcadeHost& host) const {
    const OperatorTallies& tallies = host.operatorRecord().tallies;
    ArcadeCabinetView v;
    v.difficulty = difficulty_;
    v.tally = tallies.arcade[row_];
    if (row_ == tallies.hotCabinet)
        v.hotCache = host.content().item(arcadeHotCacheId(difficulty_))->displayName;
    drawArcadeCabinet(fb, host.content(), arcadeGames()[row_], v);
}

void ArcadeScreen::drawResult(Framebuffer& fb, const ArcadeHost& host) const {
    const ArcadeResult& r = result_;
    ArcadeResultView v;
    v.won = r.won;
    v.score = r.score;
    v.scoreMax = r.scoreMax;
    v.best = host.operatorRecord().tallies.arcade[r.cabinet].best;
    v.newBest = r.newBest;
    v.bits = r.bits;
    v.happy = kArcadePlayHappy;
    if (r.cacheId) {
        v.cache = host.content().item(r.cacheId)->displayName;
        v.nowHot = arcadeGames()[r.nowHot].displayName;
    }
    drawArcadeResult(fb, arcadeGames()[r.cabinet], v);
}

}  // namespace mal
