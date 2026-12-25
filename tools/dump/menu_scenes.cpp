#include "scenes.h"

#include <cstdlib>
#include <cstring>

#include "core/app/game_internal.h"    // kRigRowItemPicker
#include "core/ui/items_screen.h"

namespace mal::dump {

// Eats one named food through the real Use path and lands on the feeding modal (e.g.
// feed:tortilla_chip): how to eyeball that its gauges follow the item's own effects.
// Stocks 2 so the modal's return path still has a detail to go back to.
void feedScene(Session& session) {
    const char* id = session.words.after("feed:");
    session.game.inventory().add(id, 2);
    useItem(session.game, id);
    // The modal opens at its own beat 0, so `beats` is spent again inside it to land on a
    // frame of the bite. Stepped on the DISSOLVE's clock (kFxAnimMs), which is what `beats`
    // indexes for any scene showing an FX_ABSORB: a heartbeat step would sample every
    // fourth frame.
    for (int i = 0; i < session.beats; ++i) {
        session.run(1, kFxAnimMs);
        if (session.game.nav() != Game::Nav::ModalFeeding) break;   // it dismissed itself
    }
}

void rollbackScene(Session& session) {
    Game& game = session.game;
    // Rollback stat picker: the leveled pet (presets.cpp) has points to shed; open the
    // picker directly through the real Use path.
    game.inventory().add("rollback", 1);
    useItem(game, "rollback");
}

void repartitionScene(Session& session) {
    Game& game = session.game;
    // Repartition's two-step stat picker, on the same leveled pet. "to" advances it
    // past the FROM step, which is the only way to see the trade readout: the two
    // steps share a Nav state and differ only in what has been picked.
    game.inventory().add("repartition", 1);
    useItem(game, "repartition");
    if (session.on("to")) session.press(Button::B);
}

void statScene(Session& session) {
    Game& game = session.game;
    // STAT's pages, by title. "stat" alone shows vitals; the page names turn to
    // theirs; "index" then holds B to open the jump list over them. "ate:<n>" feeds
    // the pet n dishes first, which is what puts lit cells in the FOODS grid.
    game.liveOperator().bits = 1450;
    setNetworksSeen(game, 27);       // R2, partway to R3
    session.enterSlot(SubmenuId::Stat);
    const char* title = session.on("bond") ? "BOND"
                        : session.on("tiers") ? "TIERS"
                        : session.on("loadout") ? "LOADOUT"
                        : session.on("movedex") ? "MOVES"
                        : session.on("foods") ? "FOODS"
                        : session.on("buffs") ? "BUFFS"
                        : session.on("species") ? "SPECIES"
                        : session.on("log") ? "AUDIT LOG"
                        : "VITALS";
    // "ate:<n>" puts n dishes on the pet's palate before the page draws, which is
    // the only way to see the FOODS grid half filled rather than wholly dim.
    if (const int dishes = session.num("ate:")) game.tasteFoods(dishes);
    // A turns the pages, as the player does, until the named one is up.
    const StatPage* want = StatReader::findPage(title);
    for (std::size_t n = StatReader::pages().size();
         n > 0 && &game.statReader().page() != want; --n)
        session.tap(Button::A);
    // "scroll:<n>" then takes B n times, which on the three flowed pages
    // (TIERS/LOADOUT/BUFFS) advances the row window: the way to see the rows past
    // the first screenful, and that the last window lands clear of the hint band.
    session.tap(Button::B, session.num("scroll:"));
    // ...and "index" holds B past the dwell instead, which opens the INDEX over
    // whichever page the flags above landed on.
    if (session.on("index")) {
        session.press(Button::B);
        session.run(1, kStatIndexHoldMs + kHeartbeatMs);
    }
}

void cacheScene(Session& session) {
    Game& game = session.game;
    // Caches open only from the VAULT, so this drives its open path rather than
    // ITEMS' Use. `epic` = the 2-item tier.
    const char* id = session.on("epic") ? "sealed_cache_epic"
                     : session.on("rare") ? "sealed_cache_rare"
                     : session.on("common") ? "sealed_cache_common"
                     : "sealed_cache_uncommon";
    game.inventory().add(id, 1);
    openCache(game, id);
}

void itemsScene(Session& session) {
    Game& game = session.game;
    // "picker" buys the ITEMS Type-Picker first, so ITEMS opens on the category
    // tiles; without it ITEMS opens straight on the list, as an unowned rig does.
    if (session.on("picker")) {
        game.liveOperator().bits = kShopItemPickerCost;
        game.buyRigUpgrade(kRigRowItemPicker);
    }
    session.enterSlot(SubmenuId::Items);
    // With the picker up, "ingredients"/"keys"/"tools" walk to that tile and
    // drill into it, so the filtered list behind a tile is renderable too.
    const int tile = session.on("ingredients") ? 2
                     : session.on("keys") ? 4
                     : session.on("tools") ? 5 : -1;
    if (tile >= 0 && game.itemsMenu().view() == ItemsView::Picker) {
        session.tap(Button::A, tile);
        session.press(Button::B);
    }
    // "row:<n>" walks the cursor down the list before opening anything, so a
    // detail other than the first row is renderable (e.g. row:3 items detail).
    session.tap(Button::A, session.num("row:"));
    if (session.on("detail")) session.press(Button::B);
    if (session.on("feed")) {        // open detail, then Use
        session.press(Button::B);
        session.press(Button::B);
    }
}

namespace {

// Opens whichever process plays `g` as its PLAYED variant: A walks onto that row and up the
// dial ("medium"/"hard"; EASY otherwise), and B runs it. Asked by engine rather than by
// process, because which process plays which is content.
void runPlayed(Session& session, ArcadeGameKind g) {
    session.game.liveOperator().bits = 99999;
    const bool av = session.game.maintPlayedGame(MaintKind::Av) == g;
    if (av) session.tap(Button::A);      // the ANTIVIRUS row
    session.press(Button::B);            // open it
    int presses = maintMethodCount(av ? MaintKind::Av : MaintKind::Defrag) - 1;
    if (session.on("medium")) presses += 1;
    if (session.on("hard")) presses += 2;
    session.tap(Button::A, presses);
    session.press(Button::B);            // run it
}

// The Stacker's process. Each word acts on its board in order: "drop" locks the run where
// it stands; "slide" advances it one beat, so interleaving the two walks the run off the
// stack and renders a loss. "stop" ends the run there and banks it, which is also the only
// way to reach the outcome toast for a board that was neither cleared nor stalled.
// "seed:<n>" re-deals the board with the intruder over column n % kStackerCols, so a scene
// names its target instead of inheriting the shared LCG's.
void playStacker(Session& session) {
    runPlayed(session, ArcadeGameKind::Stacker);
    for (const char* word : session.words) {
        const auto is = [&](const char* w) { return std::strcmp(word, w) == 0; };
        if (const char* seed = wordAfter(word, "seed:"))
            session.game.dealStacker(static_cast<uint32_t>(std::atoi(seed)));
        else if (is("drop"))
            session.press(Button::B);
        else if (is("slide"))
            session.game.stepStacker();
        else if (is("stop"))
            session.tap(Button::C);
    }
}

// FRAGGER's process. "fall:<n>" drops the disk n rows (a block takes kFraggerRows to land,
// so up to that is a busy board with nothing lost), "left"/"right"/"fire" are the buttons,
// and "crash" lands a fragment beside the head to hold the run's verdict.
void playFragger(Session& session) {
    Game& game = session.game;
    runPlayed(session, ArcadeGameKind::Fragger);
    for (const char* word : session.words) {
        const auto is = [&](const char* w) { return std::strcmp(word, w) == 0; };
        if (const char* rows = wordAfter(word, "fall:")) {
            for (int k = std::atoi(rows); k > 0; --k) game.stepFragger();
        } else if (is("left")) {
            session.tap(Button::A);
        } else if (is("right")) {
            session.tap(Button::C);
        } else if (is("fire")) {
            session.press(Button::B);
        } else if (is("crash")) {
            const int lane = game.fragger().lane() == 0 ? 1 : 0;
            game.fragger().place(kFraggerRows - 1, lane, Fragger::Cell::Fragment);
            game.stepFragger();
        }
    }
}

} // namespace

void maintScene(Session& session) {
    Game& game = session.game;
    session.enterSlot(SubmenuId::Maint);
    session.tap(Button::A, session.num("row:"));
    if (session.on("detail")) session.press(Button::B);
    if (session.on("run")) {
        game.liveOperator().bits = 99999;
        session.press(Button::B);
        session.run(session.num("step:"));
    }
    if (session.on("stacker")) playStacker(session);
    if (session.on("fragger")) playFragger(session);
}

void archScene(Session& session) {
    // ARCH opens on its GROUP PICKER: NEW EGG, ACTIVE, one row per creature family,
    // RECORDS. "group:<n>" opens the nth of those, so a family shelf can be
    // looked at; without it the frame is the picker itself.
    session.enterSlot(SubmenuId::Arch);
    if (const int group = session.num("group:", -1); group >= 0) {
        session.tap(Button::A, group);
        session.press(Button::B);
    }
    // "row:<n>" walks the cursor down the open group, which is how a windowed list
    // is looked at: the rows on screen only change once the cursor leaves the window.
    session.tap(Button::A, session.num("row:"));
    if (session.on("detail")) session.press(Button::B);
    session.tap(Button::A, session.num("offer:"));
    if (session.on("confirm")) session.press(Button::B);   // record -> its confirm
}

void modsScene(Session& session) {
    Game& game = session.game;
    // grant a tier-3 spare (equip gate ~L15-25) so the picker shows a
    // LOCKED row for a level-0 pet (the rolled equip-level gate, grayscale-safe).
    if (session.on("modlocked")) game.grantMod("overclock_chip");
    // "modspare" grants a spare any pet can fit, so the picker has a swap to show.
    if (session.on("modspare"))
        for (const ModDef* d : game.content().allMods())
            if (modEquipLevel(*d) == 0 && !d->requiresLine &&
                game.livePet().mods.slotOf(d->id) < 0) {
                game.grantMod(d->id);
                break;
            }
    session.enterSlot(SubmenuId::Mods);
    session.press(Button::B);     // LOADOUT hub row 0 -> the mod slots
    if (session.on("picker")) {
        session.press(Button::B);
        if (session.on("focus")) session.tap(Button::A);   // the row after the first
    }
    if (session.on("detail")) {         // mod detail (a ONE-SHOT)
        session.tap(Button::A); // slot 1 -> slot 2
        session.tap(Button::A); // slot 2 -> slot 3 (empty)
        session.press(Button::B); // open slot 3 picker
        session.tap(Button::A); // first spare -> RAID Mirror
        session.press(Button::B); // open the mod detail
    }
    if (session.on("confirm")) {        // overwrite an installed mod
        session.press(Button::B); // picker for slot 1 (Firewall)
        session.tap(Button::A); // -> a spare (RAID Mirror)
        session.press(Button::B); // open detail
        session.press(Button::B); // EQUIP -> overwrite confirm
    }
}

void loadoutScene(Session& session) {
    session.enterSlot(SubmenuId::Mods);                  // the LOADOUT hub itself
    if (session.on("sim")) {                             // its last row, PRACTISE
        session.tap(Button::A, 2);
        session.press(Button::B);
    }
}

void trainScene(Session& session) {
    session.enterSlot(SubmenuId::Mods);
    session.tap(Button::A);                              // hub -> MOVES
    session.tap(Button::B);                              // -> the move slot list
    // slot:<n> → step the slot list's cursor n times first; trainpicker → open the
    // focused slot's move picker (L3); + focus → step the cursor onto a real move row
    // (row 0 is unequip); movedetail → drill into that move's own entry (L4).
    session.tap(Button::A, session.num("slot:"));
    if (session.on("trainpicker") || session.on("movedetail")) {
        session.tap(Button::B);                        // slot list -> the picker
        if (session.on("focus") || session.on("movedetail"))
            session.tap(Button::A);
        // The picker's B is a tap/hold pair (hold reveals the full roster), so the
        // drill-in needs the release edge to read as a tap.
        if (session.on("movedetail")) session.tap(Button::B);
    }
}

// The carousel at its last slot, and at its first: C and A from the idle habitat.
void bottomScene(Session& session) { session.tap(Button::C); }
void carouselScene(Session& session) { session.tap(Button::A); }

} // namespace mal::dump
