// game_achievements.cpp: the player's side of the achievement system (save v40). The
// earned/notified bitsets, the per-tick sweep that unlocks every countable row, the reward
// payout, and the home-screen banner queue that is the ONLY way an unlock reaches a player
// on a device with no achievement browser.
//
// The catalogue itself is data (content/content_achievements.cpp), how far along a row is
// is read by app/achievement_progress.h, and what it is measured against by
// app/achievement_goals.h. Adding an achievement touches none of this file; a new REWARD is
// one case in applyAchievementRewards().
//
// The handful of rows that can't be swept (AchSeries::Event: the moment leaves no counter
// behind) are fired by hand from wherever they happen.
#include "core/app/achievement_goals.h"
#include "core/app/achievement_progress.h"
#include "core/app/game.h"
#include "core/content/content_backgrounds.h"  // the places an achievement pays out

#include <cstdio>
#include <cstring>

namespace mal {

bool Game::hasAchievement(const char* id) const {
    const AchievementDef* d = achievementById(id);
    return d && achBit(player_.op.reveals.achEarned, d->wire);
}

void Game::unlockAchievement(const char* id) {
    const AchievementDef* d = achievementById(id);
    // An unknown id is a call site naming a row that no longer exists. Ignore it. The
    // native gate catches the typo, so a device in the field never crashes on it.
    if (!d || achBit(player_.op.reveals.achEarned, d->wire)) return;   // unknown / already earned
    setAchBit(player_.op.reveals.achEarned, d->wire);
    cueEmote(Emote::Sparkle);
    applyAchievementRewards(*d);
    char line[kSaveTextCap];
    std::snprintf(line, sizeof(line), "* %s", d->displayName);
    log_.push(LogEventType::ItemGained, line);
    // ...and whatever PLACE this row pays out, if any. Cheaper than the ask-before /
    // ask-after the other three grants have to do: the early return above already
    // established the bit was clear, so a background keyed on this id was unowned a
    // line ago and is owned now, with no second question to get wrong.
    for (const BackgroundDef& b : kBackgrounds)
        if (b.source == BackgroundSource::Achieve && b.earnedById &&
            std::strcmp(b.earnedById, id) == 0)
            announceBackground(b.scene);
    markSaveDirty();
    // The banner is raised by tickAchievementBanner() rather than here: an unlock lands
    // mid-combat or mid-walk as often as not, and the announcement belongs on the home
    // screen where the player is actually looking.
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
                // Straight into the bag: a Commendation Cache is opened from the VAULT
                // when the player chooses, so nothing here interrupts the player.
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
    // Adjacent rungs of one ladder share a series/key/param, and the table is authored
    // that way, so a one-entry memo spares the repeated walk over creatures/items/stacks
    // that the set-counting series do. Nothing here is exact-timing-sensitive: a row
    // lands within kAchSweepIntervalMs of its condition, which is well under one frame's
    // worth of noticing.
    AchSeries memoSeries = AchSeries::Event;
    const char* memoKey = nullptr;
    int memoParam = 0;
    int memoValue = 0;
    bool memoValid = false;
    for (int i = 0; i < kAchievementCount; ++i) {
        const AchievementDef& d = kAchievements[i];
        if (d.series == AchSeries::Event) continue;      // fired at its own site
        if (achBit(player_.op.reveals.achEarned,
                   d.wire)) continue;        // already earned: skip the work
        const int goal = achievementGoal(d);
        if (goal <= 0) continue;                          // kGoalAll on an unbounded series
        const bool sameAsMemo = memoValid && d.series == memoSeries &&
                                d.param == memoParam && d.key == memoKey;
        if (!sameAsMemo) {
            memoSeries = d.series;
            memoKey = d.key;
            memoParam = d.param;
            memoValue = achValue(d);
            memoValid = true;
        }
        if (memoValue >= goal) unlockAchievement(d.id);
    }
}

int Game::achPendingNotify() const {
    int n = 0;
    for (int i = 0; i < kAchievementCount; ++i) {
        const AchievementDef& d = kAchievements[i];
        if (achBit(player_.op.reveals.achEarned, d.wire) && !achBit(player_.op.reveals.achNotified,
                                                                    d.wire)) ++n;
    }
    return n;
}

const AchievementDef* Game::achBanner() const {
    if (!achBanner_.showing()) return nullptr;
    for (int i = 0; i < kAchievementCount; ++i)
        if (kAchievements[i].wire == achBanner_.wire()) return &kAchievements[i];
    return nullptr;
}

const EggLineDef* Game::achEggLineUnlocked(const AchievementDef& d) const {
    if (!d.id) return nullptr;
    for (const EggLineDef* line : registry_.allEggLines())
        if (line && line->gatedBy && std::strcmp(line->gatedBy, d.id) == 0) return line;
    return nullptr;
}

bool Game::achBannerHeld() const {
    // A COLLAPSED burst is never held, however many egg lines are inside it: that banner
    // is already saying "a lot happened", and holding the home screen hostage on a
    // firmware update that retro-awarded the back catalogue is the opposite of a favour.
    if (achBanner_.count() != 1) return false;
    const AchievementDef* d = achBanner();
    return d && achEggLineUnlocked(*d) != nullptr;
}

void Game::dismissAchievementBanner() {
    if (!achBanner_.showing()) return;
    setAchBit(player_.op.reveals.achNotified, achBanner_.wire());
    achBanner_.clear();
    markSaveDirty();
    dirty_ = true;
}

void Game::tickAchievementBanner() {
    // Retire the banner on screen, marking everything it spoke for as announced. Only
    // here: a banner that was never shown is never marked, so an unlock earned during a
    // fight waits until the player is home. A HELD banner has no deadline. It waits for
    // dismissAchievementBanner(), so the retire below must not see it. Everything after
    // that point is unchanged: one at a time, and only while the player is actually
    // looking at the home screen.
    if (achBanner_.showing() && achBanner_.expired(nowMs_) && !achBannerHeld()) {
        if (achBanner_.count() > 1) {
            for (int i = 0; i < kAchievementCount; ++i)
                if (achBit(player_.op.reveals.achEarned, kAchievements[i].wire))
                    setAchBit(player_.op.reveals.achNotified, kAchievements[i].wire);
        } else {
            setAchBit(player_.op.reveals.achNotified, achBanner_.wire());
        }
        achBanner_.clear();
        markSaveDirty();
        dirty_ = true;
    }
    if (achBanner_.showing()) return;                     // one at a time
    // The home screen, and only the home screen: the pet face, idle, nothing modal over
    // it. Anywhere else the player is mid-task and an interrupt would be noise.
    if (face_ != Face::Pet || nav_ != Nav::Idle) return;
    const int pending = achPendingNotify();
    if (pending == 0) return;
    // A long burst (usually a firmware update awarding many at once) collapses into one
    // "N UNLOCKED" banner that names the first of them, so the home screen stays usable.
    // Under the threshold they are announced properly, by name, one after another.
    for (int i = 0; i < kAchievementCount; ++i) {
        const AchievementDef& d = kAchievements[i];
        if (achBit(player_.op.reveals.achEarned, d.wire) && !achBit(player_.op.reveals.achNotified,
                                                                    d.wire)) {
            achBanner_.compose(d.wire, pending > kAchBannerBurstMax ? pending : 1);
            break;
        }
    }
    // Opened AFTER compose, because what the banner will say is what decides how long
    // it needs.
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
