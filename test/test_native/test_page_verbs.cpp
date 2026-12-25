// test_page_verbs.cpp: native gates for the device-wide verb rule (VISUAL_LANGUAGE §4.1): the
// button bar names what B does, the row cursor marks only what is selected, and a page where B
// can do nothing drops it from the bar and says why.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these.
#include "test_gates.h"

#include "core/content/content_arcade.h"
#include "core/model/sim_dummy.h"
#include "core/ui/arcade_screen.h"
#include "core/ui/arch_screen.h"
#include "core/ui/maint_screen.h"
#include "core/ui/mods_screen.h"
#include "core/ui/train_screen.h"
#include "core/ui/walk_screens.h"

namespace {

const ContentRegistry& reg() {
    static const ContentRegistry r = ContentRegistry::embedded();
    return r;
}

// How many row cursors stand on the frame, in the accent they are drawn in.
int cursors(const Framebuffer& fb) {
    const Rgb565 c = palColor(Pal::ACCENT);
    const auto at = [&](int x, int y) {
        for (int row = 0; row < 7; ++row) {
            const int w = (row <= 3 ? row : 6 - row) + 1;
            for (int i = 0; i < 5; ++i)
                if ((fb.get(x + i, y + row) == c) != (i < w)) return false;
        }
        return true;
    };
    int n = 0;
    for (int y = 0; y + 7 <= kActiveH; ++y)
        for (int x = 0; x + 5 <= kActiveW; ++x) n += at(x, y);
    return n;
}

// The band whole: a page offering more than it should still ends in the words expected.
bool barReads(const Framebuffer& fb, const char* bar) {
    const Framebuffer want = drawn([&](Framebuffer& f) { drawHintBand(f, bar); });
    return !regionDiffers(fb, want, 0, kActiveH - kHintBandH, kActiveW, kActiveH);
}

struct Page {
    const char* bar;      // what the band reads
    const char* reason;   // why B is not on it, or nullptr
    int picks;            // rows with something to select between
};
void checkPage(const Framebuffer& fb, const Page& want) {
    CHECK(cursors(fb) == want.picks);
    CHECK(barReads(fb, want.bar));
    if (!want.reason) return;
    bool said = false;
    for (const Pal p : {Pal::INK_DIM, Pal::WARN, Pal::HOT, Pal::CALM})
        said = said || finds(fb, want.reason, palColor(p));
    CHECK(said);
}

}  // namespace

// --- Gate: an item, a mod and a move name their verb in the bar alone ---
void test_verb_rule_on_detail_pages() {
    const ItemDef& food = *reg().item("dyno_nuggets");
    ItemDetailView iv;
    iv.qty = 1;
    const auto item = [&] { return drawn([&](Framebuffer& f) { drawItemDetail(f, food, iv); }); };
    checkPage(item(), {"B FEED  C BACK", nullptr, 0});
    iv.gate = "- NOT NOW -";
    checkPage(item(), {"C BACK", "- NOT NOW -", 0});

    const ModDef& m = *reg().mod("raid_mirror");
    ModSlots slots;
    ModPool pool;
    pool.grant(m.id, 2);
    ModDetailView mv;
    mv.petLevel = modEquipLevel(m);
    const auto mod = [&] {
        return drawn([&](Framebuffer& f) { drawModDetail(f, reg(), {slots, pool}, m, mv); });
    };
    checkPage(mod(), {"B EQUIP  C BACK", nullptr, 0});
    mv.petLevel -= 1;
    checkPage(mod(), {"C BACK", "LOCKED", 0});
    mv.petLevel += 1;
    slots.install(2, m.id, pool);
    checkPage(mod(), {"C BACK", "LOCKED - IN SLOT 3", 0});
    mv.slot = 2;
    checkPage(mod(), {"C BACK", "EQUIPPED HERE", 0});

    const std::vector<const MoveDef*> moves = reg().allMoves();
    const MoveDef* late = nullptr;
    for (const MoveDef* x : moves)
        if (x->minStage == Stage::Daemon && !late) late = x;
    CHECK(late != nullptr);
    MoveDetailView v;
    v.petStage = Stage::Daemon;
    const auto move = [&] {
        return drawn([&](Framebuffer& f) { drawMoveDetail(f, reg(), *late, v); });
    };
    CHECK(cursors(move()) == 0 && !finds(move(), "SWAPS OUT", palColor(Pal::INK_DIM)));
    const MoveDef* other = moves.front() == late ? moves.back() : moves.front();
    v.replaces = other;
    CHECK(finds(move(), fmt("SWAPS OUT %s", other->displayName).c_str(), palColor(Pal::INK_DIM)));
    v.equippedHere = true;
    CHECK(cursors(move()) == 0 && finds(move(), "EQUIPPED", palColor(Pal::CALM)));
    const auto offered = [&] { return finds(move(), "EQUIP", palColor(Pal::INK)); };
    CHECK(!offered());
    v.equippedHere = false;
    CHECK(offered());
    v.petStage = Stage::Script;
    const std::string gate = fmt("LOCKED - EVOLVE TO %s", stageName(late->minStage));
    CHECK(cursors(move()) == 0 && !offered() && finds(move(), gate.c_str(), palColor(Pal::HOT)));
}

