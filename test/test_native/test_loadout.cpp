// test_loadout.cpp: the LOADOUT screen's own controls (game/loadout_screen.h): what each
// page opens on, where C goes from it, and the tap and hold pair on B. What the equips do to
// the pet is test_combat.cpp's and test_progression.cpp's.
#include "test_gates.h"

#include "core/model/sim_dummy.h"
#include "core/ui/mods_screen.h"
#include "core/ui/train_screen.h"

namespace {

// `row` of the hub (0 MODS, 1 MOVES), with nothing held.
void openTab(Game& g, int row) {
    enterLoadoutTab(g, row);
    g.onButton(lift(Button::A));
    g.onButton(lift(Button::B));
}

void holdB(Game& g, uint32_t ms) {
    g.onButton(press(Button::B));
    g.tick(g.nowMs() + ms);
    g.onButton(lift(Button::B));
}

bool onHub(const Game& g) {
    return g.nav() == Game::Nav::Submenu && g.loadoutScreen().tab() == LoadoutTab::Hub;
}
bool onSlots(const Game& g, LoadoutTab tab) {
    return g.nav() == Game::Nav::Submenu && g.loadoutScreen().tab() == tab;
}

void foldMenu(Game& g) {
    for (int i = 0; i < 1000 && g.nav() != Game::Nav::Idle; ++i)
        g.tick(g.nowMs() + kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::Idle);
}

const char* const kSpares[] = {"packet_sniffer", "raid_mirror", "overclock_chip",
                               "extortion_ledger"};
void stockSpares(Game& g) {
    g.liveOperator().modPool = ModPool{};
    for (const char* id : kSpares) CHECK(g.liveOperator().modPool.grant(id, 1));
    g.livePet().level = 60;
}

}  // namespace

void test_loadout_c_steps_back_a_page() {
    Game g{StartMode::Hatched, "malbear"};
    for (const LoadoutTab tab : {LoadoutTab::Mods, LoadoutTab::Moves}) {
        openTab(g, tab == LoadoutTab::Mods ? 0 : 1);
        tapB(g);
        CHECK(g.nav() == Game::Nav::Detail);
        tapC(g);
        CHECK(onSlots(g, tab));
        tapC(g);
        CHECK(onHub(g));
        tapC(g);
        CHECK(!onHub(g));
    }
    // PRACTISE has no slots of its own, so one C is back on the hub.
    openTab(g, 2);
    CHECK(g.nav() == Game::Nav::Detail);
    tapC(g);
    CHECK(onHub(g));
}

// Overwriting destroys the old mod, so putting a mod over itself asks nothing and spends
// nothing.
void test_loadout_mod_already_in_the_slot_spends_nothing() {
    Game g{StartMode::Hatched};
    const char* worn = g.petRecord().mods.equipped(0);
    CHECK(worn != nullptr);
    g.liveOperator().modPool = ModPool{};
    CHECK(g.liveOperator().modPool.grant(worn, 2));
    g.livePet().level = 60;
    openTab(g, 0);
    tapB(g);
    tapB(g);
    CHECK(g.loadoutScreen().modDetailId() != nullptr);
    tapB(g);
    CHECK(onSlots(g, LoadoutTab::Mods));
    CHECK(g.petRecord().mods.equipped(0) == worn);
    CHECK(g.operatorRecord().modPool.countOf(worn) == 1);
}

// The menu folds on its idle timer from any page. Nothing half-asked survives it: the same
// slot opens on its picker's first row with no question over it.
void test_loadout_opens_fresh_after_the_menu_folds() {
    for (const bool asking : {true, false}) {
        Game g{StartMode::Hatched};
        stockSpares(g);
        openTab(g, 0);
        tapB(g);
        tapA(g);
        tapB(g);
        const char* second = g.loadoutScreen().modDetailId();
        CHECK(second != nullptr);
        if (asking) tapB(g);                          // the slot is taken: the overwrite asks
        foldMenu(g);

        openTab(g, 0);
        tapB(g);
        CHECK(g.loadoutScreen().modDetailId() == nullptr);
        tapB(g);
        const char* first = g.loadoutScreen().modDetailId();
        CHECK(first != nullptr && first != second);
    }

    // The same for a move, whose question is over a picker reopened on REMOVE.
    Game g{StartMode::Hatched, "malbear"};
    openTab(g, 1);
    tapA(g);
    tapA(g);                                          // the Defend slot has a second option
    tapB(g);
    tapA(g);
    tapA(g);
    tapB(g);
    tapB(g);                                          // the overwrite asks
    CHECK(g.nav() == Game::Nav::Detail && g.petRecord().moves.equipped(2) != nullptr);
    foldMenu(g);
    openTab(g, 1);
    tapA(g);
    tapA(g);
    tapB(g);
    tapB(g);                                          // REMOVE, asked nothing
    CHECK(onSlots(g, LoadoutTab::Moves));
    CHECK(g.petRecord().moves.equipped(2) == nullptr);
}

