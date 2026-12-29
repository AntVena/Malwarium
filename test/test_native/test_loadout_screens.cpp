// test_loadout_screens.cpp: what the LOADOUT pages draw (core/ui/mods_screen.h, train_screen.h):
// what each row says of a mod or a move, and what the page under the list says of the focused
// one. How the buttons walk them is test_loadout.cpp's.
#include "test_gates.h"

#include "core/model/sim_dummy.h"

namespace {

const ContentRegistry& reg() {
    static const ContentRegistry r = ContentRegistry::embedded();
    return r;
}

// The y of `words`, which have to be on the frame.
int rowOf(const Framebuffer& fb, const std::string& words, Pal ink) {
    int y = -1;
    CHECK(finds(fb, words.c_str(), palColor(ink), nullptr, &y));
    return y;
}
bool lit(const Framebuffer& fb, int y) { return fb.get(5, y) == palColor(Pal::TRACK); }
bool scrolls(const Framebuffer& fb) {
    return fb.get(kActiveW - 3, kRowTop) == palColor(Pal::INK_DIM);
}

// Attack moves anyone can learn, with names short enough to stand whole beside a tag.
std::vector<const MoveDef*> plainAttacks() {
    std::vector<const MoveDef*> out;
    for (const MoveDef* m : reg().allMoves())
        if (m->kind == MoveDef::Kind::Attack && !m->line &&
            std::strcmp(m->id, "quick_jab") != 0 && std::strlen(m->displayName) <= 14)
            out.push_back(m);
    return out;
}

// A pool of mods, and what a pet wears. Slot 1 is the one being filled.
struct Rack {
    ModSlots slots;
    ModPool pool;
    ModPickerView v;

    Rack() {
        v.slot = 1;
        v.petLevel = 99;
    }
    const ModDef& spare(const char* id, int count = 1) {
        for (int i = 0; i < count; ++i) CHECK(pool.grant(id, count));
        return *reg().mod(id);
    }
    Framebuffer picker() const {
        return drawn([&](Framebuffer& f) { drawModPicker(f, reg(), {slots, pool}, v); });
    }
    Framebuffer page(const ModDef& m, int cap = 9) const {
        return drawn([&](Framebuffer& f) {
            drawModDetail(f, reg(), {slots, pool}, m, {v.slot, v.petLevel, v.petLine, cap, 0});
        });
    }
};

}  // namespace

// --- Gate: a mod row says why it cannot go in, or that it is in already ---
void test_mod_rows_say_where_each_one_stands() {
    Rack r;
    r.slots.setEquipped(0, "nop_sled");
    r.slots.setEquipped(1, "tpm_chip");
    const ModDef& first = r.spare("nop_sled");
    const ModDef& here = r.spare("tpm_chip");
    const ModDef& two = r.spare("drm_stripper", 2);
    const ModDef* lineOnly = nullptr;
    for (const ModDef* m : reg().allMods())
        if (m->requiresLine && std::strcmp(m->requiresLine, "worm") == 0) lineOnly = m;
    CHECK(lineOnly != nullptr);
    r.spare(lineOnly->id);

    Framebuffer fb = r.picker();
    CHECK(titled(fb, "SLOT 2") && !scrolls(fb));
    CHECK(beside(fb, first.displayName, Pal::INK_DIM, "SLOT 1", Pal::HOT));
    CHECK(beside(fb, here.displayName, Pal::INK, fmt("ON %s", here.effectTag), Pal::CALM));
    CHECK(beside(fb, fmt("%s x2", two.displayName), Pal::INK, two.effectTag, Pal::ACCENT));
    CHECK(!finds(fb, fmt("%s x1", here.displayName).c_str(), palColor(Pal::INK)));
    CHECK(finds(fb, "LINE", palColor(Pal::HOT)));
    CHECK(!finds(fb, "- NO MODS HELD -", palColor(Pal::INK_DIM)));

    // The panel under the list is the focused row's. One that cannot go in discards nothing.
    const auto rows = ownedModList(reg(), {r.slots, r.pool}, r.v.petLevel, nullptr, r.v.slot);
    for (r.v.pick = 0; r.v.pick < static_cast<int>(rows.size()); ++r.v.pick) {
        const ModDef* m = rows[r.v.pick];
        fb = r.picker();
        CHECK(finds(fb, "DISCARDS TPM Chip", palColor(Pal::INK_DIM)) == (m == &two));
        CHECK(finds(fb, "LOCKED - IN SLOT 1", palColor(Pal::HOT)) == (m == &first));
        CHECK(finds(fb, "LOCKED - REQUIRES WORM LINE", palColor(Pal::HOT)) == (m == lineOnly));
    }

    // A level short, a row says which level.
    r.v = {};
    r.v.slot = 1;
    r.v.petLevel = modEquipLevel(two) - 1;
    CHECK(beside(r.picker(), fmt("%s x2", two.displayName), Pal::INK_DIM,
                 fmt("L%d", modEquipLevel(two)), Pal::HOT));
}