// --- Gate: the pick lists under them say why the focused row cannot go in ---
void test_verb_rule_on_pick_lists() {
    const ModDef& m = *reg().mod("raid_mirror");
    ModSlots slots;
    ModPool pool;
    pool.grant(m.id, 2);
    slots.install(2, m.id, pool);
    pool.grant(m.id, 2);
    ModPickerView mv;
    mv.petLevel = modEquipLevel(m);
    const Framebuffer mods = drawn([&](Framebuffer& f) {
        drawModPicker(f, reg(), {slots, pool}, mv);
    });
    CHECK(cursors(mods) == 1 && finds(mods, "LOCKED - IN SLOT 3", palColor(Pal::HOT)));

    // One owned move, still shut to a Process.
    const MoveDef* late = nullptr;
    for (const MoveDef* x : reg().allMoves())
        if (x->minStage == Stage::Daemon && x->kind == MoveDef::Kind::Attack) late = x;
    CHECK(late != nullptr);
    MoveLoadout load;
    load.grant(late->id);
    MovePickerView v;
    v.petStage = Stage::Process;
    v.showAll = true;
    v.pick = 1;
    const Framebuffer list = drawn([&](Framebuffer& f) { drawMovePicker(f, reg(), load, v); });
    const std::string gate = fmt("LOCKED - EVOLVE TO %s", stageName(late->minStage));
    CHECK(cursors(list) == 1 && finds(list, gate.c_str(), palColor(Pal::ACCENT)));
}

// --- Gate: the payment picker's cursor is the only one, and a failing QUICK states its price ---
void test_verb_rule_on_maint_pages() {
    PetModel pet;
    pet.setFragmentation(40);
    for (const MaintKind kind : {MaintKind::Defrag, MaintKind::Av}) {
        MaintActionView v;
        v.kind = kind;
        v.played.name = "FRAGGER";
        v.played.unit = "RUN";
        const auto page = [&] {
            return drawn([&](Framebuffer& f) { drawMaintAction(f, pet, v); });
        };
        const std::string cost = fmt("FAIL: +%d FRAG, +1 ERROR", kMaintFailPenalty);
        const char* bar = kind == MaintKind::Defrag ? "A SWITCH  B RUN  C BACK"
                                                    : "A SWITCH  B SCAN  C BACK";
        checkPage(page(), {bar, cost.c_str(), 1});
        v.method = MaintMethod::Played;
        checkPage(page(), {bar, nullptr, 1});
        CHECK(!finds(page(), cost.c_str(), palColor(Pal::INK_DIM)));
        v.answer = MaintAnswer::NotEnoughBits;
        checkPage(page(), {"A SWITCH  C BACK", "- NOT ENOUGH BITS -", 1});
        v.answer = MaintAnswer::NoTool;
        checkPage(page(), {"A SWITCH  C BACK", "- NO DEFRAG TOOL -", 1});
        v.answer = MaintAnswer::NothingToDo;
        checkPage(page(), {"A SWITCH  C BACK",
                           kind == MaintKind::Defrag ? "- NOTHING TO DEFRAGMENT -"
                                                     : "- SYSTEM CLEAN -", 1});
    }
}