// A held A walks the picker. Over the overwrite question it does not: the list under it
// stays where the question was asked.
void test_loadout_mod_picker_repeats_under_a_held_a() {
    Game g{StartMode::Hatched};
    stockSpares(g);
    const auto holdA = [&g] {
        g.onButton(press(Button::A));
        g.tick(g.nowMs() + kListRepeatDelayMs + kHeartbeatMs);
        g.onButton(lift(Button::A));
    };
    const auto rows = ownedModList(g.content(), g.modHoldings(), g.petRecord().level,
                                   g.pet()->line, 0);
    CHECK(rows.size() == 4);
    openTab(g, 0);
    tapB(g);
    holdA();
    tapB(g);
    CHECK(g.loadoutScreen().modDetailId() == rows[2]->id);   // the press, then one repeat
    holdA();                                                 // a page is not a list
    CHECK(g.loadoutScreen().modDetailId() == rows[2]->id);
    tapB(g);
    CHECK(g.loadoutScreen().modDetailId() == nullptr);       // the question, over the picker
    holdA();
    tapC(g);
    CHECK(g.nav() == Game::Nav::Detail);
    tapB(g);
    CHECK(g.loadoutScreen().modDetailId() == rows[2]->id);

    // The move picker is a list on the same terms.
    Game m{StartMode::Hatched, "malbear"};
    openTab(m, 1);
    tapB(m);
    m.onButton(press(Button::A));
    m.tick(m.nowMs() + kListRepeatDelayMs + kHeartbeatMs);
    m.onButton(lift(Button::A));
    tapB(m);
    CHECK(m.nav() == Game::Nav::Detail);                     // row 2's page, not a removal
    const auto moves = ownedMoveList(m.content(), m.petRecord().moves,
                                     {m.slotRequiredKind(0), m.pet()->stage, m.pet()->line, 0,
                                      MoveListScope::Fitting});
    CHECK(moves.size() < 2 || says(m, moves[1]->displayName, Pal::INK));
}

// B on the move picker: a tap takes the focused row, a hold shows every move and starts
// again from the first row, and the next opening is back to what fits.
void test_loadout_move_picker_tap_and_hold() {
    Game g{StartMode::Hatched, "malbear"};
    openTab(g, 1);
    tapB(g);
    tapA(g);
    holdB(g, kScreenHoldMs / 2);                          // a slow tap: the move's page
    CHECK(!g.loadoutScreen().moveShowAll() && !g.loadoutScreen().movePickerUp());
    tapC(g);
    CHECK(g.loadoutScreen().movePickerUp());
    holdB(g, kScreenHoldMs + kHeartbeatMs);
    CHECK(g.loadoutScreen().moveShowAll() && g.loadoutScreen().movePickerUp());
    tapA(g);
    tapC(g);
    CHECK(onSlots(g, LoadoutTab::Moves));

    tapB(g);
    CHECK(!g.loadoutScreen().moveShowAll());
    tapA(g);
    holdB(g, kScreenHoldMs + kHeartbeatMs);
    CHECK(g.petRecord().moves.equipped(0) != nullptr);
    tapB(g);                                                  // the first row removes
    CHECK(onSlots(g, LoadoutTab::Moves));
    CHECK(g.petRecord().moves.equipped(0) == nullptr);

    // An empty slot takes a move without a question, and so does the slot that holds it.
    for (int i = 0; i < 2; ++i) {
        tapB(g);
        tapA(g);
        tapB(g);
        tapB(g);
        CHECK(onSlots(g, LoadoutTab::Moves));
        CHECK(g.petRecord().moves.equipped(0) != nullptr);
    }
}

// A hold on a slot reads the move in THAT slot, and C is back on the slots. An empty slot has
// nothing to read, so there the hold opens the picker on the release.
void test_loadout_move_page_reads_its_own_move() {
    Game g{StartMode::Hatched, "malbear"};
    const char* worn = g.petRecord().moves.equipped(1);
    CHECK(worn != nullptr);
    openTab(g, 1);
    tapA(g);
    holdB(g, kScreenHoldMs / 2);
    CHECK(g.loadoutScreen().movePickerUp());
    tapC(g);
    holdB(g, kScreenHoldMs + kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::Detail && !g.loadoutScreen().movePickerUp());
    CHECK(says(g, g.content().move(worn)->displayName, Pal::INK));
    tapC(g);
    CHECK(onSlots(g, LoadoutTab::Moves));

    g.livePet().moves.unequip(1);
    holdB(g, kScreenHoldMs + kHeartbeatMs);
    CHECK(g.nav() == Game::Nav::Detail && g.loadoutScreen().movePickerUp());
}