// --- Gate: an empty pool says so, and a long one says where in it the cursor is ---
void test_mod_picker_counts_only_a_list_it_cannot_show_whole() {
    Rack r;
    CHECK(finds(r.picker(), "- NO MODS HELD -", palColor(Pal::INK_DIM)));
    const std::vector<const ModDef*> all = reg().allMods();
    for (int i = 0; i < 6; ++i) r.spare(all[i]->id);
    CHECK(titled(r.picker(), "SLOT 2", "") && !scrolls(r.picker()));
    r.spare(all[6]->id);
    r.v.pick = 1;
    CHECK(titled(r.picker(), "SLOT 2", "2/7") && scrolls(r.picker()));

    // What is being lost for good is asked over a box of its own, not over the list.
    r.slots.setEquipped(1, "tpm_chip");
    r.v.confirmActive = true;
    r.v.pendingId = all[1]->id;
    const Framebuffer fb = r.picker();
    CHECK(finds(fb, "- PERMANENT -", palColor(Pal::HOT)));
    CHECK(lit(fb, 88) && lit(fb, 151));
}

// --- Gate: a mod's page states what it asks for, and why B does nothing ---
void test_mod_page_states_its_gates() {
    Rack r;
    r.slots.setEquipped(0, "nop_sled");
    Framebuffer fb = r.page(*reg().mod("nop_sled"));
    CHECK(titled(fb, "MODS"));
    CHECK(pictured(fb, *reg().sprite("ICON_MOD_NOP_SLED"), kMargin, 30));
    CHECK(finds(fb, "LOCKED - IN SLOT 1", palColor(Pal::HOT)));
    CHECK(!finds(fb, "ONE-SHOT: CONSUMED ON USE", palColor(Pal::INK)));

    const ModDef* once = nullptr;
    const ModDef* lineOnly = nullptr;
    for (const ModDef* m : reg().allMods()) {
        if (m->oneShot) once = m;
        if (m->requiresLine) lineOnly = m;
    }
    CHECK(once && lineOnly);
    CHECK(finds(r.page(*once), "ONE-SHOT: CONSUMED ON USE", palColor(Pal::INK)));

    // The line's own row is lit, and nothing under it says so again.
    std::string line = lineOnly->requiresLine;
    for (char& c : line) c = static_cast<char>(std::toupper(c));
    fb = r.page(*lineOnly);
    CHECK(finds(fb, ("REQUIRES " + line + " LINE").c_str(), palColor(Pal::HOT)));
    CHECK(!finds(fb, "LOCKED", palColor(Pal::HOT)));

    // The count warns at the cap and not before.
    const ModDef& chip = r.spare("tpm_chip", 2);
    CHECK(finds(r.page(chip, 3), "HAVE 2/3", palColor(Pal::INK_DIM)));
    CHECK(finds(r.page(chip, 2), "HAVE 2/2", palColor(Pal::WARN)));
}

