// game_achievements.cpp: earning achievements (save v40): the sweep that unlocks every countable
// row, the payout, and the home-screen banner, the only way the device tells a player. The
// uncountable rows (AchSeries::Event) are fired from wherever they happen.
//
// The catalogue is data (content/content_achievements.cpp): a new row touches nothing here, and a
// new REWARD is one case in applyAchievementRewards().
#include "core/app/achievement_goals.h"
#include "core/app/achievement_progress.h"
#include "core/app/game.h"
#include "core/content/content_backgrounds.h"  // the places an achievement pays out

#include <cstdio>
#include <cstring>

namespace mal {

bool Game::hasAchievement(const char* id) const {
    const AchievementDef* d = achievementById(id);
    return d && player_.op.reveals.achEarned.has(d->wire);
}

void Game::unlockAchievement(const char* id) {
    const AchievementDef* d = achievementById(id);
    if (!d || player_.op.reveals.achEarned.has(d->wire)) return;
    player_.op.reveals.achEarned.add(d->wire);
    cueEmote(Emote::Sparkle);
    applyAchievementRewards(*d);
    char line[kSaveTextCap];
    std::snprintf(line, sizeof(line), "* %s", d->displayName);
    log_.push(LogEventType::ItemGained, line);
    // It was not earned a moment ago, so a place it pays for is new.
    for (const BackgroundDef& b : kBackgrounds)
        if (b.earnedById && std::strcmp(b.earnedById, id) == 0) announceBackground(b.scene);
    markSaveDirty();
}

void Game::applyAchievementRewards(const AchievementDef& d) {
    for (const AchievementReward& r : d.rewards) {
        switch (r.kind) {
            case AchievementReward::Kind::None:
                break;
            case AchievementReward::Kind::Bits:
                player_.op.bits += r.magnitude;
                break;
            case AchievementReward::Kind::Item:
                if (r.id && registry_.item(r.id)) player_.bag.add(r.id, r.magnitude);
                break;
        }
    }
}

int Game::achValue(const AchievementDef& d) const {
    return achievementProgress(d,
                               {player_.op, player_.pet, registry_,
                                static_cast<int>(air_.roster().size())});
}

void Game::sweepAchievements() {
    sweepCollectedItems();
    // The rungs of one ladder stand together in the table and count the same thing, some by
    // walking every creature or item, so the count is kept from one rung to the next.
    const AchievementDef* counted = nullptr;
    int value = 0;
    for (int i = 0; i < kAchievementCount; ++i) {
        const AchievementDef& d = kAchievements[i];
        if (player_.op.reveals.achEarned.has(d.wire)) continue;
        const int goal = achievementGoal(d);
        if (goal <= 0) continue;   // an Event row
        if (!counted || d.series != counted->series || d.param != counted->param ||
            d.key != counted->key) {
            counted = &d;
            value = achValue(d);
        }
        if (value >= goal) unlockAchievement(d.id);
    }
}

WireSet<kAchievementWireCap> Game::achUnannounced() const {
    // Off the catalogue: a number no row has any more has nothing to announce.
    WireSet<kAchievementWireCap> out;
    for (int i = 0; i < kAchievementCount; ++i) {
        const int wire = kAchievements[i].wire;
        if (player_.op.reveals.achEarned.has(wire) && !player_.op.reveals.achNotified.has(wire))
            out.add(wire);
    }
    return out;
}

const AchievementDef* Game::achBanner() const {
    if (!achBanner_.showing()) return nullptr;
    for (int i = 0; i < kAchievementCount; ++i)
        if (kAchievements[i].wire == achBanner_.wire()) return &kAchievements[i];
    return nullptr;
}

const EggLineDef* Game::achEggLineUnlocked(const AchievementDef& d) const {
    for (const EggLineDef* line : registry_.allEggLines())
        if (line && line->gatedBy && std::strcmp(line->gatedBy, d.id) == 0) return line;
    return nullptr;
}

bool Game::achBannerHeld() const {
    // A burst never holds the home screen, whatever is in it.
    if (achBanner_.count() != 1) return false;
    const AchievementDef* d = achBanner();
    return d && achEggLineUnlocked(*d) != nullptr;
}

void Game::dismissAchievementBanner() {
    player_.op.reveals.achNotified.addAll(achBanner_.covers());
    achBanner_.clear();
    markSaveDirty();
    dirty_ = true;
}

void Game::tickAchievementBanner() {
    // Only a banner that was shown marks anything announced, so an unlock earned during a
    // fight waits until the player is home. A HELD one has no deadline: a press retires it.
    if (achBanner_.expired(nowMs_) && !achBannerHeld()) dismissAchievementBanner();
    if (achBanner_.showing()) return;                     // one at a time
    // Anywhere but the idle home screen the player is in the middle of something.
    if (face_ != Face::Pet || nav_ != Nav::Idle) return;
    const WireSet<kAchievementWireCap> due = achUnannounced();
    // More than a few, as after an update, share one "N UNLOCKED" banner naming the first.
    const AchievementDef* first = nullptr;
    for (int i = 0; i < kAchievementCount && !first; ++i)
        if (due.has(kAchievements[i].wire)) first = &kAchievements[i];
    if (!first) return;
    if (due.size() > kAchBannerBurstMax) achBanner_.composeBurst(first->wire, due);
    else achBanner_.compose(first->wire);
    // What it says decides how long it needs.
    achBanner_.open(beat_, Deadline::in(nowMs_, achPlateDwellMs(achBannerCopy())));
    dirty_ = true;
    playSound(Sound::Achievement);
}

AchPlateCopy Game::achBannerCopy() const {
    const AchievementDef* d = achBanner();
    if (!d) return {};
    return achPlateCopy(*d, achEggLineUnlocked(*d), achBanner_.count(), registry_);
}

}  // namespace mal
