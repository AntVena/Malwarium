#include "core/app/game.h"
#include "core/app/game/camo_art.h"
#include "core/is_index.h"

#include <algorithm>
#include <cstdio>
#include <vector>

#include "tunables.h"
#include "core/content/areas/area_defs.h"   // area(): the place a walk is happening in
#include "core/content/content_homes.h"     // sceneForCreature, where a pet lives
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/palette.h"
#include "core/render/scenes.h"
#include "core/render/sprite.h"
#include "core/ui/achievement_plate.h"
#include "core/ui/buff_row.h"
#include "core/ui/carousel.h"
#include "core/ui/walk_screens.h"
#include "core/ui/item_rows.h"
#include "core/ui/stat_pages.h"    // StatSources: what the STAT reader draws from
#include "core/ui/button_hints.h"
#include "core/ui/gauges.h"
#include "core/ui/layout.h"
#include "core/ui/widgets.h"
#include "generated/assets.h"

namespace mal {

void Game::render(Framebuffer& fb) const { screenRow(nav_).draw(*this, fb); }

// The home screen on either face: the habitat (or the Hacker face's) under the carousel,
// with `cursor` the focused slot, or -1 with the carousel stowed.
void Game::drawHome(Framebuffer& fb, int cursor) const {
    if (face_ == Face::Hacker) hacker_.drawHome(fb, *this, cursor);
    else drawHabitat(fb, cursor);
}

SceneId Game::habitatScene() const {
    // AUTO (None) leaves it to the creature, so an evolution can move house.
    if (player_.op.backgroundPick != SceneId::None) return player_.op.backgroundPick;
    return player_.pet.creature ? sceneForCreature(*player_.pet.creature) : SceneId::None;
}

SceneId Game::stageScene() const {
    // Where the walk is, whatever the operator chose for home: a picked background there would
    // hide the one thing that says which area this is.
    if (walk_.active && isIndex(walk_.sector, kAreaCount)) {
        const SceneId s = area(walk_.sector).scene;
        if (s != SceneId::None) return s;
    }
    if (const EndlessZoneDef* z = walk_.zone(); z && z->scene != SceneId::None) return z->scene;
    return habitatScene();
}

namespace {

// Measured (exploreStatusLines) and drawn at one width.
constexpr int kExploreStatusX = 8;
constexpr int kExploreStatusW = kActiveW - 2 * kExploreStatusX;

// A third would run into the achievement plate (test_explore_flavor_lines_fit).
constexpr int kExploreFlavorLines = 2;
// The row under the habitat's caption (a summoned menu's name, the first-run nudge).
constexpr int kCaptionBottom = kLivingTop + 4 + kFontH + 2;
// The explore readout's second line, under its badge.
constexpr int kBandwidthLineY = kCaptionBottom;
// The capture badge's row at rest, under the hunger alert's slot.
constexpr int kCaptureBadgeY = kLivingTop + 30;

}  // namespace

int Game::habitatStatusTop() const {
    int y = kLivingTop + 4;
    if (walk_.active) y += exploreStatusLines() * (kFontH + 2) + 2;
    return y;
}

int Game::exploreStatusLines() const {
    // The badge and the Bandwidth readout, then whatever the walk last said.
    return 2 + std::min(textWrapLines(walk_.flavor, kExploreStatusW), kExploreFlavorLines);
}

void Game::drawHabitat(Framebuffer& fb, int cursor) const {
    if (!drawScene(fb, habitatScene(), beat_, sceneGround(kLivingBottom)))
        fb.clear(palColor(Pal::PAPER));

    const SpriteData* pet = player_.pet.creature ? registry_.creatureSprite(*player_.pet.creature)
                                                 : nullptr;
    HabitatView view;
    view.pet = habitatBeat();
    view.sprite = pet;
    view.beat = beat_;
    view.markCeiling = habitatTextBottom();
    home_.draw(fb, view);
    // The caption row and the ones under it are free: no menu summoned, no nudge, no
    // explore readout, and nothing armed.
    if (cursor < 0 && tipSeen(Tip::MenuOpened) && view.markCeiling == kCaptionBottom)
        home_.drawSquatLogin(fb, player_.pet.creature, beat_);

    if (player_.pet.inEggPhase()) drawEggPrompt(fb, pet);
    else if (player_.pet.model.isHungry()) drawHungerAlert(fb);
    // Until the menu has been opened once on this device, on the row its name would take.
    if (nav_ == Nav::Idle && !tipSeen(Tip::MenuOpened))
        drawTextCentered(fb, kLivingTop + 4, "PRESS A FOR MENU", palColor(Pal::INK));

    drawHabitatStatusColumn(fb);
    drawAuditBadge(fb);
    if (walk_.active) drawExploreStatus(fb);
    // Over the corner readouts: these are the two that will not wait.
    drawFailingBanner(fb);
    drawHomeFlagBanner(fb);
    if (achBanner()) drawAchPlate(fb, achBannerCopy(), beat_ - achBanner_.openBeat());

    drawHabitatCarousel(fb, cursor);
}

// Just above the egg, which every egg is short enough to keep under a summoned menu's name
// (test_home_egg_prompt_clears_the_menu_name).
void Game::drawEggPrompt(Framebuffer& fb, const SpriteData* egg) const {
    const int bottom = kLivingBottom - (egg ? egg->h * kScaleNum / kScaleDen : 0) - 6;
    if (hatchRevealReady()) {
        if (pulseAt(beat_) != PulsePhase::Bright) return;
        const SpriteData& glyph = ASSET_ICON_OVERRIDE_PIP;
        const int gy = bottom - (glyph.h + 2 + kFontH);
        drawSprite(fb, glyph, 0, (kActiveW - glyph.frameW) / 2, gy);
        drawButtonHintCentered(fb, gy + glyph.h + 2, "B HATCH", palColor(Pal::INK));
        return;
    }
    // With seconds, or it stands still for a minute at a time and reads as a stalled egg.
    char prompt[24];
    const unsigned left = player_.pet.bootHatchRemainMs / 1000u;
    std::snprintf(prompt, sizeof prompt, "HATCHES IN %u:%02u", left / 60u, left % 60u);
    drawTextCentered(fb, bottom - kFontH, prompt, palColor(Pal::INK));
}

void Game::drawHungerAlert(Framebuffer& fb) const {
    if (pulseAt(beat_) != PulsePhase::Bright) return;
    const SpriteData& icon = ASSET_UI_ALERT_HUNGER;
    drawSprite(fb, icon, 0, kActiveW - icon.frameW - 4, habitatStatusTop());
}

void Game::drawUrgentPlate(Framebuffer& fb, const char* head, const char* act) const {
    const int by = std::max(kLivingTop + 26, habitatStatusTop() + 3);
    fb.fillRect(0, by - 3, kActiveW, 2 * (kFontH + 3) + 3, palColor(Pal::PAPER));
    drawTextCentered(fb, by, head, palColor(Pal::HOT));
    drawTextCentered(fb, by + kFontH + 3, act, palColor(Pal::INK));
}

void Game::drawFailingBanner(Framebuffer& fb) const {
    // How long is left, and the best rescue still open.
    if (const int32_t leftMs = player_.pet.failingLeftMs(); leftMs >= 0) {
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
    if (sdIconVisible()) drawSprite(fb, ASSET_ICON_SYS_SD, 0, 4, habitatStatusTop());
    drawBuffRow(fb, buffMarks());
}

// What is armed, each by the icon of the item that armed it, or its tag where it has none. STAT's
// BUFFS page describes them.
std::vector<BuffMark> Game::armedMarks() const {
    std::vector<BuffMark> marks;
    const auto mark = [&](const char* itemId, const char* tag) {
        const SpriteData* icon = itemIcon(registry_, itemId);
        marks.push_back({icon, icon ? "" : tag});
    };
    const Pet& pet = player_.pet;
    // First, where the row's cut never reaches: it is why EVOLVE reads MAX on a pet that can.
    if (pet.usb.hold) mark("halt_usb", "[HELD]");
    if (pet.grants.restorePoint == RestorePoint::Armed) mark("restore_point", "[SHLD]");
    if (pet.armed.trojanDivert) mark("ambig_usb", "[USB]");
    if (pet.usb.branch == BranchOverride::Bad) mark("bad_usb", "[BAD]");
    else if (pet.usb.branch == BranchOverride::Good) mark("signed_usb", "[SGND]");
    // The factor is kept and not which device set it; both share the family's icon.
    if (pet.usb.soakFactor > 1) mark("sandbox_usb", "[SOAK]");
    if (backupShieldArmed()) mark("backup_drive", "[BKUP]");
    // The same for the depth buffs, so each shows the first of its zone's family.
    static constexpr struct { const char *device, *deviceTag, *start, *startTag; } kGearMarks[] = {
        {"deep_learning_module", "[DEEP]", "backdoor_bell", "[BELL]"},
        {"dual_thread_harness", "[HRNS]", "proxy_spool", "[SPOOL]"},
    };
    static_assert(std::size(kGearMarks) == kEndlessZoneCount);
    for (int z = 0; z < kEndlessZoneCount; ++z) {
        const auto& m = kGearMarks[z];
        if (depthArming(z).depthMultiplier > 1) mark(m.device, m.deviceTag);
        if (pet.armed.gear[z].startDepth != ZoneGear::kNoStart) mark(m.start, m.startTag);
    }
    // An update armed this one, so there is no item: it shows what it gives.
    if (patchBuffArmed()) {
        BuffMark gain{&ASSET_ICON_FIGHT_PWR, ""};
        std::snprintf(gain.text, sizeof gain.text, "+%d%%", kPatchBuffPowerPct);
        marks.push_back(gain);
    }
    return marks;
}

std::vector<BuffMark> Game::buffMarks() const {
    // Below the SD icon slot, or at its spot if SD is absent.
    const int y = habitatStatusTop() + (sdIconVisible() ? ASSET_ICON_SYS_SD.h + 4 : 0) - 2;
    return buffRow(armedMarks(), 4, y);
}

int Game::habitatTextBottom() const {
    int bottom = std::max(habitatStatusTop(), kCaptionBottom);
    if (const std::vector<BuffMark> marks = buffMarks(); !marks.empty())
        bottom = std::max(bottom, marks.back().y + kRowIcon + 2);
    char badge[16];
    if (!walk_.active && captureBadge(badge, sizeof badge))
        bottom = std::max(bottom, kCaptureBadgeY + kFontH + 4);   // its hot glyph hangs lower
    return bottom;
}

void Game::drawAuditBadge(Framebuffer& fb) const {
    // The hot window and the cooldown after it, when a handshake cannot be captured. A walk's
    // readout spans the width, and only its Bandwidth line has room beside it.
    char badge[16];
    if (!captureBadge(badge, sizeof badge)) return;
    const int by = walk_.active ? kBandwidthLineY : kCaptureBadgeY;
    const int bx = kActiveW - textWidth(badge) - 4;
    drawText(fb, bx, by, badge, palColor(Pal::INK));
    // The hot phase takes a glyph as well, to catch the eye from across a room.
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
        badgeCount = bandwidth_.level(); badgeMax = rig().bandwidthMax();
    }
    drawExploreBadge(fb, label, badgeCount, badgeMax, mode);
    // Bandwidth is the per-fight fragmentation shield, so it drains on every
    // explore fight. It shows all the time, beyond the Farming badge, so the player
    // can watch it and decide when to defrag or come home. CALM while it lasts,
    // WARN + "LOW" once dry (dual-coded). Line 2 of the block exploreStatusLines()
    // counts; anything else that wants this corner starts below the whole block.
    const bool dry = bandwidth_.level() <= 0;
    char bw[20];
    std::snprintf(bw, sizeof bw, "BW %d/%d%s", bandwidth_.level(), rig().bandwidthMax(),
                  dry ? " LOW" : "");
    drawText(fb, kExploreStatusX, kBandwidthLineY, bw, palColor(dry ? Pal::WARN : Pal::CALM));
    // Wrapped, not clipped: a flavor line names the item it found, and the
    // longest of those is wider than the column. Plain text would cut the tail
    // with no ellipsis, and the tail says where the reward went.
    if (walk_.flavor[0])
        drawTextWrapped(fb,
                        {kExploreStatusX, kBandwidthLineY + kFontH + 2, kExploreStatusW,
                         kFontH + 2, kExploreFlavorLines},
                        {walk_.flavor, palColor(Pal::INK_DIM)});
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

bool Game::captureBadge(char* out, unsigned n) const {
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
        // STAT's own two screens and the six pages behind them are stat_reader.cpp's.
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

const SpriteData* Game::idleCamoSprite(int slot) const {
    return restingCamoSprite(registry_, player_.pet.creature, slot);
}

}  // namespace mal