// --- Gate: a pet is offered only moves it could use from that slot ---
void test_move_list_leaves_out_what_cannot_go_in() {
    const auto plain = plainAttacks();
    CHECK(plain.size() >= 3);
    const MoveDef* worms = nullptr;
    for (const MoveDef* m : reg().allMoves())
        if (m->kind == MoveDef::Kind::Attack && m->line && !std::strcmp(m->line, "worm")) worms = m;
    CHECK(worms != nullptr);
    MoveLoadout load;
    for (const MoveDef* m : {plain[0], plain[1], plain[2], worms}) load.grant(m->id);
    load.equip(0, plain[0]->id);
    load.equip(1, plain[1]->id);
    const auto offers = [&](const MoveDef* m, int slot, const char* line, MoveListScope scope) {
        const auto rows = ownedMoveList(
            reg(), load, {MoveDef::Kind::Attack, Stage::Daemon, line, slot, scope});
        return std::find(rows.begin(), rows.end(), m) != rows.end();
    };
    for (int slot = 0; slot < 2; ++slot) {
        CHECK(offers(plain[slot], slot, nullptr, MoveListScope::Fitting));
        CHECK(!offers(plain[1 - slot], slot, nullptr, MoveListScope::Fitting));
        CHECK(offers(plain[1 - slot], slot, nullptr, MoveListScope::AllOwned));
        CHECK(offers(plain[2], slot, nullptr, MoveListScope::Fitting));
    }
    CHECK(offers(worms, 0, "worm", MoveListScope::Fitting));
    CHECK(!offers(worms, 0, "trojan", MoveListScope::Fitting));
}

// --- Gate: a move row says where each one stands ---
void test_move_rows_say_where_each_one_stands() {
    const auto plain = plainAttacks();
    CHECK(plain.size() >= 5);
    MoveLoadout load;
    for (int i = 0; i < 3; ++i) load.grant(plain[i]->id);
    load.equip(0, plain[0]->id);
    load.equip(1, plain[1]->id);
    MovePickerView v;
    v.slot = 1;
    v.petStage = Stage::Daemon;
    v.showAll = true;
    const auto picker = [&] {
        return drawn([&](Framebuffer& f) { drawMovePicker(f, reg(), load, v); });
    };
    const std::string kind = moveKindTag(MoveDef::Kind::Attack);
    Framebuffer fb = picker();
    CHECK(titled(fb, ("SLOT 2 - " + kind + " ALL").c_str()) && !scrolls(fb));
    CHECK(beside(fb, plain[0]->displayName, Pal::INK_DIM, "SLOT 1", Pal::INK_DIM));
    // From the tag, because the REMOVE row above names the same move.
    CHECK(beside(fb, "ON " + kind, Pal::CALM, plain[1]->displayName, Pal::INK));
    CHECK(beside(fb, plain[2]->displayName, Pal::INK, kind, Pal::ACCENT));
    for (const Pal ink : {Pal::CALM, Pal::ACCENT})
        CHECK(!beside(fb, plain[2]->displayName, Pal::INK, "ON " + kind, ink));
    CHECK(pictured(fb, *moveIcon(reg(), plain[2]->id), 22,
                   rowOf(fb, plain[2]->displayName, Pal::INK) - 7));

    // Row 0 empties the slot, and says what the pet then fights with.
    CHECK(finds(fb, "EMPTY SLOT USES Quick Jab", palColor(Pal::INK_DIM)));
    CHECK(lit(fb, kRowTop));
    v.pick = 3;
    fb = picker();
    CHECK(!lit(fb, kRowTop) && lit(fb, rowOf(fb, plain[2]->displayName, Pal::INK)));

    // A swap is asked over a box of its own.
    v.confirmActive = true;
    v.pendingId = plain[2]->id;
    fb = picker();
    CHECK(lit(fb, 96) && lit(fb, 139));

    // More than the list can hold, and the header says where in it the cursor is.
    v.confirmActive = false;
    v.pick = 0;
    load.grant(plain[3]->id);
    CHECK(titled(picker(), ("SLOT 2 - " + kind + " ALL").c_str(), "") && !scrolls(picker()));
    load.grant(plain[4]->id);
    CHECK(titled(picker(), ("SLOT 2 - " + kind + " ALL").c_str(), "1/6") && scrolls(picker()));
}

