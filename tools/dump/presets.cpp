#include "presets.h"

#include <cstdio>
#include <cstring>

#include "core/app/game_internal.h"
#include "core/content/content_themes.h"
#include "core/net/flag_wire.h"
#include "core/ui/items_screen.h"     // itemResolvesLockout: the "nofood" bag

namespace mal::dump {

namespace {

// The pet's vitals, and the bag that would mend them.
void setVitals(Session& session) {
    Game& game = session.game;
    if (session.on("hungry")) game.model().setHunger(10);  // Critical band
    // "nofood" empties the bag of everything a Lockout could be fed: the state the
    // ITEMS no-meal notice, the EXPL "!" and the Lockout's shut feed row are about.
    if (session.on("nofood"))
        for (const ItemDef* d : ContentRegistry::embedded().allItems())
            if (itemResolvesLockout(*d))
                game.inventory().remove(d->id, game.inventory().count(d->id));
    if (session.on("lockout")) game.model().setHunger(0);  // fires Lockout
    // A stat preset exercising Caution/Critical zones for the grayscale gate.
    if (session.on("crit")) {
        game.model().setHunger(12);          // Critical (hot, pulses)
        game.model().setFragmentation(82);   // Critical frag (ramp + hot numeric)
        game.model().setHappiness(24);       // Caution (warn)
        game.model().setCareMistakes(4);     // Bad branch
    }
    // "tipcard" forgets every first-run tip and reaches for the menu, which opens the CARE
    // card for the first need the vitals above put out of their OK zone (pair with crit).
    if (session.on("tipcard")) {
        for (uint8_t& b : game.liveOperator().reveals.tipsSeen) b = 0;
        session.tap(Button::A);
    }
    // "dying" puts the pet at 5/5 errors, so the habitat shows its FAILING countdown.
    // "csf" needs the same, for the ageing window that expires into the crash.
    if (session.on("dying") || session.on("csf")) game.model().setCareMistakes(kCareDying);
}

// "homeflag" has a nearby operator holding a flag on this device's home network.
void raiseHomeFlag(Game& game) {
    const uint64_t home = 0x02AABBCCDDEEull;
    game.setHomeNetwork(home, "HOMENET");
    game.setLinkMode(LinkMode::Responsive);
    PeerHello h;
    std::snprintf(h.tag, sizeof(h.tag), "NETRUNNER_99");
    h.flagNonce = 7;
    h.flagDigest = flagDigest(home, h.flagNonce);
    h.flagSecs = 92;
    game.meetPeer(0x02AABBCC0001ull, h);
}

void levelPet(Session& session) {
    Game& game = session.game;
    // Creature levels: grind XP to ~level 8 so STAT's LVL n + the stat points
    // (and the Rollback picker) render populated.
    if (session.on("level") || session.on("rollback") || session.on("repartition"))
        game.addCombatXp(1200);
    // ...and a much deeper grind for the TIERS page, which is about the far end of that
    // curve: at ~level 8 every rung on it reads "TO GO" and the page cannot show what a
    // held one looks like. The grant picks its stat at random, so a level in the forties
    // is what reliably puts SOME stat past the first rung and usually a second.
    if (session.on("tiers")) game.addCombatXp(400000);
}

// Any frame, in any theme. Most sets are LOCKED on a fresh save (content_themes.h), and the
// engine refuses one that is, so the chip is granted first and the unlock is played rather
// than bypassed: what this renders is a frame a real device could reach. An unknown name
// lands on the base set (palThemeByName) and says so, because the frame it would otherwise
// write looks exactly like a run with no theme flag and a typo would read as "that theme
// looks like the default".
void wearTheme(Game& game, const char* want) {
    const int t = palThemeByName(want);
    for (const ThemeDef& def : kThemes)
        if (palThemeByName(def.palette) == t && def.source == ThemeSource::Chip) {
            game.inventory().add(def.earnedById, 1);
            game.tick(0);           // the sweep folds the bag into the ever-held shelf
        }
    game.setThemePick(t);
    if (t == 0 && std::strcmp(want, game.themeName()) != 0)
        std::fprintf(stderr, "dump_frame: no theme '%s', drawing in %s\n", want,
                     game.themeName());
}

void fillRack(Session& session) {
    Game& game = session.game;
    // ARCH rack: seed a frozen stored pet so the rack list / Deploy record render.
    if (session.on("stored")) game.stockRack("cryptoshell");
    // ...and two Daemons for the SELL counter, one either side of the sale's par level.
    if (session.on("daemons")) {
        game.stockRack("goliauth", kDaemonSaleParLevel + 8);
        game.stockRack("wire_heir", kDaemonSaleParLevel);
    }
    // ...and the overflowing rack: buy past kRackSlots and fill every slot, which is
    // the state the list has to WINDOW rather than draw straight down the screen.
    if (session.on("rackfull")) {
        game.liveOperator().bits = 1 << 16;
        for (int i = 0; i < 4; ++i) game.buyRigUpgrade(kRigRowRackSlot);
        static const char* const kSeed[] = {"cryptoshell", "phishlet", "tadpoll",
                                            "croaken",     "paypup",   "malbear",
                                            "clickbait",   "spamwhale"};
        for (const char* id : kSeed) game.stockRack(id);
    }
}

void earnAnnouncement(Session& session) {
    Game& game = session.game;
    // Achievement banner: earn one and let the next tick raise its announcement over the
    // idle habitat. "achburst" earns enough at once to trip the collapse-into-a-summary
    // threshold instead, which is the other shape the banner takes.
    if (session.on("ach")) game.unlockAchievement(ach::kTrojanUnleashed);
    // "acheggline" earns the unlock that puts a new KIND of egg in the hatch menu,
    // which is the one announcement that HOLDS: its own plate, its own copy, and no
    // deadline (Game::achBannerHeld).
    if (session.on("acheggline")) game.unlockAchievement(ach::kHashCollision);
    if (session.on("achburst"))
        for (int i = 0; i < kAchievementCount && i <= kAchBannerBurstMax; ++i)
            game.unlockAchievement(kAchievements[i].id);
}

void seedSysInfo(Session& session) {
    Game& game = session.game;
    // CFG System Info demo: present a live SD reading + populate the audit ledgers
    // so the "SD" and (with the pcap toggle on) "SHAKES" lines render populated.
    if (session.on("sdcard")) game.setSdStatus({true, 32000});  // 32GB
    if (session.on("shakes")) {
        game.setAuditCaptureEnabled(true);       // pcap toggle on -> SHAKES shows
        for (int i = 0; i < 4; ++i) {
            uint8_t bssid[6] = {0x02, 0, 0, 0, 0, static_cast<uint8_t>(i)};
            game.registerHandshake(bssid);
        }
    }
}

// "armbuffs" arms every buff (the item ones and FRESH PATCH) whichever scene follows, so it
// shows on the idle habitat's top-left buff badge as well as the STAT BUFFS page. The two
// DeepWeb depth buffs take BUFFS to all five rows it can hold at once: the state the page
// has to scroll rather than draw.
void armBuffs(Game& game) {
    // Two of each: using up the last of an item moves the Game to the list it left, and the
    // scene's own navigation starts from the idle habitat.
    for (const char* id : {"restore_point", "ambig_usb", "backup_drive", "deep_learning_core",
                           "zeroday_bell"}) {
        game.inventory().add(id, 2);
        useItem(game, id);
    }
    // FRESH PATCH is granted by a boot on newer firmware, which a frame cannot stage.
    game.livePet().armed.patchBuff = Deadline::in(game.lifetimeUptimeMs(), kPatchBuffMs);
}

void fillKit(Session& session) {
    Game& game = session.game;
    // "fullkit" equips every unlocked move slot and every mod slot: pair it with a
    // Daemon (pet:wire_heir) for the deepest LOADOUT page the game can produce.
    if (session.on("fullkit")) game.fillLoadout();
    // "spares" teaches the pet every move its line can hold that is unlocked at its stage,
    // after fullkit has filled the slots, so a move picker has a swap to show.
    if (session.on("spares") && game.livePet().creature) {
        Pet& pet = game.livePet();
        for (const MoveDef* m : game.content().allMoves())
            if (moveAllowedForLine(*m, pet.creature->line) &&
                moveUnlockedAtStage(*m, pet.creature->stage))
                pet.moves.grant(m->id);
    }
    // "pantry" puts one of EVERY item in the bag: the whole ICON_ITEM_* set in ITEMS
    // list context, and the deepest the combat Exploit picker's ITEMS band can get.
    if (session.on("pantry"))
        for (const ItemDef* d : game.content().allItems())
            game.inventory().add(d->id, 1);
}

} // namespace

void dressDevice(Session& session) {
    Game& game = session.game;
    // The one-time hatch briefing (game_onboard.cpp) would otherwise stand in front of
    // every hatch-game scene; "intro" keeps it, to draw the briefing itself.
    if (!session.on("intro"))
        for (Game::Tip t : {Game::Tip::HatchDecrypt, Game::Tip::HatchClutch,
                            Game::Tip::HatchIsolation, Game::Tip::HatchChroma})
            game.markTipSeen(t);
    setVitals(session);
    if (session.on("homeflag")) raiseHomeFlag(game);
    if (session.on("sinkhole")) game.inventory().add("sinkhole_trap", 1);
    levelPet(session);
    if (session.on("maint")) {
        game.model().setFragmentation(31);   // something to defragment
        game.model().setGhost(true);         // AV has work to do
        game.inventory().add("disk_scrubber", 2);  // show the TOOL variant
    }
    if (session.on("iconsonly")) game.setUiMode(UiMode::IconsOnly);
    if (session.on("textonly")) game.setUiMode(UiMode::TextOnly);
    if (const char* theme = session.words.after("theme:")) wearTheme(game, theme);
    fillRack(session);
    earnAnnouncement(session);
    seedSysInfo(session);
}

void dressPet(Session& session) {
    // "bonded" earns Bond from fights, so the BOND page has a bar part filled.
    if (session.on("bonded")) session.game.addFightXp(4321);
    if (session.on("armbuffs")) armBuffs(session.game);
    fillKit(session);
}

} // namespace mal::dump