// Each page answers for the slot it was opened from: what opens a shut move slot, what a move
// would replace, what stops a mod going in, and which tier PRACTISE will start.
void test_loadout_pages_speak_of_their_own_slot() {
    Game g{StartMode::Hatched, "paypup"};
    openTab(g, 1);
    const Stage opens = MoveLoadout::stageUnlockingSlot(kMaxMoveSlots - 1);
    CHECK(says(g, fmt("UNLOCK: %s", stageName(opens)).c_str(), Pal::INK_DIM));
    CHECK(hints(g, "A NEXT  B OPEN  HOLD B READ", Pal::INK));

    Game m{StartMode::Hatched, "malbear"};
    openTab(m, 1);
    tapA(m);
    tapA(m);
    holdB(m, kScreenHoldMs + kHeartbeatMs);
    CHECK(says(m, "EQUIPPED", Pal::CALM) && hints(m, "C BACK", Pal::INK));
    tapC(m);
    tapB(m);
    tapA(m);
    tapA(m);
    tapB(m);
    const MoveDef* worn = m.content().move(m.petRecord().moves.equipped(2));
    CHECK(says(m, fmt("SWAPS OUT %s", worn->displayName).c_str(), Pal::INK_DIM));

    foldMenu(g);
    g.liveOperator().modPool = ModPool{};
    g.grantMod("overclock_chip");
    const int gate = modEquipLevel(*g.content().mod("overclock_chip"));
    openTab(g, 0);
    tapA(g);
    tapA(g);
    tapB(g);
    tapB(g);
    CHECK(says(g, "SLOT 3: EMPTY", Pal::INK_DIM));
    const int cap = g.rig().modStorageCap();
    CHECK(says(g, fmt("HAVE 1/%d", cap).c_str(), cap > 1 ? Pal::INK_DIM : Pal::WARN));
    CHECK(gate > g.petRecord().level && says(g, fmt("REQUIRES LVL %d", gate).c_str(), Pal::HOT));
    g.livePet().level = gate;
    CHECK(says(g, fmt("REQUIRES LVL %d", gate).c_str(), Pal::INK_DIM));

    foldMenu(g);
    openTab(g, 2);
    CHECK(says(g, fmt("TIER 1/%d", kSimDummyTiers).c_str(), Pal::INK_DIM));
    tapA(g);
    CHECK(says(g, fmt("TIER 2/%d", kSimDummyTiers).c_str(), Pal::INK_DIM));
}

// The MOVES list and its picker say what each slot takes, what is in it and what a choice
// would do, down to the question a swap asks.
void test_loadout_move_picker_names_what_it_changes() {
    Game g{StartMode::Hatched, "malbear"};
    const char* const worn = g.petRecord().moves.equipped(2);
    CHECK(worn != nullptr);
    const std::string wornName = g.content().move(worn)->displayName;
    openTab(g, 1);
    const Framebuffer firstRow = rendered(g);
    tapA(g);
    CHECK(!sameFrame(firstRow, rendered(g)));
    tapA(g);
    tapB(g);
    CHECK(says(g, ("REMOVE " + wornName).c_str(), Pal::INK_DIM));
    CHECK(says(g, "REMOVE THE EQUIPPED MOVE.", Pal::INK));
    CHECK(hints(g, "A NEXT  B OPEN  HOLD B ALL", Pal::INK));

    const auto rows = ownedMoveList(g.content(), g.petRecord().moves,
                                    {g.slotRequiredKind(2), g.pet()->stage, g.pet()->line, 2,
                                     MoveListScope::Fitting});
    CHECK(rows.size() >= 2);
    const MoveDef* other = std::strcmp(rows[1]->id, worn) == 0 ? rows[0] : rows[1];
    tapA(g);
    if (other == rows[1]) tapA(g);
    CHECK(says(g, ("SWAPS OUT " + wornName).c_str(), Pal::INK_DIM));
    tapB(g);
    tapB(g);
    CHECK(says(g, fmt("REPLACE WITH %s?", other->displayName).c_str(), Pal::INK));
    CHECK(hints(g, "A TOGGLE  B CONFIRM  C BACK", Pal::INK));
    const Framebuffer onCancel = rendered(g);
    tapA(g);
    CHECK(!sameFrame(onCancel, rendered(g)));
    tapB(g);
    CHECK(onSlots(g, LoadoutTab::Moves));
    CHECK(std::strcmp(g.petRecord().moves.equipped(2), other->id) == 0);

    g.livePet().moves.unequip(2);
    CHECK(says(g, moveKindTag(g.slotRequiredKind(2)), Pal::ACCENT));
    tapB(g);
    CHECK(says(g, "- SLOT EMPTY -", Pal::INK_DIM));

    // Held B lists the moves still ahead of the pet, each with the stage that opens it.
    Game p{StartMode::Hatched, "paypup"};
    const MoveDef* ahead = nullptr;
    for (const MoveDef* m : p.content().allMoves())
        if (!ahead && m->kind == p.slotRequiredKind(0) && p.petRecord().moves.owns(m->id) &&
            !moveUnlockedAtStage(*m, p.pet()->stage))
            ahead = m;
    CHECK(ahead != nullptr);
    openTab(p, 1);
    tapB(p);
    const std::string gate = fmt("EVO %s", stageName(ahead->minStage));
    CHECK(!says(p, gate.c_str(), Pal::INK_DIM));
    holdB(p, kScreenHoldMs + kHeartbeatMs);
    CHECK(says(p, gate.c_str(), Pal::INK_DIM));
}