// --- Gate: MOVES numbers every slot and draws what is in it ---
void test_move_slots_show_what_is_in_them() {
    const MoveDef* worn = plainAttacks().front();
    MoveLoadout load;
    load.grant(worn->id);
    load.equip(0, worn->id);
    const MoveDef::Kind kinds[kMaxMoveSlots] = {MoveDef::Kind::Attack, MoveDef::Kind::Defend};
    LoadoutView v;
    v.slotKinds = kinds;
    v.stage = Stage::Process;
    const int open = MoveLoadout::slotsForStage(v.stage);
    CHECK(open > 1 && open < kMaxMoveSlots);
    const auto slots = [&] {
        return drawn([&](Framebuffer& f) { drawLoadout(f, reg(), load, v); });
    };
    const Framebuffer fb = slots();
    CHECK(titled(fb, "MOVES"));
    const int top = rowOf(fb, worn->displayName, Pal::INK);
    CHECK(beside(fb, worn->displayName, Pal::INK, moveKindTag(worn->kind), Pal::ACCENT));
    const int pitch = rowOf(fb, "Quick Jab", Pal::INK_DIM) - top;
    for (int i = 0; i < kMaxMoveSlots; ++i) {
        const int y = top + i * pitch;
        CHECK(onRow(fb, fmt("%d", i + 1), Pal::INK_DIM, y));
        CHECK(onRow(fb, "Quick Jab", Pal::INK_DIM, y) == (i > 0 && i < open));
        CHECK(onRow(fb, fmt("UNLOCK: %s", stageName(MoveLoadout::stageUnlockingSlot(i))),
                    Pal::INK_DIM, y) == (i >= open));
        const SpriteData& icon = i == 0     ? *moveIcon(reg(), worn->id)
                                 : i < open ? *reg().sprite("ICON_MOVE_SLOT_EMPTY")
                                            : *reg().sprite("ICON_MOVE_SLOT_LOCKED");
        CHECK(pictured(fb, icon, 36, y - 6));
    }
    for (v.cursor = 0; v.cursor < open; ++v.cursor)
        for (int i = 0; i < open; ++i) CHECK(lit(slots(), top + i * pitch) == (i == v.cursor));

    // A name too long for its row stops short of the kind it stands beside.
    const MoveDef* longest = worn;
    for (const MoveDef* m : reg().allMoves())
        if (textWidth(m->displayName) > textWidth(longest->displayName)) longest = m;
    load.grant(longest->id);
    load.equip(0, longest->id);
    CHECK(onRow(slots(), moveKindTag(longest->kind), Pal::ACCENT, top));
}

// --- Gate: the practice dummy keeps up with the pet it is for ---
void test_practice_dummy_grows_with_the_pet() {
    const CombatEnemy base = simDummy(0);
    CombatEnemy grown = base;
    applySimDummyLevelScale(grown, 12);
    CHECK(grown.hasLevel && grown.level == 12);
    CHECK(grown.maxHealth == base.maxHealth + 12 * kSimDummyHealthPerLevel);
    CHECK(grown.speed == base.speed + 12 / kSimDummySpeedPerNLevels);
}

// --- Gate: a move's own page and the PRACTISE dial name what they are about ---
void test_move_page_and_practise_name_their_subject() {
    const MoveDef& m = *plainAttacks().front();
    const Framebuffer page =
        drawn([&](Framebuffer& f) { drawMoveDetail(f, reg(), m, {Stage::Daemon}); });
    CHECK(titled(page, "MOVE") && pictured(page, *moveIcon(reg(), m.id), kMargin, 30));

    for (int tier = 0; tier < kSimDummyTiers; ++tier) {
        const Framebuffer sim =
            drawn([&](Framebuffer& f) { drawSimTier(f, tier, kSimDummyTiers); });
        CHECK(titled(sim, "SIM-BATTLE"));
        CHECK(beside(sim, "DUMMY TIER:", Pal::INK_DIM, fmt("TIER %d/%d", tier + 1, kSimDummyTiers),
                     Pal::INK_DIM));
        CHECK(finds(sim, fmt("< %s >", simDummyName(tier)).c_str(), palColor(Pal::INK)));
        CHECK(finds(sim, "SAFE - NO INJURY.", palColor(Pal::INK_DIM)));
        CHECK(finds(sim, "BUILDS COMBAT STATS.", palColor(Pal::INK_DIM)));
    }
}
