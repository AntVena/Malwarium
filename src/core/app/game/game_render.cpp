#include "core/app/game.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "tunables.h"
#include "core/content/areas/area_defs.h"   // area(): the place a walk is happening in
#include "core/content/content_homes.h"     // sceneForCreature, where a pet lives
#include "core/render/camo.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/glitch.h"
#include "core/render/cloak.h"
#include "core/render/rain.h"
#include "core/render/palette.h"
#include "core/render/scenes.h"
#include "core/render/sprite.h"
#include "core/ui/carousel.h"
#include "core/ui/cfg_screen.h"
#include "core/ui/combat_screen.h"
#include "core/ui/expl_screen.h"
#include "core/ui/shiboleet_screen.h"
#include "core/ui/items_screen.h"
#include "core/ui/maint_screen.h"
#include "core/ui/modals.h"
#include "core/ui/mods_screen.h"
#include "core/ui/stat_pages.h"    // StatSources: what the STAT reader draws from
#include "core/ui/train_screen.h"
#include "core/ui/widgets.h"
#include "generated/assets.h"

namespace mal {

// --- Render ----------------------------------------------------------------

void Game::render(Framebuffer& fb) const { screenRow(nav_).draw(*this, fb); }

// The home screen on either face: the habitat (or the Hacker face's) under the carousel,
// with `cursor` the focused slot, or -1 with the carousel stowed.
void Game::drawHome(Framebuffer& fb, int cursor) const {
    if (face_ == Face::Hacker) hacker_.drawHome(fb, *this, cursor);
    else drawHabitat(fb, cursor);
}

SceneId Game::habitatScene() const {
    // The operator's own choice comes first, because this is their pet's home. AUTO
    // (SceneId::None) hands the question back to the creature: which place a pet
    // belongs in follows from its line and how it gets around
    // (content/content_homes.h), so an evolution walks into a new one with nothing
    // written down.
    if (player_.op.backgroundPick != SceneId::None) return player_.op.backgroundPick;
    return player_.pet.creature ? sceneForCreature(*player_.pet.creature) : SceneId::None;
}

SceneId Game::stageScene() const {
    // A fight inside an area is staged in that area, so the stage matches the EXPL
    // row the walk started from.
    if (walk_.active && walk_.sector >= 0 && walk_.sector < kAreaCount) {
        const SceneId s = area(walk_.sector).scene;
        if (s != SceneId::None) return s;
    }
    // An endless zone names its place on its own row.
    if (const EndlessZoneDef* z = walk_.zone(); z && z->scene != SceneId::None) return z->scene;
    // Everything else (a duel, an arcade bout, an area or zone whose place is
    // not authored yet) is fought where the pet lives, chosen background and all. A fight
    // always has a floor and it may as well have a horizon.
    //
    // The area WINS over the operator's pick on purpose. A background is an opinion
    // about home; an area is a fact about where the walk is, and a screen that let a
    // prize overwrite it would be one that could no longer tell you where you are.
    return habitatScene();
}

namespace {

// The explore status stack's text column: the left inset every line in it shares, and
// the width the flavor line wraps inside. One pair of numbers, because the height the
// stack reports (exploreStatusLines) and the width it is drawn to must match. A line
// measured at one width and drawn at another reports the wrong height.
constexpr int kExploreStatusX = 8;
constexpr int kExploreStatusW = kActiveW - 2 * kExploreStatusX;

// A flavor line gets two lines at most. A third would run into the achievement plate,
// which starts at kLivingTop + 42 (drawAchievementBanner), and every line the
// resolvers compose fits two, which test_explore_flavor_lines_fit holds them to.
constexpr int kExploreFlavorLines = 2;
// The row under the habitat's caption (a summoned menu's name, the first-run nudge).
constexpr int kCaptionBottom = kLivingTop + 4 + kFontH + 2;
// The explore readout's second line, under its badge.
constexpr int kBandwidthLineY = kCaptionBottom;
// Where the right-hand status column starts: the widest capture badge ("COOL 120s", or
// "HOT 120s" behind its glyph) stands clear of it.
constexpr int kStatusRightX = kActiveW - 92;

}  // namespace

int Game::habitatStatusTop() const {
    int y = kLivingTop + 4;
    if (walk_.active) y += exploreStatusLines() * (kFontH + 2) + 2;
    return y;
}

int Game::exploreStatusLines() const {
    if (!walk_.active) return 0;
    if (!walk_.flavor[0]) return 2;             // the badge + the Bandwidth readout
    const int wrapped = textWrapLines(walk_.flavor, kExploreStatusW);
    return 2 + (wrapped < 1 ? 1
                            : (wrapped > kExploreFlavorLines ? kExploreFlavorLines
                                                             : wrapped));
}

void Game::drawHabitat(Framebuffer& fb, int cursor) const {
    // The BACKGROUND pass. Composed against the shelf a resting pet's feet sit on, which
    // the bottom carousel track then covers, so a habitat backdrop's identity has to
    // live in its horizon band and its silhouette, and never in its floor.
    if (!drawScene(fb, habitatScene(), beat_, sceneGround(kLivingBottom)))
        fb.clear(palColor(Pal::PAPER));

    const SpriteData* pet = player_.pet.creature ? registry_.creatureSprite(*player_.pet.creature)
                                                 : nullptr;
    HabitatView view;
    view.pet = habitatBeat();
    view.sprite = pet;
    view.beat = beat_;
    // Clear of the caption row and the explore readout, which span the width: a gesture
    // with no room under them goes beside the pet's head.
    view.markCeiling = std::max(habitatStatusTop(), kCaptionBottom);
    home_.draw(fb, view);
    // The caption row is free: no menu summoned, no nudge, and no explore readout
    // hanging off the corner beside it.
    if (cursor < 0 && tipSeen(Tip::MenuOpened) && !walk_.active)
        home_.drawSquatLogin(fb, player_.pet.creature, beat_);

    drawHabitatPrompt(fb, pet);
    // The one-time menu nudge (game_onboard.cpp): until the carousel has been summoned
    // once on this device, the habitat says which button does it. It sits on the row a
    // summoned menu's name would take, which is free at idle by definition, and goes
    // for good the first time A or C is pressed here.
    if (nav_ == Nav::Idle && !tipSeen(Tip::MenuOpened)) {
        const char* nudge = "PRESS A FOR MENU";
        drawTextCentered(fb, kLivingTop + 4, nudge, palColor(Pal::INK));
    }

    drawHabitatStatusColumn(fb);
    drawAuditBadge(fb);
    if (walk_.active) drawExploreStatus(fb);
    // Over the corner readouts: these are the two that will not wait.
    drawFailingBanner(fb);
    drawHomeFlagBanner(fb);

    // The achievement announcement, over everything else in the living area (it is
    // transient, and the pet is still there underneath when it clears).
    drawAchievementBanner(fb);

    drawHabitatCarousel(fb, cursor);
}

void Game::drawHabitatPrompt(Framebuffer& fb, const SpriteData* pet) const {
    // Boot-Sector incubation prompt (redesign): an unhatched egg shows its
    // state ABOVE the egg sprite, in the gap below the carousel caption band
    // (kLivingTop+4, where a summoned menu name renders) so the two never overlap.
    // Before the second half it's the INCUBATING minutes; once decryptable it
    // flashes the hacker EXPLOIT symbol. Grayscale-safe: distinct glyph / INK text.
    if (player_.pet.inEggPhase()) {
        // Anchor to just above the egg; clamp below the caption band so it can never
        // ride up into a summoned menu name.
        const int petH = pet ? pet->h * kScaleNum / kScaleDen : 0;
        const int petTop = kLivingBottom - petH;
        const int minY = kLivingTop + 4 + kFontH + 3;   // one line below the caption
        if (eggCrackable()) {
            // The ⚡ override pip flashes, inviting a crack of the egg into the hatch
            // cinematic. It names B, the one-button way in (game_nav.cpp's idle case);
            // the A+C chord does the same and stays the shortcut for those who know
            // it. A distinct glyph + the label carry the meaning with no colour
            // channel. It only ever appears in the home stretch of the clock, so an
            // egg is never advertised a crack it can't take.
            if (pulseAt(beat_) == PulsePhase::Bright) {   // flash to draw the eye
                const SpriteData& glyph = ASSET_ICON_OVERRIDE_PIP;
                const int blockH = glyph.h + 2 + kFontH;
                int gy = petTop - 6 - blockH;
                if (gy < minY) gy = minY;
                drawSprite(fb, glyph, 0, (kActiveW - glyph.frameW) / 2, gy);
                const char* hint = "B HATCH";
                drawTextCentered(fb, gy + glyph.h + 2, hint, palColor(Pal::INK));
            }
        } else {
            // M:SS, counting down. Seconds are the point: a minutes-only readout
            // sits on the same number for a minute at a time, which reads as a
            // stalled egg rather than a waiting one. The label is for the player who
            // has never seen an egg: bare digits over one could as well be a timer
            // running OUT. Repaint comes free from the heartbeat (game_core.cpp),
            // which marks every beat dirty regardless of whether the model moved.
            char prompt[24];
            const unsigned totalSecs = player_.pet.bootHatchRemainMs / 1000u;
            std::snprintf(prompt, sizeof prompt, "HATCHES IN %u:%02u",
                          totalSecs / 60u, totalSecs % 60u);
            int py = petTop - 6 - kFontH;
            if (py < minY) py = minY;
            drawTextCentered(fb, py, prompt, palColor(Pal::INK));
        }
    } else if (player_.pet.model.isHungry()) {
        if (pulseAt(beat_) == PulsePhase::Bright) {
            const SpriteData& icon = ASSET_UI_ALERT_HUNGER;
            drawSprite(fb, icon, 0, kActiveW - icon.frameW - 4, habitatStatusTop());
        }
    }
}

void Game::drawUrgentPlate(Framebuffer& fb, const char* head, const char* act) const {
    const int by = std::max(kLivingTop + 26, habitatStatusTop() + 3);
    fb.fillRect(0, by - 3, kActiveW, 2 * (kFontH + 3) + 3, palColor(Pal::PAPER));
    drawTextCentered(fb, by, head, palColor(Pal::HOT));
    drawTextCentered(fb, by + kFontH + 3, act, palColor(Pal::INK));
}

void Game::drawFailingBanner(Framebuffer& fb) const {
    // FAILING: a pet at 5/5 errors is lost when kCsfDyingGraceMs of powered-on time
    // runs out (tickLifecycle), and the ways back are a Yubi-Cookie or a stored Daemon
    // sold for a HOTFIX. A banner that counts it down and names the rescue is the least
    // a player walking up to the device is owed.
    if (const int32_t leftMs = failingLeftMs(); leftMs >= 0) {
        const uint32_t left = static_cast<uint32_t>(leftMs);
        char head[24];
        std::snprintf(head, sizeof head, "FAILING - %u:%02u LEFT",
                      static_cast<unsigned>(left / 60000u),
                      static_cast<unsigned>((left / 1000u) % 60u));
        const char* rescue = yubiReady()      ? "B: FEED THE YUBI-COOKIE"
                           : daemonOnRack()   ? "ARCH: SELL FOR A HOTFIX"
                           : player_.pet.grants.yubiSpent    ? "NOTHING CAN SAVE IT NOW"
                                              : "ONLY A YUBI-COOKIE SAVES IT";
        drawUrgentPlate(fb, head, rescue);
    }
}

// On FAILING's plate and in its place, so a dying pet comes first.
bool Game::homeFlagBannerUp() const {
    return linkPlay_.homeFlag() && player_.pet.model.careBranch() != CareBranch::Dying;
}

void Game::drawHomeFlagBanner(Framebuffer& fb) const {
    if (!homeFlagBannerUp()) return;
    const uint32_t left = (linkPlay_.homeFlag()->ends.leftMs(nowMs_) + 999) / 1000u;
    char head[28];
    std::snprintf(head, sizeof head, "HOME NET FLAG %u:%02u", static_cast<unsigned>(left / 60u),
                  static_cast<unsigned>(left % 60u));
    char who[28];
    std::snprintf(who, sizeof who, "%s  A+C: LINK", linkPlay_.homeFlag()->tag);
    drawUrgentPlate(fb, head, who);
}

void Game::drawHabitatStatusColumn(Framebuffer& fb) const {
    // Where the top-LEFT status column starts. Three unrelated things want this
    // corner. The SD flash, the buff row, and (while the mode runs) the explore
    // status stack drawn further down, so the origin is computed once here and
    // all of them hang off it. Explore wins the corner outright because its lines
    // are the live readout; the rest slide below the block it occupies.
    const int statusY = habitatStatusTop();

    // SD-present flash: clear of the hunger alert (top-right) and the carousel
    // tracks (top/bottom bands). A distinct icon shape + slot so it reads in
    // grayscale.
    if (sdIconVisible()) {
        const SpriteData& icon = ASSET_ICON_SYS_SD;
        drawSprite(fb, icon, 0, 4, statusY);
    }

    // Stacked below the SD icon slot, or at its spot if SD is absent.
    drawBuffRow(fb, statusY + (sdIconVisible() ? ASSET_ICON_SYS_SD.h + 4 : 0));
}

// The armed item buffs. The STAT BUFFS page (page 2) is the full description, this is just
// "something is currently armed." Each shows the icon of the ITEM that armed it, resolved
// through the same itemIcon() the inventory uses, so a row that gains bespoke art needs no
// edit here; the bracketed text tag is the fallback for an id that resolves to nothing, which
// keeps the cue a shape-or-word rather than colour either way.
void Game::drawBuffRow(Framebuffer& fb, int top) const {
    int bx = 4, by = top;
    // The row wraps short of the right column, which the capture badge stands in.
    const auto place = [&](int w) {
        if (bx + w > kStatusRightX) { bx = 4; by += kRowIcon + 4; }
        const int x = bx;
        bx += w + 4;
        return x;
    };
    const auto marker = [&](const char* itemId, const char* tag) {
        if (const SpriteData* icon = itemIcon(registry_, itemId)) {
            const int x = place(icon->frameW);
            drawSprite(fb, *icon, 0, x, by - 2);
        } else {
            const int x = place(textWidth(tag));
            drawText(fb, x, by, tag, palColor(Pal::INK));
        }
    };
    const Pet& pet = player_.pet;
    if (pet.grants.shieldActive) marker("restore_point", "[SHLD]");
    if (pet.armed.trojanDivert) marker("ambig_usb", "[USB]");
    // The rest of the USB port. The branch override is ONE slot, so it draws one
    // marker either way; the soak names the weaker of its two devices, since which
    // one armed it isn't tracked (the factor is) and both share the family glyph.
    if (pet.usb.branch == BranchOverride::Bad) marker("bad_usb", "[BAD]");
    else if (pet.usb.branch == BranchOverride::Good) marker("signed_usb", "[SGND]");
    if (pet.usb.soakFactor > 1) marker("sandbox_usb", "[SOAK]");
    // The hold gets a badge over any of them: it is why STAT's EVOLVE row reads MAX
    // on a pet that plainly has a successor, so the habitat has to say it is there.
    if (pet.usb.hold) marker("halt_usb", "[HELD]");
    if (backupShieldArmed()) marker("backup_drive", "[BKUP]");
    // The two DeepWeb Dive depth buffs record only that they are armed, not which of the
    // several items did it, so each shows the first of its family.
    if (diveArming().depthMultiplier > 1) marker("deep_learning_module", "[DEEP]");
    if (pet.armed.deepWebStartDepth != -1) marker("backdoor_bell", "[BELL]");
    // FRESH PATCH comes from an update, so there is no item to show. What it GIVES
    // reads instead: the fight screen's power glyph and the gain.
    if (patchBuffArmed()) {
        const SpriteData& power = ASSET_ICON_FIGHT_PWR;
        char gain[8];
        std::snprintf(gain, sizeof gain, "+%d%%", kPatchBuffPowerPct);
        const int x = place(power.frameW + 2 + textWidth(gain));
        const int mid = by - 2 + kRowIcon / 2;   // the item icons' centre
        drawSpriteTinted(fb, power, 0, x, mid - power.h / 2, palColor(Pal::CALM));
        drawText(fb, x + power.frameW + 2, mid - kFontH / 2, gain, palColor(Pal::CALM));
    }
}

void Game::drawAuditBadge(Framebuffer& fb) const {
    // Audit capture-phase badge: top-RIGHT, below the hunger alert's 20px slot. Surfaces
    // the AuditCapture SM phase (ARM / HOT <s>s / COOL <s>s), so the hot window AND the
    // re-arm cooldown (radio off; a handshake can't be captured then) are visible on screen.
    // On a walk the readout spans the width, and the one line of it with room beside it is
    // the Bandwidth's.
    char badge[16];
    if (!captureBadge(badge, sizeof badge)) return;
    const int by = walk_.active ? kBandwidthLineY : kLivingTop + 30;
    const int bx = kActiveW - textWidth(badge) - 4;
    drawText(fb, bx, by, badge, palColor(Pal::INK));
    // The Hot phase is the one worth catching from across the room, so where there is height
    // for it, it takes a glyph as well; the word stays either way, which is what keeps the
    // badge grayscale-safe.
    if (walk_.active || air_.capture().phase() != AuditPhase::Hot) return;
    const SpriteData& hot = ASSET_ICON_AUDIT_HOT;
    drawSprite(fb, hot, 0, bx - hot.frameW - 2, by - (hot.h - kFontH) / 2);
}

ExploreBadgeMode Game::exploreBadgeMode() const {
    // An endless zone shows DEPTH; a re-armed CLEARED sub counts down to the next rung while
    // auto-progress is armed (NEXT IN n) and otherwise shows FARMING (its boss is done); an
    // unlocked sub-boss shows BOSS READY; otherwise WINS n/10 progress.
    if (walk_.zone()) return ExploreBadgeMode::Depth;
    if (player_.op.world.subAreaCleared(walk_.sector, walk_.sub))
        return player_.op.autoProgress ? ExploreBadgeMode::AutoNext : ExploreBadgeMode::Farming;
    if (player_.op.world.subBossReady(walk_.sector, walk_.sub)) return ExploreBadgeMode::BossReady;
    return ExploreBadgeMode::Wins;
}

void Game::drawExploreStatus(Framebuffer& fb) const {
    // Explore-mode badge: a status line under the top track while the mode
    // runs. The armed sub-area + WINS n/10 (or BOSS READY). Dual-coded, grayscale-safe.
    // A brief event-flavor tick sits just below it. The badge label is the area's short
    // name + the 1-based sub number (e.g. "CITRUS 3"): compact + collision-free.
    const ExploreBadgeMode mode = exploreBadgeMode();
    char label[20];
    exploreBadgeLabel(label, sizeof(label));
    // the FARMING badge shows Bandwidth (the farming pool) in place of the streak:
    // "FARM n/max" while it lasts (full loot), "FARM LOW" once depleted (decayed).
    // AUTO-NEXT takes the same slot when the walk is stepping itself, and takes the
    // streak instead: the pool is spelled out on the status line right below, and
    // the question a hands-off run leaves open is when it moves on, not what is left
    // in a shield the operator is not spending by hand.
    int badgeCount = walk_.streak, badgeMax = kExploreStreakToBoss;
    if (mode == ExploreBadgeMode::Farming) {
        badgeCount = bandwidth_.level(); badgeMax = bandwidthMax();
    }
    drawExploreBadge(fb, label, badgeCount, badgeMax, mode);
    // Bandwidth is the per-fight fragmentation shield, so it drains on every
    // explore fight. It shows all the time, beyond the Farming badge, so the player
    // can watch it and decide when to defrag or come home. CALM while it lasts,
    // WARN + "LOW" once dry (dual-coded).
    {
        char bw[20];
        // Line 2 of the block exploreStatusLines() counts; anything else that
        // wants this corner starts below the whole block (habitatStatusTop).
        const int bwLineY = kBandwidthLineY;
        if (bandwidth_.level() > 0) {
            std::snprintf(bw, sizeof(bw), "BW %d/%d", bandwidth_.level(), bandwidthMax());
            drawText(fb, kExploreStatusX, bwLineY, bw, palColor(Pal::CALM));
        } else {
            std::snprintf(bw, sizeof(bw), "BW 0/%d LOW", bandwidthMax());
            drawText(fb, kExploreStatusX, bwLineY, bw, palColor(Pal::WARN));
        }
        // Wrapped, not clipped: a flavor line names the item it found, and the
        // longest of those is wider than the column. Plain text would cut the tail
        // with no ellipsis, and the tail says where the reward went.
        if (walk_.flavor[0])
            drawTextWrapped(fb,
                            {kExploreStatusX, bwLineY + kFontH + 2, kExploreStatusW, kFontH + 2,
                             kExploreFlavorLines},
                            {walk_.flavor, palColor(Pal::INK_DIM)});
    }
}

void Game::drawHabitatCarousel(Framebuffer& fb, int cursor) const {
    // Grey out the care/combat slots while the pet is still an egg. EXPL's globe turns
    // while AUTO-PROGRESS is armed: the walk runs in the background, and the shelf is
    // the screen that is always up.
    CarouselMarks marks;
    for (int i = 0; i < kCarouselSlots; ++i) {
        const SubmenuId id = carouselSlots()[i].id;
        if (slotLocked(id)) marks.locked |= (1u << i);
        if (id == SubmenuId::Expl && player_.op.autoProgress && walk_.active)
            marks.spin |= (1u << i);
    }
    // The slots the pet needs visited (game_onboard.cpp) stay lit with a "!" beside
    // them: the shelf is always up at idle, so it is where a need is seen first.
    // CFG's CARE ALERTS switch turns the marks off; the needs behind them stand.
    if (settings_.careAlerts) careAttention(marks.attention, marks.urgent);
    drawCarousel(fb, cursor, settings_.uiMode, beat_, marks);
}

Game::AchBannerCopy Game::achBannerCopy() const {
    AchBannerCopy c;
    const AchievementDef* d = achBanner();
    if (!d) return c;
    // The one announcement that is not just news: an unlock that put a NEW KIND OF EGG
    // in the hatch menu. It gets the held plate (a different colour, its own copy, and
    // no deadline), because it is the only banner with an instruction in it, and a
    // three-second window is no way to deliver one.
    const EggLineDef* eggLine = achBanner_.count() == 1 ? achEggLineUnlocked(*d) : nullptr;
    c.held = eggLine != nullptr;
    c.kicker = c.held ? "NEW EGG LINE" : "ACHIEVEMENT";

    // A burst says how many first and names one of them, so a long back-catalogue drop
    // still tells the player something specific about what they got.
    if (achBanner_.count() > 1)
        std::snprintf(c.name, sizeof(c.name), "%d UNLOCKED", achBanner_.count());
    else if (c.held)
        // The LINE, not the achievement that earned it: "Hash Collision" is the thing
        // they just did, and "Metamorphic" is the thing they can now do about it. Only
        // one of those belongs on a banner whose whole job is to point at the hatch.
        std::snprintf(c.name, sizeof(c.name), "%s", eggLine->displayName);
    else
        std::snprintf(c.name, sizeof(c.name), "%s", d->displayName);

    // The third line is the reward, so the player knows a Commendation Cache is
    // waiting in the VAULT.
    int rewardBits = 0;
    const char* rewardItem = nullptr;
    for (const AchievementReward& r : d->rewards) {
        if (r.kind == AchievementReward::Kind::Bits) rewardBits += r.magnitude;
        else if (r.kind == AchievementReward::Kind::Item && r.id)
            if (const ItemDef* it = registry_.item(r.id)) rewardItem = it->displayName;
    }
    if (c.held)
        // A held plate says where to go and how to dismiss it. The rewards are still
        // paid; they are simply not what this banner is for.
        std::snprintf(c.reward, sizeof(c.reward), "ARCH > NEW EGG - ANY KEY");
    else if (achBanner_.count() > 1)
        std::snprintf(c.reward, sizeof(c.reward), "%s +MORE", d->displayName);
    else if (rewardItem && rewardBits > 0) {
        // Two rewards on one line is the only combination too wide for the plate:
        // "+400 BITS + COMMENDATION CACHE" is 30 characters against a 28-character
        // canvas. The currency abbreviates to the B the shop prices already use, which
        // buys back the three characters the pair needs.
        std::snprintf(c.reward, sizeof(c.reward), "+%d BITS + %s", rewardBits, rewardItem);
        if (textWidth(c.reward) > kActiveW)
            std::snprintf(c.reward, sizeof(c.reward), "+%d B + %s", rewardBits, rewardItem);
    } else if (rewardItem)
        std::snprintf(c.reward, sizeof(c.reward), "+%s", rewardItem);
    else if (rewardBits > 0)
        std::snprintf(c.reward, sizeof(c.reward), "+%d BITS", rewardBits);
    return c;
}

namespace {
// A line on the plate, which is full-bleed: centred over the whole canvas while it fits,
// pulled in to the margins to scroll once it doesn't.
constexpr int kPlateScrollW = kActiveW - 2 * kMargin;
bool plateLineFits(const char* s) { return textWidth(s) <= kActiveW; }
int plateLineBeats(const char* s) {
    return marqueeCycleBeats(plateLineFits(s) ? "" : s, kPlateScrollW);
}
}  // namespace

uint32_t Game::achBannerDwellMs() const {
    const AchBannerCopy c = achBannerCopy();
    // The lines appear once the plate is open, so their time starts there.
    const int beats = AchievementBanner::kOpenBeats +
                      std::max(plateLineBeats(c.name), plateLineBeats(c.reward));
    // ONE FULL MARQUEE CYCLE of the longest line, floored at kAchBannerMs. A line that
    // fits is two holds (read the head, read the tail, at the marquee's own rate), and one
    // that travels is those two holds plus the travel between them. The time comes from
    // the COPY, so a long name cannot leave mid-word, and nobody has to guess a constant
    // that suits every name in the table.
    const uint32_t travelled = static_cast<uint32_t>(beats) * kHeartbeatMs;
    return travelled > kAchBannerMs ? travelled : kAchBannerMs;
}

void Game::drawAchievementBanner(Framebuffer& fb) const {
    // The whole feedback channel for an unlock: three centred lines on a filled band,
    // shown on the home screen for achBannerDwellMs(). Modelled on the combat verdict
    // banner: a solid TRACK plate under INK text reads in grayscale on shape alone.
    const AchievementDef* d = achBanner();
    if (!d) return;
    const AchBannerCopy copy = achBannerCopy();
    // The band sits in the gap between two things it must not cover: the idle status
    // slots along the top of the living area (SD top-left, hunger top-right, the capture
    // badge under it. Reserved out to kLivingTop+40, and gated as such), and the pet
    // itself, which is anchored down on the shelf. Centring it would put the plate over
    // the pet's face for the whole announcement.
    // Three lines at font pitch, no more: the band has to fit the gap between the
    // reserved status slots above and the pet's crown below, and a taller plate would
    // have to cover one of them.
    const int bandY = kLivingTop + 42;
    const int bandH = 38;
    // The held plate inverts: a light NOTICE_HOLD ground with PAPER text on it, against
    // the ordinary banner's dark TRACK with INK text. The two plates differ in value as
    // well as hue, so a held one is recognisable in grayscale before a word of it is
    // read.
    const bool held = copy.held;
    const Rgb565 plate = held ? palColor(Pal::NOTICE_HOLD) : palColor(Pal::TRACK);
    const Rgb565 body = held ? palColor(Pal::PAPER) : palColor(Pal::INK);
    const Rgb565 quiet = held ? palColor(Pal::PAPER) : palColor(Pal::INK_DIM);

    // ARRIVAL. The plate opens from its own centre line over its first beats, so
    // the announcement ENTERS rather than replacing a frame of habitat between two
    // repaints. Shape only, which is the same reason the plate is a plate: a wipe reads
    // at a glance in grayscale, where a fade is only a value the eye has nothing to
    // compare against. Held plates open too: the instruction can wait three beats.
    constexpr int kOpenBeats = AchievementBanner::kOpenBeats;
    const int age = beat_ - achBanner_.openBeat();
    const int open = (age >= kOpenBeats || age < 0) ? bandH
                                                    : bandH * (age + 1) / (kOpenBeats + 1);
    const int drawH = open < 2 ? 2 : open;            // never thinner than its own rules
    const int drawY = bandY + (bandH - drawH) / 2;
    fb.fillRect(0, drawY, kActiveW, drawH, plate);
    // A 1px lid and sill: the band has to read as a plate laid over the habitat rather
    // than a hole in it, and an edge is the only cue that survives desaturation.
    fb.fillRect(0, drawY, kActiveW, 1, quiet);
    fb.fillRect(0, drawY + drawH - 1, kActiveW, 1, quiet);
    if (drawH < bandH) return;                        // still opening: the plate alone

    // Every line on this plate is content (an achievement name, an egg line, an item),
    // so none can be centred and left to run: a name wider than the canvas would be
    // cut at both ends and look like a rendering fault (plateLineFits). The marquee is
    // driven from the banner's OWN age rather than the free-running beat, so every
    // announcement starts its travel at the same place: on the shared clock a long
    // name could arrive already halfway past.
    const int age0 = age - kOpenBeats;
    auto plateLine = [&](int ly, const char* s, Rgb565 col) {
        if (plateLineFits(s)) drawTextCentered(fb, ly, s, col);
        else drawTextMarquee(fb, {kMargin, ly, kPlateScrollW}, {s, col}, age0, Overflow::Scroll);
    };

    // The kicker pulses between its two inks for its first beats to draw the eye. The
    // step is in value, so it survives the grayscale gate.
    const bool flash = age0 < 4 && ((age0 / 2) % 2 == 0);
    plateLine(bandY + 5, copy.kicker, flash ? body : quiet);
    plateLine(bandY + 15, copy.name, body);
    if (copy.reward[0])
        plateLine(bandY + 25, copy.reward, held ? body : palColor(Pal::CALM));
}

bool Game::captureBadge(char* out, unsigned n) const {
    if (!out || n == 0) return false;
    const auto secs = [](uint32_t ms) { return static_cast<unsigned>(ms / 1000u); };
    switch (air_.capture().phase()) {
        case AuditPhase::Armed:
            std::snprintf(out, n, "ARM");
            return true;
        case AuditPhase::Hot:
            std::snprintf(out, n, "HOT %us", secs(air_.capture().hotRemainingMs(nowMs_)));
            return true;
        case AuditPhase::Cooldown:
            // Time until re-arm, which explains why nothing is
            // capturing (the radio is off for the whole window).
            std::snprintf(out, n, "COOL %us", secs(air_.capture().cooldownRemainingMs(nowMs_)));
            return true;
        case AuditPhase::Disarmed:
        default:
            out[0] = '\0';
            return false;
    }
}

void Game::drawSubmenu(Framebuffer& fb) const {
    // Hacker face reuses the L2 state but its own slot roster (onSubmenu, likewise).
    if (face_ == Face::Hacker) { drawHackerSubmenu(fb); return; }
    switch (enteredId()) {
        // STAT's own two screens and the six pages behind them are game_stat.cpp's.
        case SubmenuId::Stat: stat_.draw(fb, statSources(), beat_); break;
        case SubmenuId::Items: items_.draw(fb, *this, beat_); break;
        case SubmenuId::Maint: maintScreen_.draw(fb, *this); break;
        case SubmenuId::Cfg: cfg_.draw(fb, *this); break;
        case SubmenuId::Arch: arch_.draw(fb, *this); break;
        case SubmenuId::Mods: loadout_.draw(fb, *this); break;
        case SubmenuId::Games:
            arcadeScreen_.drawList(fb, *this);
            break;
        case SubmenuId::Expl: expl_.draw(fb, *this); break;
        default: break;
    }
}

void Game::drawDetail(Framebuffer& fb) const {
    switch (enteredId()) {
        case SubmenuId::Items:
            items_.drawDetail(fb, *this, beat_);
            break;
        case SubmenuId::Maint:
            maintScreen_.drawDetail(fb, *this);
            break;
        case SubmenuId::Cfg: cfg_.drawDetail(fb, *this); break;
        case SubmenuId::Arch: arch_.drawDetail(fb, *this); break;
        case SubmenuId::Mods: loadout_.drawDetail(fb, *this); break;
        case SubmenuId::Games:
            arcadeScreen_.drawCabinet(fb, *this);
            break;
        default: break;
    }
}

// Which art a CamoTarget names: the contract is on the declaration (game.h).
const SpriteData* Game::camoSpriteForTarget(const CamoTarget& t, const char* rivalSprite,
                                            Stage wearer) const {
    switch (t.source) {
        case CamoTarget::Source::Own:
            return nullptr;
        case CamoTarget::Source::Rival:
            return rivalSprite ? registry_.sprite(rivalSprite) : nullptr;
        case CamoTarget::Source::Line:
            break;
    }
    const CreatureLine* cl = t.line ? registry_.creatureLine(t.line) : nullptr;
    if (!cl || cl->count <= 0) return nullptr;
    // The line AT THE WEARER'S OWN TIER: the highest row that has not passed the wearer's
    // stage, falling back to the lowest row for a line whose ladder starts above it. One
    // pass, and the first row of a tie wins, so a branching line answers with the same
    // creature every time it is asked.
    const CreatureDef* pick = &cl->rows[0];
    for (int i = 1; i < cl->count; ++i) {
        const CreatureDef& r = cl->rows[i];
        if (r.stage > wearer) continue;
        if (pick->stage > wearer || r.stage > pick->stage) pick = &r;
    }
    return registry_.creatureSprite(*pick);
}

// The rotation rule is on the declaration (game.h).
const SpriteData* Game::idleCamoSprite(int slot) const {
    if (!player_.pet.creature) return nullptr;
    const std::vector<const CreatureLine*> lines = registry_.allCreatureLines();
    int others = 0;
    for (const CreatureLine* l : lines)
        if (!player_.pet.creature->line || std::strcmp(l->id,
                                                       player_.pet.creature->line) != 0) ++others;
    if (others <= 0) return nullptr;         // a roster of one family has nobody to be
    const int want = ((slot % others) + others) % others;
    int i = 0;
    for (const CreatureLine* l : lines) {
        if (player_.pet.creature->line && std::strcmp(l->id,
                                                      player_.pet.creature->line) == 0) continue;
        if (i++ != want) continue;
        // Through the same resolver the fight uses, so a drifting pet at home and a
        // channelling one in a fight reach for the same creature: that family's row at
        // the drifter's OWN tier, never its hatchling.
        return camoSpriteForTarget({CamoTarget::Source::Line, l->id},
                                   /*rivalSprite=*/nullptr, player_.pet.creature->stage);
    }
    return nullptr;
}

}  // namespace mal