// The same for a mod, where the swap destroys what it takes out.
void test_loadout_mod_picker_names_what_it_discards() {
    Game g{StartMode::Hatched};
    stockSpares(g);
    const char* const worn = g.petRecord().mods.equipped(0);
    CHECK(worn != nullptr);
    const std::string discards = fmt("DISCARDS %s", g.content().mod(worn)->displayName);
    const auto rows = ownedModList(g.content(), g.modHoldings(), g.petRecord().level,
                                   g.pet()->line, 0);
    const auto ready = [&g](const ModDef& m) {
        return fmt("EQUIP LVL %d - OK", modEquipLevel(m));
    };
    openTab(g, 0);
    tapB(g);
    CHECK(says(g, discards.c_str(), Pal::INK_DIM));
    CHECK(says(g, ready(*rows[0]).c_str(), Pal::INK_DIM));
    const Framebuffer firstRow = rendered(g);
    tapA(g);
    CHECK(!sameFrame(firstRow, rendered(g)));
    tapB(g);
    tapB(g);
    CHECK(says(g, fmt("EQUIP %s", rows[1]->displayName).c_str(), Pal::INK));
    CHECK(says(g, discards.c_str(), Pal::HOT));
    const Framebuffer onCancel = rendered(g);
    tapA(g);
    CHECK(!sameFrame(onCancel, rendered(g)));
    tapB(g);
    CHECK(onSlots(g, LoadoutTab::Mods));
    CHECK(std::strcmp(g.petRecord().mods.equipped(0), rows[1]->id) == 0);
}

// A held B reads the slot under the cursor, whichever was opened last.
void test_loadout_hold_reads_the_slot_under_the_cursor() {
    Game g{StartMode::Hatched, "malbear"};
    openTab(g, 1);
    tapB(g);                                              // slot 1's picker, and out
    tapC(g);
    for (int slot = 0; slot < 3; ++slot) {
        holdB(g, kScreenHoldMs + kHeartbeatMs);
        CHECK(says(g, g.content().move(g.petRecord().moves.equipped(slot))->displayName, Pal::INK));
        tapC(g);
        tapA(g);
    }
}

// The mod picker judges each mod for THIS pet and THIS slot, and an empty move slot names the
// kind it takes.
void test_loadout_pickers_fit_the_pet_they_are_for() {
    const auto picker = [](const char* pet, int level) {
        Game g{StartMode::Hatched, pet};
        g.livePet().level = level;
        g.liveOperator().modPool = ModPool{};
        for (const ModDef* m : g.content().allMods())
            if (m->requiresLine && std::strcmp(m->requiresLine, "phishing") == 0) g.grantMod(m->id);
        openTab(g, 0);
        tapB(g);
        return rendered(g);
    };
    const auto locked = [](const Framebuffer& fb) {
        return finds(fb, "LOCKED", palColor(Pal::HOT));
    };
    CHECK(!locked(picker("goliauth", 60)));
    CHECK(locked(picker("goliauth", 1)));
    CHECK(locked(picker("bruinforce", 60)));

    Game g{StartMode::Hatched, "malbear"};
    for (int i = 0; i < 3; ++i) g.livePet().moves.unequip(i);
    openTab(g, 1);
    for (int i = 0; i < 3; ++i) CHECK(says(g, moveKindTag(g.slotRequiredKind(i)), Pal::ACCENT));
}
