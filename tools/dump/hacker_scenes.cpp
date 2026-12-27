#include "scenes.h"

#include "core/app/game_internal.h"      // kMergeRecipeCount: the MERGE HUB dump wins them all
#include "core/app/game_rig_shop.h"      // kRigSlotServices: the SHOP's SERVICES head slot
#include "core/content/content_crews.h"
#include "core/model/hacker_rank.h"
#include "core/render/font.h"            // textWidth: picking the widest of a table

namespace mal::dump {

namespace {

constexpr uint64_t kHomeRouter = 0x001122334455ull;

// The widest identity the operator screens can hold, all at once: the longest crew name on
// the roster, a zone Title equipped, and the rank the longest title on the ladder unlocks
// at. The default seed is a rank-2 operator with no crew and no Title, which is exactly the
// state in which none of these lines have to share a row with anything.
void seedWidestIdentity(Game& game) {
    int widest = 0;
    for (int i = 1; i < kCrewCount; ++i)
        if (textWidth(kCrews[i].displayName) > textWidth(kCrews[widest].displayName))
            widest = i;
    // Enlisting is gated on a home network, and the HOME NET row is one of the lines being
    // looked at, so the SSID is a long one.
    game.setHomeNetwork(kHomeRouter, "THE_PROMISED_LAN");
    game.joinCrew(widest);
    game.unlockTitle(0);
    int longest = 0;
    for (int i = 1; i < hackerRankTierCount(); ++i)
        if (textWidth(hackerRankTitle(hackerRankTierUnlock(i))) >
            textWidth(hackerRankTitle(hackerRankTierUnlock(longest))))
            longest = i;
    setNetworksSeen(game, hackerRankTierUnlock(longest) *
                              (kHackerRankXpPerRank / kHackerRankXpPerNetwork));
}

// Identity and economy, so the PROFILE viewer and the SHOP list read populated.
void seedOperator(Session& session) {
    Game& game = session.game;
    game.liveOperator().bits = 600;
    setNetworksSeen(game, 27);                  // R2 + populated NETS
    game.setAuditMode(AuditMode::ScanCapture);
    for (int i = 0; i < 3; ++i) {               // a few SHAKES
        const uint8_t bssid[6] = {0x02, 0, 0, 0, 0, static_cast<uint8_t>(i)};
        game.registerHandshake(bssid);
    }
    if (session.on("decorated")) seedWidestIdentity(game);
    // A battery reading, so the face's glyph can be LOOKED at: the native tier can prove
    // the fill level is right but not that it clears the text beside it.
    if (const int percent = session.num("batt:", -1); percent >= 0) {
        PowerStatus p;
        p.present = true;
        p.percent = percent;
        p.charging = session.on("charging");
        game.setPowerStatus(p);
    }
}

// There is no radio on the host, so LINK's and PEERS' lists are met here: one operator per
// side plus an unenlisted one, which shows all three crew presentations at once.
void meetPeers(Session& session) {
    const PeerHello peers[] = {
        {"GHOSTKEY", "Paypup", "DENIERS OF SERVICE", 2, 4, CrewTeam::Blue},
        {"NULLRIDER", "Malbear", "EIGHT PWNS", 3, 7, CrewTeam::Red},
        {"LURKER_7", "CryptoShell", "", 1, 1, CrewTeam::Blue},
    };
    uint64_t key = 0xBEEF0000ull;
    for (const PeerHello& peer : peers) session.game.meetPeer(key++, peer);
}

// The SHOP. "hub" buys the MERGE HUB first: the way to see the list with and without it.
// "services" buys the two rows that RUN on their own, which is what puts the SERVICES head
// slot on the list. "ask" adds the auto-gear pair, the three-way services, whose SET verbs are
// the widest primary the hint line carries.
void buyForShop(Session& session) {
    Game& game = session.game;
    if (session.on("hub")) {
        game.liveOperator().bits = 99999;
        game.buyRigUpgrade(kRigRowMergeHub);
    }
    if (session.on("services")) {
        game.liveOperator().bits = 999999;
        game.buyRigUpgrade(kRigRowAutoBackup);
        game.buyRigUpgrade(kRigRowDiskMaintenance);
        if (session.on("ask"))
            for (const RigRow row : kAutoGearRows) game.buyRigUpgrade(row);
    }
}
// "board" opens the SERVICES list, and "info" one service's page: the third of the SHOP's
// screens, reached by holding B.
void openServices(Session& session) {
    for (int k = 0; k <= kRigUpgradeCount &&
                    session.game.rigShopScreen().slot() != kRigSlotServices;
         ++k)
        session.tap(Button::A);
    if (session.on("board") || session.on("info")) session.tap(Button::B);
    if (!session.on("info")) return;
    // DISK MAINTENANCE is the page with something to read: a billed service, and the only
    // readout with a live price on it.
    session.tap(Button::A);
    session.press(Button::B);
    session.run(1, kServiceInfoHoldMs + kHeartbeatMs);
    session.release(Button::B);
}
void workShop(Session& session) {
    if (session.on("services")) openServices(session);
    session.tap(Button::A, session.num("row:"));
    if (session.on("buy")) session.press(Button::B);
}

// The MERGE HUB's slot is a Rig Shop purchase, so it is bought before entering or the
// carousel gates the slot. "recipes" wins every recipe the way a solved Decryptogram does
// (no Bits path reaches one), so the list draws unlocked rather than a column of LOCKED;
// "stock" fills the bag so the focused row reads craftable rather than short.
void stockMerge(Session& session) {
    Game& game = session.game;
    game.liveOperator().bits = 99999;
    game.buyRigUpgrade(kRigRowMergeHub);
    if (session.on("recipes"))
        for (int i = 0; i < kMergeRecipeCount; ++i) game.grantRecipe(i);
    if (session.on("stock")) {
        game.inventory().add("null_noodles", 4);
        game.inventory().add("pwnzu_sauce", 4);
    }
}

// The VAULT, with every container tier deliberately added in the WRONG order: the list's
// own sort is what should land Epic on top, under the Decryptogram ticket.
void stockVault(Session& session) {
    Game& game = session.game;
    game.inventory().add("sealed_cache_common", 3);
    game.inventory().add("decryptogram", 2);
    game.inventory().add("sealed_cache_epic", 1);
    game.inventory().add("sealed_cache_uncommon", 2);
    game.inventory().add("commend_cache", 1);
    game.inventory().add("sealed_cache_rare", 2);
    if (session.on("bulk")) {
        game.liveOperator().bits = 999999;
        game.buyRigUpgrade(kRigRowBulkOpen);
    }
}
// "bulk" holds B on the Epic row (the ticket above it has no bulk gesture), landing on the
// BULK reveal. B stays down: its release edge would dismiss it.
void holdBulkOpen(Session& session) {
    if (!session.on("bulk")) return;
    session.tap(Button::A);
    session.press(Button::B);
    session.run(1, kBulkOpenHoldMs + kHeartbeatMs);
}

// CREW: known networks (ledger history) plus a live scan sighting, so the home-network
// picker shows both halves of its merged list. "joined" enlists first (the allegiance
// card's filled state).
void seedCrew(Session& session) {
    Game& game = session.game;
    game.airwaves().rememberNetwork(kHomeRouter, "HOME_ROUTER", 12);
    game.airwaves().rememberNetwork(0x0066778899AAull, "CAFE_GUEST", 3);
    const uint8_t heard[6] = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55};
    game.registerNetwork(heard, "HOME_ROUTER");    // history + in range now
    const uint8_t fresh[6] = {0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};
    game.registerNetwork(fresh, "NEW_NEIGHBOUR");  // live only, never walked
    game.setHomeNetwork(kHomeRouter, "HOME_ROUTER");
    if (session.on("joined")) game.joinCrew(0);
    if (session.on("unset")) game.setHomeNetwork(0, "");
}
// "netpick" opens the picker off the Hub's first row; "red"/"blue" are the two rows under
// it, each that side's roster, where "row:<n>" walks its cursor and "detail" opens a page.
void walkCrew(Session& session) {
    const bool red = session.on("red");
    if (session.on("netpick")) {
        session.press(Button::B);
    } else if (red || session.on("blue")) {
        session.tap(Button::A, red ? 1 : 2);
        session.press(Button::B);
        session.tap(Button::A, session.num("row:"));
        if (session.on("detail")) session.press(Button::B);
    }
}

// One slot of the face: the word that asks for it, what is staged while the face is at rest,
// and what is pressed once the slot is open. The first word that is on wins.
struct HackerSceneRow {
    const char* word;
    HackerSlotId slot;
    void (*before)(Session&);
    void (*after)(Session&);
};
constexpr HackerSceneRow kHackerScenes[] = {
    {"profile", HackerSlotId::Profile, nullptr, nullptr},
    {"duel", HackerSlotId::Link, meetPeers, nullptr},
    {"peers", HackerSlotId::Peers, meetPeers, nullptr},
    {"shop", HackerSlotId::Shop, buyForShop, workShop},
    {"merge", HackerSlotId::Merge, stockMerge, nullptr},
    {"vault", HackerSlotId::Vault, stockVault, holdBulkOpen},
    {"crew", HackerSlotId::Crew, seedCrew, walkCrew},
};

} // namespace

// The Hacker face at rest, or the slot a second word names.
void hackerScene(Session& session) {
    seedOperator(session);
    session.chord();
    for (const HackerSceneRow& row : kHackerScenes) {
        if (!session.on(row.word)) continue;
        if (row.before) row.before(session);
        session.enterHackerSlot(row.slot);
        if (row.after) row.after(session);
        return;
    }
}

} // namespace mal::dump