// --- Gate: a cabinet and the sim tier are dials, so neither has a cursor ---
void test_verb_rule_on_dials() {
    const Framebuffer cab = drawn([](Framebuffer& f) {
        drawArcadeCabinet(f, reg(), arcadeGames()[0], ArcadeDifficulty::Medium, {});
    });
    checkPage(cab, {"A DIFF  B START  C BACK", nullptr, 0});
    const Framebuffer sim = drawn([](Framebuffer& f) { drawSimTier(f, 0, kSimDummyTiers); });
    checkPage(sim, {"A TIER  B START  C BACK", nullptr, 0});
}

// --- Gate: ARCH offers only what it can do, and a full rack says so ---
void test_verb_rule_on_arch_pages() {
    ArchConfirmView v;
    v.pet = reg().creature("paypup");
    const auto record = [&](ArchAction a) {
        return drawn([&](Framebuffer& f) { drawArchRecord(f, a, v); });
    };
    const auto egg = [&] { return drawn([&](Framebuffer& f) { drawArchNewEgg(f, v); }); };
    checkPage(record(ArchAction::Deploy), {"A NEXT  B OPEN  C BACK", nullptr, 1});
    checkPage(record(ArchAction::Release), {"A NEXT  B OPEN  C BACK", nullptr, 1});
    v.isActive = true;
    checkPage(record(ArchAction::Store), {"B STORE  C BACK", nullptr, 0});
    checkPage(egg(), {"B HATCH  C BACK", nullptr, 0});
    v.rackFull = true;
    checkPage(record(ArchAction::Store), {"C BACK", "- NO FREE RACK SLOT -", 0});
    checkPage(egg(), {"C BACK", "- NO FREE RACK SLOT -", 0});

    ArchSaleSheet sale;
    sale.daemon = reg().creature("goliauth");
    sale.offers[0].available = true;
    const auto trade = [&] { return drawn([&](Framebuffer& f) { drawArchSale(f, sale); }); };
    checkPage(trade(), {"A NEXT  B TRADE  C BACK", nullptr, 1});
    sale.focus = SaleOffer::Hotfix;
    std::snprintf(sale.offers[2].value, sizeof(sale.offers[2].value), "ACTIVE HAS NONE");
    checkPage(trade(), {"A NEXT  C BACK", "ACTIVE HAS NONE", 1});
}

// --- Gate: a status line and a title are not selections ---
void test_verb_rule_off_the_menus() {
    const Framebuffer badge = drawn([](Framebuffer& f) {
        drawExploreBadge(f, "CITRUS 1", 0, 10, ExploreBadgeMode::Wins);
    });
    CHECK(cursors(badge) == 0 && finds(badge, "EXPL CITRUS 1", palColor(Pal::INK)));

    Game g{StartMode::Hatched};
    enterHackerSlot(g, HackerSlotId::Crew);
    g.setHomeNetwork(0x001122334455ull, "HOME_AP");
    for (int i = 0; i < 3; ++i) i ? tapB(g) : tapA(g);
    const auto page = [&] { return drawn([&](Framebuffer& f) { g.render(f); }); };
    CHECK(cursors(page()) == 0 && says(g, "B ENLIST", Pal::ACCENT));
    tapB(g);
    CHECK(cursors(page()) == 0);
    CHECK(says(g, "JOINED", Pal::ACCENT) && says(g, "B LEAVE", Pal::ACCENT));
}
