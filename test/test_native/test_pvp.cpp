// test_pvp.cpp: native gates for 1v1 duels over LINK.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these. A save-vNN gate sits with the
// feature whose field it migrates, not in a migrations pile of its own.
#include "duel_pair.h"

#include "core/ui/duel_card.h"

// --- 1v1 duels over LINK (core/net/pvp_link.h, core/model/pvp_battle.h) -------

// Every frame type survives the wire, and a malformed one is rejected outright rather
// than half-parsed. The fighter spec is the interesting payload: it is what both
// devices rebuild their combatants from, so a field that doesn't survive encoding
// would desync a duel rather than merely look wrong.
void test_pvp_frame_round_trip() {
    PvpFighter f;
    std::strncpy(f.tag, "NETRUNNER_99", sizeof(f.tag) - 1);
    std::strncpy(f.creatureId, "paypup", sizeof(f.creatureId) - 1);
    std::strncpy(f.moveIds[0], "packet_storm", kPvpIdCap - 1);
    std::strncpy(f.moveIds[1], "checksum_guard", kPvpIdCap - 1);
    std::strncpy(f.modIds[0], "firewall_patch", kPvpIdCap - 1);
    f.level = 300;                                    // past a byte, to catch a narrow field
    f.statPoints[0] = 4; f.statPoints[3] = 9;

    uint8_t buf[kPvpFrameCap];
    PvpFrame out;

    CHECK(encodePvpInvite(0xDEADBEEF, f, 0, {}, buf, sizeof(buf)) == kPvpInviteSize);
    CHECK(decodePvpFrame(buf, kPvpInviteSize, &out));
    CHECK(out.type == PvpFrameType::Invite);
    CHECK(out.session == 0xDEADBEEF);
    CHECK(out.rules == kPvpRulesVersion);
    CHECK(std::strcmp(out.fighter.tag, "NETRUNNER_99") == 0);
    CHECK(std::strcmp(out.fighter.creatureId, "paypup") == 0);
    CHECK(std::strcmp(out.fighter.moveIds[1], "checksum_guard") == 0);
    CHECK(std::strcmp(out.fighter.modIds[0], "firewall_patch") == 0);
    CHECK(out.fighter.moveIds[2][0] == '\0');         // an empty slot stays empty
    CHECK(out.fighter.level == 300);
    CHECK(out.fighter.statPoints[0] == 4 && out.fighter.statPoints[3] == 9);

    CHECK(encodePvpAccept(7, f, 0, buf, sizeof(buf)) == kPvpAcceptSize);
    CHECK(decodePvpFrame(buf, kPvpAcceptSize, &out) && out.type == PvpFrameType::Accept);

    CHECK(encodePvpDecline(7, PvpDeclineReason::Busy, buf, sizeof(buf)) == kPvpDeclineSize);
    CHECK(decodePvpFrame(buf, kPvpDeclineSize, &out));
    CHECK(out.type == PvpFrameType::Decline && out.reason == PvpDeclineReason::Busy);

    CHECK(encodePvpStart(7, 12345, 999, buf, sizeof(buf)) == kPvpStartSize);
    CHECK(decodePvpFrame(buf, kPvpStartSize, &out));
    CHECK(out.type == PvpFrameType::Start && out.coin == 12345 && out.commit == 999);

    CHECK(encodePvpBye(7, buf, sizeof(buf)) == kPvpByeSize);
    CHECK(decodePvpFrame(buf, kPvpByeSize, &out) && out.type == PvpFrameType::Bye);

    // Malformed: wrong length for the declared type, a corrupted magic, and a
    // protocol version this build can't lay out.
    CHECK(encodePvpStart(7, 1, 2, buf, sizeof(buf)) == kPvpStartSize);
    CHECK(!decodePvpFrame(buf, kPvpStartSize - 1, &out));
    CHECK(!decodePvpFrame(buf, kPvpStartSize + 1, &out));
    CHECK(!decodePvpFrame(nullptr, kPvpStartSize, &out));
    uint8_t bad[kPvpFrameCap];
    std::memcpy(bad, buf, kPvpStartSize);
    bad[0] = 'X';
    CHECK(!decodePvpFrame(bad, kPvpStartSize, &out));
    std::memcpy(bad, buf, kPvpStartSize);
    bad[4] = kPvpProtoVersion + 1;
    CHECK(!decodePvpFrame(bad, kPvpStartSize, &out));
    std::memcpy(bad, buf, kPvpStartSize);
    bad[5] = 99;                                      // unknown frame type
    CHECK(!decodePvpFrame(bad, kPvpStartSize, &out));

    // A HELLO beacon must never be mistaken for a duel frame, or the reverse: they
    // share one receive path on the device (platform/esp32/net_link.h).
    PeerHello hello;
    std::strncpy(hello.tag, "SOMEONE", sizeof(hello.tag) - 1);
    uint8_t beacon[kPeerHelloSize];
    CHECK(encodePeerHello(hello, beacon, sizeof(beacon)) == kPeerHelloSize);
    CHECK(!decodePvpFrame(beacon, kPeerHelloSize, &out));
    PeerHello back;
    CHECK(encodePvpInvite(1, f, 0, {}, buf, sizeof(buf)) == kPvpInviteSize);
    CHECK(!decodePeerHello(buf, kPvpInviteSize, &back));
}

// Both devices must independently reach the SAME answer about who hosts, from
// information they both already have. Lower MAC wins, and it is a total order: no
// tie is possible because two devices cannot share a MAC.
void test_pvp_host_election_agrees_on_both_sides() {
    const uint8_t lowMac[6] = {0x02, 0, 0, 0, 0, 0x01};
    const uint8_t highMac[6] = {0x02, 0, 0, 0, 0, 0x02};
    const uint64_t low = packPeerKey(lowMac);
    const uint64_t high = packPeerKey(highMac);
    CHECK(low < high);
    CHECK(pvpHostIsLocal(low, high));           // the low device says "I host"
    CHECK(!pvpHostIsLocal(high, low));          // ...and the high device agrees

    // A packed key round-trips back to the same six bytes, which is what lets a screen
    // turn a selected roster row into an address to send to.
    uint8_t back[6] = {0};
    unpackPeerKey(high, back);
    CHECK(std::memcmp(back, highMac, 6) == 0);
}

// START's commit hash is the divergence guard: it must change if ANY of the three
// things it covers changes, so a guest that would have played a different fight
// refuses instead of playing it.
void test_pvp_commit_hash_catches_divergence() {
    PvpFighter a, b;
    std::strncpy(a.creatureId, "paypup", sizeof(a.creatureId) - 1);
    std::strncpy(b.creatureId, "pingcub", sizeof(b.creatureId) - 1);

    const uint32_t base = pvpCommitHash(42, a, b);
    CHECK(pvpCommitHash(42, a, b) == base);          // stable
    CHECK(pvpCommitHash(43, a, b) != base);          // a different seed
    CHECK(pvpCommitHash(42, b, a) != base);          // ...or the fighters seated swapped

    using Change = void (*)(PvpFighter&);
    const Change changes[] = {
        [](PvpFighter& f) { f.tag[0] = 'X'; },
        [](PvpFighter& f) { f.creatureId[0] = 'X'; },
        [](PvpFighter& f) { f.moveIds[kMaxMoveSlots - 1][0] = 'X'; },
        [](PvpFighter& f) { f.modIds[kModSlots - 1][0] = 'X'; },
        [](PvpFighter& f) { ++f.level; },
        [](PvpFighter& f) { ++f.statPoints[0]; },
        [](PvpFighter& f) { ++f.statPoints[3]; },
    };
    for (const Change change : changes) {
        PvpFighter other = a;
        change(other);
        CHECK(pvpCommitHash(42, other, b) != base);
        other = b;
        change(other);
        CHECK(pvpCommitHash(42, a, other) != base);
    }
}

// A frame that does not fit is not sent short: nothing is written, and the size says so.
void test_pvp_frames_refuse_a_short_buffer() {
    using Encode = size_t (*)(uint8_t*, size_t);
    const Encode encoders[] = {
        [](uint8_t* o, size_t n) { return encodePvpInvite(7, PvpFighter{}, 1, {}, o, n); },
        [](uint8_t* o, size_t n) { return encodePvpAccept(7, PvpFighter{}, 1, o, n); },
        [](uint8_t* o, size_t n) { return encodePvpDecline(7, PvpDeclineReason::Busy, o, n); },
        [](uint8_t* o, size_t n) { return encodePvpStart(7, 1, 2, o, n); },
        [](uint8_t* o, size_t n) { return encodePvpStarted(7, o, n); },
        [](uint8_t* o, size_t n) { return encodePvpBye(7, o, n); },
    };
    for (const Encode encode : encoders) {
        uint8_t buf[kPvpFrameCap];
        const size_t size = encode(buf, sizeof(buf));
        CHECK(size > 0 && encode(buf, size) == size);
        uint8_t untouched[kPvpFrameCap] = {};
        CHECK(encode(untouched, size - 1) == 0 && untouched[0] == 0);
    }
}

// The lower level is made up in stat points, the same ones on both devices whichever way
// round they hold the pair, and what either pet brought is left alone.
void test_pvp_levels_the_lower_fighter() {
    PvpFighter lo, hi;
    lo.level = 4;
    lo.statPoints[0] = 4;
    hi.level = 30;
    hi.statPoints[3] = 33;                           // 30 earned and 3 an Epic dish gave
    PvpFighter lo2 = lo, hi2 = hi;
    const PvpFighter before = hi;
    levelPvpFighters(lo, hi, 99);
    levelPvpFighters(hi2, lo2, 99);
    CHECK(lo.level == 30 && lo2.level == 30);
    int points = 0;
    for (int i = 0; i < 4; ++i) {
        points += lo.statPoints[i];
        CHECK(lo.statPoints[i] == lo2.statPoints[i]);
        CHECK(hi.statPoints[i] == before.statPoints[i] && hi2.statPoints[i] == before.statPoints[i]);
    }
    CHECK(points == 30 && lo.statPoints[0] >= 4);

    PvpFighter forged;                               // the largest level the wire can carry
    forged.level = 0xFFFF;
    levelPvpFighters(lo, forged, 1);
    CHECK(lo.level == 0xFFFF && lo.statPoints[1] == 255);
}

// ...and the fight itself is held to it: both sides open at the higher level, with the points it
// brought, and the screen reads both.
void test_pvp_a_duel_is_fought_level() {
    const ContentRegistry reg = ContentRegistry::embedded();
    PvpFighter lo, hi;
    std::strcpy(lo.creatureId, "paypup");
    hi = lo;
    lo.level = 1;
    hi.level = 40;
    Combat c, alone;
    beginPvpBattle(c, reg, lo, hi, 7);
    beginPvpBattle(alone, reg, lo, lo, 7);
    CHECK(c.player().hasLevel && c.player().level == 40);
    CHECK(c.enemy().hasLevel && c.enemy().level == 40);
    CHECK(alone.player().level == 1);
    CHECK(c.player().maxHealth > alone.player().maxHealth);
}

// An egg is beaten before a blow lands, whichever seat it takes and however strong its line
// has made it, and two of them draw. Both devices read that off the specs alone.
void test_pvp_an_egg_loses_without_a_blow() {
    const ContentRegistry reg = ContentRegistry::embedded();
    PvpFighter pet, egg;
    std::strncpy(pet.creatureId, "paypup", sizeof(pet.creatureId) - 1);
    std::strncpy(egg.creatureId, "cryptoshell", sizeof(egg.creatureId) - 1);
    for (uint8_t& p : egg.statPoints) p = 255;
    egg.level = 60;
    for (uint32_t seed = 1; seed <= 8; ++seed) {
        CHECK(pvpOutcome(reg, pet, egg, seed) == Combat::Outcome::Win);
        CHECK(pvpOutcome(reg, egg, pet, seed) == Combat::Outcome::Lose);
        CHECK(pvpOutcome(reg, egg, egg, seed) == Combat::Outcome::Draw);
    }
    Combat c;
    beginPvpBattle(c, reg, egg, pet, 5);
    CHECK(c.player().health == 0 && c.enemy().health == c.enemy().maxHealth);
    CHECK(!c.step() && c.strikeCount() == 0);
    beginPvpBattle(c, reg, pet, egg, 5);
    CHECK(c.enemy().health == 0 && c.player().health == c.player().maxHealth);
}

// The heart of the feature: two devices, no turn-by-turn traffic, one fight. Feeding
// the same two specs and the same seed to two independent Combats must produce the
// same fight hit for hit: that is the entire reason a duel can play out on both
// screens at once without broadcasting anything.
void test_pvp_same_seed_plays_the_same_fight() {
    ContentRegistry reg;
    reg.addSource(embeddedContent());
    reg.setAssets(embeddedAssets());

    PvpFighter host, guest;
    std::strncpy(host.creatureId, "paypup", sizeof(host.creatureId) - 1);
    std::strncpy(host.moveIds[0], "packet_storm", kPvpIdCap - 1);
    host.statPoints[0] = 3;
    std::strncpy(guest.creatureId, "pingcub", sizeof(guest.creatureId) - 1);
    std::strncpy(guest.moveIds[0], "checksum_guard", kPvpIdCap - 1);
    guest.statPoints[3] = 5;
    CHECK(canBuildPvpCombatant(reg, host) && canBuildPvpCombatant(reg, guest));

    Combat left, right;
    beginPvpBattle(left, reg, host, guest, 0xC0FFEE);
    beginPvpBattle(right, reg, host, guest, 0xC0FFEE);

    // Different fighters, so a seating mistake would show up as a mismatch below
    // rather than hiding behind a mirror match.
    CHECK(std::strcmp(left.player().name, right.player().name) == 0);
    CHECK(std::strcmp(left.player().name, left.enemy().name) != 0);

    int steps = 0;
    while (left.outcome() == Combat::Outcome::Ongoing && steps < 500) {
        CHECK(left.step() == right.step());
        CHECK(left.player().health == right.player().health);
        CHECK(left.enemy().health == right.enemy().health);
        CHECK(left.playerTurnNext() == right.playerTurnNext());
        ++steps;
    }
    CHECK(steps > 0 && steps < 500);                 // it actually resolved
    CHECK(left.outcome() == right.outcome());
    CHECK(left.outcome() != Combat::Outcome::Ongoing);

    // A different seed is a different fight, otherwise the agreement above would be
    // proving nothing about the seed at all.
    Combat other;
    beginPvpBattle(other, reg, host, guest, 0xBADBAD);
    int otherSteps = 0;
    while (other.outcome() == Combat::Outcome::Ongoing && otherSteps < 500) {
        other.step();
        ++otherSteps;
    }
    CHECK(otherSteps != steps || other.outcome() != left.outcome());
}

// Seating is fixed to HOST-as-player_ precisely because Combat is not symmetric:
// swapping the two arguments produces a different fight, so both devices agreeing on
// the order is load-bearing, not cosmetic.
void test_pvp_seating_order_is_load_bearing() {
    ContentRegistry reg;
    reg.addSource(embeddedContent());
    reg.setAssets(embeddedAssets());

    PvpFighter a, b;
    std::strncpy(a.creatureId, "paypup", sizeof(a.creatureId) - 1);
    std::strncpy(b.creatureId, "pingcub", sizeof(b.creatureId) - 1);

    Combat forward, swapped;
    beginPvpBattle(forward, reg, a, b, 99);
    beginPvpBattle(swapped, reg, b, a, 99);
    CHECK(std::strcmp(forward.player().name, swapped.enemy().name) == 0);
    CHECK(std::strcmp(forward.enemy().name, swapped.player().name) == 0);

    // No Exploit is offered on either side: the A+C picker pauses the fight for a
    // human, and there is no way to pause the other device's copy of it.
    CHECK(forward.exploitsTotal() == 0 && !forward.exploitReady());
    // And no stakes: a loss must not reach Fragmentation.
    CHECK(forward.stakes() == Combat::Stakes::Safe);
}

// The whole handshake, end to end, between two engines: challenge, human consent,
// seed agreement, and then both devices playing the same fight to the same verdict.
// Stated from each operator's own point of view.
void test_pvp_two_devices_duel_end_to_end() {
    const uint8_t macA[6] = {0x02, 0, 0, 0, 0, 0x01};   // lower -> hosts
    const uint8_t macB[6] = {0x02, 0, 0, 0, 0, 0x02};

    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "pingcub"};
    a.setLocalRadioMac(macA);
    b.setLocalRadioMac(macB);
    uint32_t t = 0;
    a.tick(t += 1000);
    b.tick(t);

    // Both operators are on the LINK screen: that IS the consent to be challenged.
    enterHackerSlot(a, HackerSlotId::Link);
    enterHackerSlot(b, HackerSlotId::Link);
    CHECK(a.linkScreenOpen() && b.linkScreenOpen());
    // the screen arms the radio,
    CHECK(a.linkWanted() && a.settingsRecord().link == LinkMode::Off);
    CHECK(a.radioScreenOpen());                          // holds the panel awake,
    CHECK(!a.settingsRecord().netScan);                          // and never arms the audit scan

    hearBeacon(a, macB, "OPERATOR_B");
    hearBeacon(b, macA, "OPERATOR_A");

    // A challenges B.
    uint64_t keys[8];
    CHECK(liveKeys(a, keys, 8) == 1);
    CHECK(a.linkPlay().challenge(a, keys[0]));
    CHECK(a.linkPlay().phase() == PvpPhase::Inviting);
    CHECK(a.linkPlay().session()->host && !b.linkPlay().session());   // B has yet to hear

    CHECK(relayPvp(a, macA, b, macB) == 1);                   // the INVITE lands
    CHECK(b.linkPlay().phase() == PvpPhase::Invited);
    CHECK(std::strcmp(b.linkPlay().session()->peerTag, "NETRUNNER_99") == 0);

    // B's human accepts. B is the guest, so it sends its fighter and waits.
    b.linkPlay().accept(b);
    CHECK(b.linkPlay().phase() == PvpPhase::Arming);
    CHECK(relayPvp(b, macB, a, macA) >= 1);                   // the ACCEPT lands
    CHECK(a.linkPlay().phase() == PvpPhase::Arming);            // it knows the fight, and waits

    CHECK(relayPvp(a, macA, b, macB) >= 1);                   // the START lands
    CHECK(b.linkPlay().fighting());
    CHECK(b.nav() == Game::Nav::Combat);
    CHECK(relayPvp(b, macB, a, macA) == 1);                   // STARTED opens the other half
    CHECK(a.linkPlay().fighting() && a.nav() == Game::Nav::Combat);

    // Same two fighters, seated the same way round on both screens.
    CHECK(std::strcmp(a.combat().player().name, b.combat().player().name) == 0);
    CHECK(std::strcmp(a.combat().enemy().name, b.combat().enemy().name) == 0);
    CHECK(std::strcmp(a.combat().player().name, a.combat().enemy().name) != 0);

    // The card names the rival as its own device announced it.
    DuelCardSide local, rival;
    a.linkPlay().sides(a, &local, &rival);
    CHECK(std::strcmp(rival.crewName, "RIVALS") == 0 && rival.team == CrewTeam::Red);
    CHECK(local.sprite && rival.sprite && local.sprite != rival.sprite);

    // Both open on the versus card, and no blow lands under it. It ends by itself or on a
    // press, which does nothing else.
    const int opening = b.combat().enemy().health + b.combat().player().health;
    for (int i = 0; i < kDuelIntroSteps - 1; ++i) b.tick(t += kCombatAnimMs);
    CHECK(b.fight().introLeft > 0);
    CHECK(b.combat().enemy().health + b.combat().player().health == opening);
    b.tick(t += kCombatAnimMs);
    CHECK(b.fight().introLeft == 0);
    a.onButton(press(Button::A));
    CHECK(a.fight().introLeft == 0);
    CHECK(a.combat().enemy().health == b.combat().enemy().health);

    // Neither screen can pause or bail: A+C is inert and C does not flee.
    a.onButton({Button::A, true, true});
    CHECK(!a.combat().picker().isOpen());
    tapC(a);
    CHECK(a.combat().outcome() == Combat::Outcome::Ongoing);

    // Play both out. Each device is stepping its OWN copy; they must stay identical.
    int steps = 0;
    while (a.combat().outcome() == Combat::Outcome::Ongoing && steps < 500) {
        a.onButton(press(Button::A));
        b.onButton(press(Button::A));
        CHECK(a.combat().player().health == b.combat().player().health);
        CHECK(a.combat().enemy().health == b.combat().enemy().health);
        ++steps;
    }
    CHECK(steps < 500);
    CHECK(a.combat().outcome() == b.combat().outcome());

    const int bitsBefore = a.operatorRecord().bits;
    const int fragBefore = a.model().fragmentation();
    const int levelBefore = a.petRecord().level;

    a.onButton(press(Button::B));                       // dismiss the result
    b.onButton(press(Button::B));
    CHECK(a.linkPlay().phase() == PvpPhase::Result);
    CHECK(b.linkPlay().phase() == PvpPhase::Result);
    // Exactly one of them won, and each was told so from its own side.
    CHECK(a.linkPlay().session()->won != b.linkPlay().session()->won);

    // It goes in each log as that side saw it.
    CHECK(a.log().at(0).type != b.log().at(0).type);
    CHECK(a.log().at(0).type == (a.linkPlay().session()->won ? LogEventType::CombatWon
                                                             : LogEventType::CombatLost));

    // No stakes: nothing was earned, lost, or corrupted by fighting.
    CHECK(a.operatorRecord().bits == bitsBefore);
    CHECK(a.model().fragmentation() == fragBefore);
    CHECK(a.petRecord().level == levelBefore);

    // A verdict left on screen must not pin the radio awake, only a session that
    // still needs the air does that.
    CHECK(a.linkPlay().session() && !a.linkPlay().live());

    // The verdict's strip lands late, in the winner's colour or the loser's.
    Framebuffer fb(kActiveW, kActiveH);
    const auto strip = [&fb](Game& g) {
        g.render(fb);
        return fb.get(2, kActiveH / 2);
    };
    CHECK(strip(a) != palColor(Pal::CALM) && strip(a) != palColor(Pal::HOT));

    // The first key finishes the verdict card, the next clears it back to the challengeable
    // list; left alone the card finishes by itself.
    a.onButton(press(Button::A));
    CHECK(a.linkPlay().phase() == PvpPhase::Result);
    CHECK(strip(a) == palColor(a.linkPlay().session()->won ? Pal::CALM : Pal::HOT));
    a.onButton(press(Button::A));
    b.tick(t += kDuelVerdictSteps * kCombatAnimMs);
    CHECK(b.linkPlay().session()->verdictStep == kDuelVerdictSteps);
    CHECK(a.linkPlay().phase() == PvpPhase::Idle);
    CHECK(a.linkScreenOpen());
}

// Both devices run one fight with the host in the first seat, and each shows its own pet as YOU
// and the other as the RIVAL, with no way to run.
void test_pvp_each_device_shows_its_own_pet_as_you() {
    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "pingcub"};
    a.livePet().level = 7;
    a.setLocalRadioMac(kMacA);
    b.setLocalRadioMac(kMacB);
    uint32_t t = 1000;
    a.tick(t);
    b.tick(t);
    enterHackerSlot(a, HackerSlotId::Link);
    enterHackerSlot(b, HackerSlotId::Link);
    hearBeacon(a, kMacB, "OPERATOR_B");
    hearBeacon(b, kMacA, "OPERATOR_A");
    uint64_t key = 0;
    CHECK(liveKeys(a, &key, 1) == 1 && a.linkPlay().challenge(a, key));
    relayPvp(a, kMacA, b, kMacB);
    b.linkPlay().accept(b);
    relayPvp(b, kMacB, a, kMacA);
    relayPvp(a, kMacA, b, kMacB);
    relayPvp(b, kMacB, a, kMacA);
    CHECK(a.linkPlay().fighting() && b.linkPlay().fighting());
    CHECK(!a.linkPlay().localIsEnemySide() && b.linkPlay().localIsEnemySide());

    // First the card, which says who and at what level, on both.
    for (int i = 0; i < kDuelIntroSteps - 1; ++i) {
        a.tick(t += kCombatAnimMs);
        b.tick(t);
    }
    for (Game* g : {&a, &b}) {
        CHECK(g->fight().introLeft > 0);
        DuelIntroView v;
        g->linkPlay().sides(*g, &v.local, &v.rival);
        v.level = std::max(a.petRecord().level, b.petRecord().level);
        v.step = kDuelIntroSteps - g->fight().introLeft;
        v.beat = static_cast<const ScreenHost&>(*g).screenBeat();
        Framebuffer wanted(kActiveW, kActiveH);
        drawDuelIntro(wanted, v);
        const Framebuffer card = rendered(*g);
        CHECK(std::memcmp(card.data(), wanted.data(),
                          kActiveW * kActiveH * sizeof(Rgb565)) == 0);
        CHECK(finds(card, fmt("LV %d", v.level).c_str(), palColor(Pal::PAPER)));
        CHECK(!finds(card, "FLAG", palColor(Pal::PAPER)));
    }

    for (Game* g : {&a, &b}) {
        g->onButton(press(Button::A));     // past the card
        g->onButton(press(Button::A));     // and one turn
        const Combat& c = g->combat();
        const bool mine = c.lastByPlayer() == (g == &a);
        const char* who = c.lastByPlayer() ? c.player().name : c.enemy().name;
        const Framebuffer fb = rendered(*g);
        CHECK(finds(fb, mine ? "YOU:" : fmt("%s:", who).c_str(), palColor(Pal::INK_DIM)));
        CHECK(finds(fb, "RIVAL", palColor(Pal::INK_DIM)));
        CHECK(hints(fb, "B STAT  A SKIP", Pal::INK));
    }
}

// A duel is the only fight whose opponent is a real species rather than a name-only
// malbeast/boss/dummy spec, so it is the only thing that can move a creature from
// "locked" to "seen". Both devices record the other's species, and neither records
// its own: you raised that one.
void test_pvp_duel_marks_the_opponent_species_seen() {
    const uint8_t macA[6] = {0x02, 0, 0, 0, 0, 0x01};
    const uint8_t macB[6] = {0x02, 0, 0, 0, 0, 0x02};

    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "pingcub"};
    a.setLocalRadioMac(macA);
    b.setLocalRadioMac(macB);
    uint32_t t = 0;
    a.tick(t += 1000);
    b.tick(t);
    enterHackerSlot(a, HackerSlotId::Link);
    enterHackerSlot(b, HackerSlotId::Link);
    hearBeacon(a, macB, "OPERATOR_B");
    hearBeacon(b, macA, "OPERATOR_A");

    CHECK(!facedInCombat(a, "pingcub") && !facedInCombat(b, "paypup"));

    uint64_t keys[8];
    CHECK(liveKeys(a, keys, 8) == 1);
    CHECK(a.linkPlay().challenge(a, keys[0]));
    CHECK(relayPvp(a, macA, b, macB) == 1);        // INVITE
    b.linkPlay().accept(b);
    CHECK(relayPvp(b, macB, a, macA) >= 1);        // ACCEPT
    CHECK(relayPvp(a, macA, b, macB) >= 1);        // START -> the guest starts
    CHECK(b.linkPlay().fighting());
    CHECK(relayPvp(b, macB, a, macA) == 1);        // STARTED -> the host starts
    CHECK(a.linkPlay().fighting());

    // Recorded at the START, before either fight resolves: facing the species is
    // the glimpse, not beating it.
    CHECK(facedInCombat(a, "pingcub"));
    CHECK(facedInCombat(b, "paypup"));
    CHECK(!facedInCombat(a, "paypup"));   // its own pet: raised, never "seen"
    CHECK(!facedInCombat(b, "pingcub"));
    CHECK(a.operatorRecord().shelves.creatureRaised("paypup") &&
          !a.operatorRecord().shelves.creatureRaised("pingcub"));

    // ...and that is exactly the tier the 'Pedia reports for it.
    const std::string json = buildPediaStateJson(a);
    CHECK(json.find("\"pingcub\":\"seen\"") != std::string::npos);
    CHECK(json.find("\"paypup\":\"hatched\"") != std::string::npos);
}

// A human takes SECONDS to press accept, and the challenger repeats its INVITE every
// kPvpRetryMs the whole time. So the target sees the same invite many times over while
// its own prompt is on screen, and must ignore those repeats: answering one with BUSY
// declines the very challenge it is displaying, and the challenger gives up before its
// opponent can possibly say yes.
//
// This is the case the end-to-end test missed by relaying each frame exactly once:
// on hardware it failed 100% of the time.
void test_pvp_invite_retries_do_not_decline_the_pending_challenge() {
    const uint8_t macA[6] = {0x02, 0, 0, 0, 0, 0x01};
    const uint8_t macB[6] = {0x02, 0, 0, 0, 0, 0x02};

    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "pingcub"};
    a.setLocalRadioMac(macA);
    b.setLocalRadioMac(macB);
    uint32_t t = 0;
    a.tick(t += 1000);
    b.tick(t);
    enterHackerSlot(a, HackerSlotId::Link);
    enterHackerSlot(b, HackerSlotId::Link);
    hearBeacon(a, macB, "OPERATOR_B");
    hearBeacon(b, macA, "OPERATOR_A");

    uint64_t keys[8];
    CHECK(liveKeys(a, keys, 8) == 1);
    CHECK(a.linkPlay().challenge(a, keys[0]));
    CHECK(relayPvp(a, macA, b, macB) == 1);
    CHECK(b.linkPlay().phase() == PvpPhase::Invited);

    // B's human dithers for several seconds while A keeps retrying. Every retry must
    // land on a still-Invited B and produce NOTHING back.
    for (int i = 0; i < 8; ++i) {
        a.tick(t += kPvpRetryMs);
        b.tick(t);
        relayPvp(a, macA, b, macB);
        CHECK(b.linkPlay().phase() == PvpPhase::Invited);   // prompt still up
        CHECK(relayPvp(b, macB, a, macA) == 0);                 // ...and B said nothing back
        CHECK(a.linkPlay().phase() == PvpPhase::Inviting);  // so A is still waiting
    }

    // Now the human finally accepts, and the duel proceeds normally.
    b.linkPlay().accept(b);
    relayPvp(b, macB, a, macA);
    relayPvp(a, macA, b, macB);
    relayPvp(b, macB, a, macA);
    CHECK(a.linkPlay().fighting() && b.linkPlay().fighting());
    CHECK(std::strcmp(a.combat().player().name, b.combat().player().name) == 0);

    // A genuinely DIFFERENT session from a device already in a duel still gets BUSY:
    // ignoring retries must not have made the busy answer unreachable.
    const uint8_t macC[6] = {0x02, 0, 0, 0, 0, 0x03};
    Game c{StartMode::Hatched, "paypup"};
    c.setLocalRadioMac(macC);
    c.tick(t += 1000);
    enterHackerSlot(c, HackerSlotId::Link);
    hearBeacon(c, macB, "OPERATOR_B");
    uint64_t ckeys[8];
    CHECK(liveKeys(c, ckeys, 8) == 1);
    CHECK(c.linkPlay().challenge(c, ckeys[0]));
    relayPvp(c, macC, b, macB);
    CHECK(relayPvp(b, macB, c, macC) >= 1);                     // B answered the newcomer
    CHECK(c.linkPlay().phase() == PvpPhase::Idle);
    CHECK(std::strcmp(c.linkPlay().status(), "OPERATOR BUSY") == 0);
    // ...without disturbing the duel
    CHECK(a.linkPlay().fighting() && b.linkPlay().fighting());
}

// A challenge is only ever considered by a human looking at the LINK screen. Anywhere
// else the device answers BUSY rather than interrupting someone who isn't looking for
// a fight, and the challenger is told which, so a refusal never reads as a hang.
void test_pvp_challenge_needs_a_human_on_the_link_screen() {
    const uint8_t macA[6] = {0x02, 0, 0, 0, 0, 0x01};
    const uint8_t macB[6] = {0x02, 0, 0, 0, 0, 0x02};

    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "paypup"};
    a.setLocalRadioMac(macA);
    b.setLocalRadioMac(macB);
    uint32_t t = 0;
    a.tick(t += 1000);
    b.tick(t);

    enterHackerSlot(a, HackerSlotId::Link);
    hearBeacon(a, macB, "OPERATOR_B");
    uint64_t keys[8];
    CHECK(liveKeys(a, keys, 8) == 1);
    CHECK(a.linkPlay().challenge(a, keys[0]));

    // B is sitting on its idle habitat, not the LINK screen.
    CHECK(!b.linkScreenOpen());
    relayPvp(a, macA, b, macB);
    CHECK(b.linkPlay().phase() == PvpPhase::Idle);        // never even prompted
    relayPvp(b, macB, a, macA);                                // ...but it did answer
    CHECK(a.linkPlay().phase() == PvpPhase::Idle);
    CHECK(std::strcmp(a.linkPlay().status(), "OPERATOR BUSY") == 0);

    // And a refusal by the human reads differently from being busy.
    enterHackerSlot(b, HackerSlotId::Link);
    CHECK(a.linkPlay().challenge(a, keys[0]));
    relayPvp(a, macA, b, macB);
    CHECK(b.linkPlay().phase() == PvpPhase::Invited);
    b.linkPlay().decline(b);
    CHECK(b.linkPlay().phase() == PvpPhase::Idle);
    relayPvp(b, macB, a, macA);
    CHECK(a.linkPlay().phase() == PvpPhase::Idle);
    CHECK(std::strcmp(a.linkPlay().status(), "DECLINED") == 0);
}

// LINK by its buttons alone. A never answers a challenge, C refuses one, and C takes back one
// already sent.
void test_link_screen_is_answered_on_purpose() {
    const uint8_t macA[6] = {0x02, 0, 0, 0, 0, 0x01};
    const uint8_t macB[6] = {0x02, 0, 0, 0, 0, 0x02};
    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "paypup"};
    a.setLocalRadioMac(macA);
    b.setLocalRadioMac(macB);
    a.tick(1000);
    b.tick(1000);
    enterHackerSlot(a, HackerSlotId::Link);
    enterHackerSlot(b, HackerSlotId::Link);
    CHECK(says(a, "NOBODY IN RANGE", Pal::INK_DIM) && says(a, "LISTENING...", Pal::INK_DIM));
    hearBeacon(a, macB, "OPERATOR_B");
    tapB(a);
    CHECK(says(a, "CHALLENGE SENT", Pal::INK) && says(a, "OPERATOR_B", Pal::ACCENT));
    relayPvp(a, macA, b, macB);
    CHECK(says(b, "CHALLENGES YOU", Pal::INK));
    CHECK(hints(b, "C REFUSE", Pal::INK_DIM) && says(b, "B FIGHT", Pal::ACCENT));
    tapA(b);
    CHECK(b.linkPlay().phase() == PvpPhase::Invited);
    tapC(b);
    CHECK(b.linkPlay().phase() == PvpPhase::Idle && b.linkScreenOpen());

    relayPvp(b, macB, a, macA);
    tapB(a);
    CHECK(a.linkPlay().phase() == PvpPhase::Inviting);
    tapC(a);
    CHECK(a.linkPlay().phase() == PvpPhase::Idle && a.linkScreenOpen());
}

// An unanswered challenge must not strand the screen: it times out, says so, and hands
// the radio back.
void test_pvp_unanswered_challenge_times_out() {
    const uint8_t macA[6] = {0x02, 0, 0, 0, 0, 0x01};
    const uint8_t macB[6] = {0x02, 0, 0, 0, 0, 0x02};
    Game a{StartMode::Hatched, "paypup"};
    a.setLocalRadioMac(macA);
    uint32_t t = 0;
    a.tick(t += 1000);
    enterHackerSlot(a, HackerSlotId::Link);
    hearBeacon(a, macB, "OPERATOR_B");

    uint64_t keys[8];
    CHECK(liveKeys(a, keys, 8) == 1);
    CHECK(a.linkPlay().challenge(a, keys[0]));
    CHECK(a.linkPlay().session() && a.linkWanted());

    a.tick(t += kPvpInviteTimeoutMs + 1);
    CHECK(a.linkPlay().phase() == PvpPhase::Idle);
    CHECK(std::strcmp(a.linkPlay().status(), "NO ANSWER") == 0);
}

// A challenge from a build with a creature this one lacks is turned down with that reason,
// not left ringing until it times out.
void test_pvp_unknown_creature_is_turned_down() {
    const uint8_t macA[6] = {0x02, 0, 0, 0, 0, 0x01};
    const uint8_t macB[6] = {0x02, 0, 0, 0, 0, 0x02};
    Game a{StartMode::Hatched, "paypup"};
    a.setLocalRadioMac(macA);
    a.tick(1000);
    enterHackerSlot(a, HackerSlotId::Link);
    PvpFighter f;
    CHECK(petFighter(a.petRecord(), a.operatorRecord().hackerTag, &f));
    std::strcpy(f.creatureId, "from_the_future");
    uint8_t buf[kPvpFrameCap];
    size_t n = encodePvpInvite(77, f, 1, {}, buf, sizeof(buf));
    a.linkPlay().onFrame(a, macB, buf, n);
    CHECK(a.linkPlay().phase() == PvpPhase::Idle);
    uint8_t mac[6];
    CHECK(a.linkPlay().takeOut(mac, buf, sizeof(buf), &n));
    PvpFrame reply;
    CHECK(decodePvpFrame(buf, n, &reply) && reply.type == PvpFrameType::Decline &&
          reply.reason == PvpDeclineReason::Mismatch);
}

// A session is a run: it opens with its first phase, a new phase restarts its clock, and
// once it ends nothing of it is left to read but the LINK screen's
// line saying why.
void test_pvp_session_opens_whole_and_is_gone_when_it_ends() {
    const uint8_t mac[6] = {0x02, 0, 0, 0, 0, 0x07};
    PvpSession s = PvpSession::opened(PvpPhase::Inviting, 9, {7, mac, ""}, true, 100);
    CHECK(s.phase == PvpPhase::Inviting && s.challenger && s.host && s.id == 9);
    CHECK(std::strcmp(s.peerTag, "UNKNOWN OP") == 0 && s.phaseStartMs == 100);
    s.enter(PvpPhase::Arming, 250);
    CHECK(s.phase == PvpPhase::Arming && s.phaseStartMs == 250);
    CHECK(!PvpSession::opened(PvpPhase::Invited, 9, {7, mac, "OP"}, false, 0).challenger);

    const uint8_t macA[6] = {0x02, 0, 0, 0, 0, 0x01};
    const uint8_t macB[6] = {0x02, 0, 0, 0, 0, 0x02};
    Game a{StartMode::Hatched, "paypup"};
    Game b{StartMode::Hatched, "paypup"};
    a.setLocalRadioMac(macA);
    b.setLocalRadioMac(macB);
    uint32_t t = 0;
    a.tick(t += 1000);
    b.tick(t);
    enterHackerSlot(a, HackerSlotId::Link);
    enterHackerSlot(b, HackerSlotId::Link);
    hearBeacon(a, macB, "OPERATOR_B");
    CHECK(!a.linkPlay().session());
    uint64_t keys[8];
    CHECK(liveKeys(a, keys, 8) == 1);
    CHECK(a.linkPlay().challenge(a, keys[0]));
    CHECK(a.linkPlay().session() && a.linkPlay().session()->host);
    relayPvp(a, macA, b, macB);
    b.linkPlay().decline(b);
    relayPvp(b, macB, a, macA);
    CHECK(!a.linkPlay().session());
    CHECK(std::strcmp(a.linkPlay().status(), "DECLINED") == 0);
}

// The bottom row owns the zoned Health gauge with its Critical pulse (the "my pet is
// in trouble" read), so each duellist must see their OWN pet there. The guest holds
// Combat's enemy_ slot, so its screen swaps the rows for display. Rendering one shared
// fight from both sides and diffing proves the swap is actually wired: without it the
// two screens would be pixel-identical and the guest would be watching its rival's
// health pulse at it.
void test_pvp_guest_sees_its_own_pet_on_the_bottom_gauge() {
    ContentRegistry reg;
    reg.addSource(embeddedContent());
    reg.setAssets(embeddedAssets());

    PvpFighter host, guest;
    std::strncpy(host.creatureId, "paypup", sizeof(host.creatureId) - 1);
    std::strncpy(guest.creatureId, "pingcub", sizeof(guest.creatureId) - 1);
    guest.statPoints[3] = 9;                 // a different max Health, so the gauges differ

    Combat c;
    beginPvpBattle(c, reg, host, guest, 0xC0FFEE);
    for (int i = 0; i < 3 && c.outcome() == Combat::Outcome::Ongoing; ++i) c.step();

    const SpriteData* ps = reg.sprite(c.player().spriteName);
    const SpriteData* es = reg.sprite(c.enemy().spriteName);

    CombatSides hostSides;                   // host: the ordinary reading
    hostSides.rivalLabel = "RIVAL";
    hostSides.localLabel = "YOU";
    CombatSides guestSides = hostSides;
    guestSides.localIsEnemySide = true;      // guest: roles swapped for display

    Framebuffer hostView(kActiveW, kActiveH), guestView(kActiveW, kActiveH);
    drawCombat(hostView, c, fightView(ps, es, hostSides));
    drawCombat(guestView, c, fightView(ps, es, guestSides));

    int diff = 0;
    for (int y = 0; y < kActiveH; ++y)
        for (int x = 0; x < kActiveW; ++x)
            if (hostView.get(x, y) != guestView.get(x, y)) ++diff;
    CHECK(diff > 0);                         // the two screens are NOT the same picture

    // ...and the difference survives grayscale, since it is geometry and digits rather
    // than hue: the release gate is that a colourless screenshot still tells you whose
    // pet is whose.
    int grayDiff = 0;
    for (int y = 0; y < kActiveH; ++y)
        for (int x = 0; x < kActiveW; ++x)
            if (luminance(hostView.get(x, y)) != luminance(guestView.get(x, y))) ++grayDiff;
    CHECK(grayDiff > 0);
}

// The local pet fights from the LEFT stage seat, its rival from the RIGHT: in every
// fight, PVE and duel alike. The seat follows the local/rival ROLE, not Combat's
// player_/enemy_ slot, so a duel guest (which holds enemy_) still finds its own pet on
// the left. Rendering with ONE sprite supplied at a time pins each seat to a role:
// whichever combatant is the local one lights the left box and leaves the right dark.
void test_combat_seats_local_pet_on_the_left() {
    // The band the two seats are bottom-anchored in, off the screen's own shelf rather
    // than written down: a seat is as tall as the tallest cell that can stand on it, and
    // a copied number here goes stale the moment the ground line moves. Nothing but the
    // sprites draws in it while a fight is Ongoing and neither side is winding up.
    constexpr int kBandY0 = kCombatSpriteShelf - kCombatMaxBodyH,
                  kBandY1 = kCombatSpriteShelf;

    ContentRegistry reg;
    reg.addSource(embeddedContent());
    reg.setAssets(embeddedAssets());

    PvpFighter host, guest;
    std::strncpy(host.creatureId, "paypup", sizeof(host.creatureId) - 1);
    std::strncpy(guest.creatureId, "pingcub", sizeof(guest.creatureId) - 1);

    Combat c;
    beginPvpBattle(c, reg, host, guest, 0xC0FFEE);   // left Ongoing: no result banner
    const SpriteData* ps = reg.sprite(c.player().spriteName);
    const SpriteData* es = reg.sprite(c.enemy().spriteName);

    auto seatOf = [&](const SpriteData* p, const SpriteData* e, bool localIsEnemySide) {
        CombatSides sides;
        sides.localIsEnemySide = localIsEnemySide;
        // The seats move with the two creatures' drawn widths, so the boxes to look in
        // come from the same seating the draw used rather than from copied numbers.
        const CombatStage st = combatStage(localIsEnemySide ? e : p,
                                           localIsEnemySide ? p : e);
        Framebuffer fb(kActiveW, kActiveH);
        drawCombat(fb, c, fightView(p, e, sides));
        const bool left = anyLitGray(fb, st.localX, kBandY0,
                                     st.localX + st.localW, kBandY1);
        const bool right = anyLitGray(fb, st.rivalX, kBandY0,
                                      st.rivalX + st.rivalW, kBandY1);
        CHECK(left != right);                        // exactly one seat is occupied
        return left;
    };

    CHECK(seatOf(ps, nullptr, false));               // PVE: the pet is Combat's player_
    CHECK(!seatOf(nullptr, es, false));              // PVE: the wild malbeast sits right
    CHECK(seatOf(nullptr, es, true));                // duel guest: enemy_ IS its own pet
    CHECK(!seatOf(ps, nullptr, true));               // ...so the host's pet is its rival
}

// Release gate: A STRUCK FIGHTER STAYS ON THE STAGE. The attacker's lunge steps its
// target away and a heavy hit's recoil shoves it further the same way, so both of the
// fight's motion cues push their target toward its OWN screen edge, and the pairings
// with the most body to move are exactly the ones seated hard against that edge. A flat
// shove walks a Daemon half out of frame on the beat the fight most wants it looked at;
// heldOnStage (ui/combat_stage.h) is what spends only the room a seat actually has.
//
// Swept over every pairing rather than sampled: the pairs that break it are the rare wide ones.
void test_combat_stage_holds_a_struck_fighter_on_canvas() {
    ContentRegistry reg = ContentRegistry::embedded();
    std::vector<const SpriteData*> sprites{nullptr};      // a fighter with no art too
    for (const CreatureDef* c : reg.allCreatures())
        if (const SpriteData* s = reg.creatureSprite(*c)) sprites.push_back(s);
    CHECK(sprites.size() > 8);                            // the sweep found a roster

    // The worst beat there is: lunging and being hit at once, which is what the motion
    // budget is sized to cover.
    const int m = kCombatMaxMotionPx;
    int full = 0;
    for (const SpriteData* l : sprites) {
        for (const SpriteData* r : sprites) {
            const CombatStage st = combatStage(l, r);
            const int lm = heldOnStage(-m, st.localX, st.localW, /*outward=*/-1);
            const int rm = heldOnStage(m, st.rivalX, st.rivalW, /*outward=*/+1);
            CHECK(st.localX + lm >= 0);
            CHECK(st.rivalX + st.rivalW + rm <= kActiveW);
            // Toward the lane nothing is held: the attacker's own half of the beat has
            // to move whatever its opponent can afford, or the widest fights go still.
            CHECK(heldOnStage(m, st.localX, st.localW, /*outward=*/-1) == m);
            CHECK(heldOnStage(-m, st.rivalX, st.rivalW, /*outward=*/+1) == -m);
            if (lm == -m && rm == m) ++full;
        }
    }
    // ...and the hold is a CEILING, not a brake. Most pairings leave room for the whole
    // travel, and a clamp that quietly took it from all of them would leave a fight that
    // never moves, which no gate above would notice.
    CHECK(full > 0);
}

// Release gate: the stage draws AUTHORED PIXELS. It is framed at 1/1 (CombatStage), so
// every creature lands on the panel as the exact pixels its sheet carries and its seat is
// its own content width: one panel pixel per authored pixel, no resampling anywhere.
//
// Swept over the roster rather than sampled, because the value of one scale is that it
// holds for ALL of them: it is what keeps a Daemon reading bigger than a Process in
// every fight instead of in the ones that happen to fit.
void test_combat_stage_draws_authored_pixels() {
    ContentRegistry reg = ContentRegistry::embedded();
    int checked = 0;
    for (const CreatureDef* c : reg.allCreatures()) {
        const SpriteData* s = reg.creatureSprite(*c);
        if (!s) continue;
        const CombatStage st = combatStage(s, s);
        CHECK(st.localW == spriteContentX1(*s) - spriteContentX0(*s));
        CHECK(st.rivalW == st.localW);
        ++checked;
    }
    CHECK(checked > 8);                                   // the sweep found a roster
}

// Release gate: A CREATURE'S DRAWN SIZE IS ITS OWN. The stage holds one scale, so how
// big a creature looks says what the creature IS and never who it happened to draw as an
// opponent, which is the property a camera that changed scale per pairing gave up, and
// gave up expensively: it drew a Daemon at 73px and a Process at 70.
//
// Stated as invariance rather than as "a Daemon is wider than a Process", which the art
// does not owe and does not keep: a thin Daemon (USBasilisk, Coaxeel) is narrower than a
// wide Process (Cuttlefork), and that is creature design rather than a layout fault.
// What the stage is answerable for is not moving either of them.
void test_combat_stage_size_is_intrinsic() {
    ContentRegistry reg = ContentRegistry::embedded();
    std::vector<const SpriteData*> sprites;
    for (const CreatureDef* c : reg.allCreatures())
        if (const SpriteData* s = reg.creatureSprite(*c)) sprites.push_back(s);
    CHECK(sprites.size() > 8);

    for (const SpriteData* s : sprites) {
        const int own = combatStage(s, s).localW;
        for (const SpriteData* other : sprites) {
            // ...in either seat, against every opponent the roster can field.
            CHECK(combatStage(s, other).localW == own);
            CHECK(combatStage(other, s).rivalW == own);
        }
    }
}

// Release gate: the strike mark answers WHO IS HITTING WHOM without colour. It lives in
// the lane for the swing window only, and it TRAVELS toward the fighter being hit, so
// the two directions are different pictures, and a single frozen frame still carries the
// answer through the mark's taper.
void test_combat_strike_mark_travels_toward_its_target() {
    ContentRegistry reg = ContentRegistry::embedded();
    const SpriteData* ps = reg.sprite("SPR_PET_PAYPUP");
    const SpriteData* es = reg.sprite("SPR_PET_PINGCUB");
    const CombatStage st = combatStage(ps, es);

    // The mark's centre of mass along the lane, in grayscale. Nothing else draws here
    // while a fight is Ongoing: the lane is the gap the seating reserved.
    auto laneCentroid = [&](const Framebuffer& fb, int& lit) {
        long sum = 0;
        lit = 0;
        for (int y = kCombatSpriteShelf - kCombatMaxBodyH; y < kCombatSpriteShelf; ++y)
            for (int x = st.laneX; x < st.laneX + st.laneW; ++x)
                if (luminance(fb.get(x, y)) > 0.12f) { sum += x; ++lit; }
        return lit ? static_cast<int>(sum / lit) : -1;
    };
    // Run a real fight forward until the wanted side lands a swing, then hold that turn
    // and step the render's own hit clock across the swing window.
    auto shotsFor = [&](bool byPlayer, int beat, Framebuffer& fb) {
        Combatant p = mkCombatant(reg, "P", 400, 20, {"quick_jab"});
        Combatant e = mkCombatant(reg, "E", 400, 1, {"quick_jab"});
        Combat c;
        c.begin(p, e, {Combat::Stakes::Safe, 7});
        for (int i = 0; i < 40; ++i) {
            c.step();
            if (c.lastWasStrike() && c.lastByPlayer() == byPlayer) break;
        }
        CHECK(c.lastWasStrike() && c.lastByPlayer() == byPlayer);
        CombatView v = fightView(ps, es);
        v.hitBeat = beat;
        drawCombat(fb, c, v);
    };

    int litFirst = 0, litLast = 0, litAfter = 0;
    Framebuffer byUsFirst(kActiveW, kActiveH), byUsLast(kActiveW, kActiveH);
    Framebuffer byThemFirst(kActiveW, kActiveH), byThemLast(kActiveW, kActiveH);
    Framebuffer settled(kActiveW, kActiveH);
    shotsFor(/*byPlayer=*/true, 0, byUsFirst);
    shotsFor(/*byPlayer=*/true, 3, byUsLast);
    shotsFor(/*byPlayer=*/false, 0, byThemFirst);
    shotsFor(/*byPlayer=*/false, 3, byThemLast);
    shotsFor(/*byPlayer=*/true, 12, settled);             // long past the swing window

    const int usFrom = laneCentroid(byUsFirst, litFirst);
    const int usTo = laneCentroid(byUsLast, litLast);
    CHECK(litFirst > 0 && litLast > 0);                   // the mark is drawn, in grayscale
    CHECK(usTo > usFrom);                                 // our swing travels rightward...

    const int themFrom = laneCentroid(byThemFirst, litFirst);
    const int themTo = laneCentroid(byThemLast, litLast);
    CHECK(litFirst > 0 && litLast > 0);
    CHECK(themTo < themFrom);                             // ...and theirs the other way

    laneCentroid(settled, litAfter);
    CHECK(litAfter == 0);                                 // and the lane clears afterwards
}

// Release gate: a wind-up must not read as a hit landing. The two cues are separated on
// three channels at once: the wind-up BUILDS where an impact DECAYS, it carries a
// countdown meter over the charging fighter's head that an impact has no equivalent of,
// and both survive grayscale, which is where a hue difference alone would not.
void test_combat_windup_reads_apart_from_impact() {
    ContentRegistry reg = ContentRegistry::embedded();
    const SpriteData* ps = reg.sprite("SPR_PET_PAYPUP");
    const SpriteData* es = reg.sprite("SPR_PET_PINGCUB");
    const CombatStage st = combatStage(ps, es);

    // Total grayscale brightness over one fighter's seat: the flash's own channel.
    auto seatGray = [&](const Framebuffer& fb, int x0, int w) {
        float sum = 0;
        for (int y = kCombatSpriteShelf - kCombatMaxBodyH; y < kCombatSpriteShelf; ++y)
            for (int x = std::max(0, x0); x < std::min(kActiveW, x0 + w); ++x)
                sum += luminance(fb.get(x, y));
        return sum;
    };
    // The charging pet is the one that CAN charge: a kit without a channelled move can
    // never wind up, which is what makes the impact frames a clean control.
    auto render = [&](bool channel, int animBeat, int hitBeat, Framebuffer& fb) {
        Combatant p = channel ? mkCombatant(reg, "P", 400, 20, {"runaway_fork"})
                              : mkCombatant(reg, "P", 400, 20, {"quick_jab"});
        Combatant e = mkCombatant(reg, "E", 400, 1, {"quick_jab"});
        Combat c;
        c.begin(p, e, {Combat::Stakes::Safe, 7});
        if (channel) {
            for (int i = 0; i < 40 && c.player().channelMoveIdx < 0; ++i) c.step();
            CHECK(c.player().channelMoveIdx >= 0);        // the pet really is charging
        } else {
            for (int i = 0; i < 40; ++i) {
                c.step();
                if (c.lastWasStrike() && !c.lastByPlayer()) break;
            }
            CHECK(c.lastWasStrike() && !c.lastByPlayer());  // the pet really was hit
        }
        CombatView v = fightView(ps, es);
        v.animBeat = animBeat;
        v.hitBeat = hitBeat;
        drawCombat(fb, c, v);
    };

    // The ramp DIRECTION, read off the pet's own seat across the cue's early frames.
    Framebuffer windEarly(kActiveW, kActiveH), windLate(kActiveW, kActiveH);
    render(/*channel=*/true, 0, -1, windEarly);
    render(/*channel=*/true, 6, -1, windLate);
    CHECK(seatGray(windLate, st.localX, st.localW) >
          seatGray(windEarly, st.localX, st.localW));     // a charge climbs

    Framebuffer hitEarly(kActiveW, kActiveH), hitLate(kActiveW, kActiveH);
    render(/*channel=*/false, 0, 0, hitEarly);
    render(/*channel=*/false, 0, 3, hitLate);
    // Widened by the motion budget, because the beat this flash is brightest is also the
    // beat the fighter is furthest from its seat: a window drawn tight to the seat
    // measures how far the creature has been shoved out of it, not how bright it is.
    CHECK(seatGray(hitEarly, st.localX - kCombatMaxMotionPx,
                   st.localW + 2 * kCombatMaxMotionPx) >
          seatGray(hitLate, st.localX - kCombatMaxMotionPx,
                   st.localW + 2 * kCombatMaxMotionPx));  // an impact fades

    // The countdown meter: over the charging fighter's head, and over nobody else's.
    // It is the countable channel, and the one that holds when the flash is at its dimmest.
    Framebuffer none(kActiveW, kActiveH);
    render(/*channel=*/false, 0, -1, none);
    const int markX0 = std::max(0, st.localX), markW = st.localW;
    // The meter rides ITS OWNER'S head, so the band is the strip just above this pet's
    // own drawn height, not above the tallest cell that could stand there, which for a
    // short creature is empty stage the meter never reaches.
    const int headY = kCombatSpriteShelf - ps->h;
    const int meterY0 = std::max(kHeaderRule + 8, headY - 20), meterY1 = headY;
    CHECK(anyLitGray(windEarly, markX0, meterY0, markX0 + markW, meterY1));
    CHECK(!anyLitGray(none, markX0, meterY0, markX0 + markW, meterY1));
}

// Release gate: the ransom pool (combatant.h ransomPool) must stay readable in grayscale.
// Both of its meanings ride on a non-colour channel (HOW MUCH is the green gauge's fill
// width, HOW LONG is the count of lit blips beside it), so throwing the hue away has to
// leave a bigger pool wider and a longer countdown brighter.
void test_combat_ransom_pool_grayscale() {
    ContentRegistry r = ContentRegistry::embedded();

    // The pool row sits directly above the local Health gauge (combat_screen.cpp): the
    // gauge spans phX..phX+phW at phY-7, the kRansomHoldTurns blips the strip to its right.
    const int phX = kCombatGaugeX, phW = kCombatGaugeW;
    const int rowY = kCombatLocalGaugeY - 7, rowH = 5;
    const int blipX = phX + phW + 6, blipW = kRansomHoldTurns * 7;
    // Summed LUMINANCE, not a lit-pixel count: the blips code their state as calm-green
    // (0.67) against ink-dim (0.47), both of which read as "lit". Brightness is the
    // channel that separates them once the hue is gone.
    auto grayIn = [&](const Framebuffer& fb, int x0, int w) {
        float sum = 0;
        for (int y = rowY; y < rowY + rowH; ++y)
            for (int x = x0; x < x0 + w; ++x) sum += luminance(fb.get(x, y));
        return sum;
    };
    auto renderPool = [&](int pool, int turnsLeft, Framebuffer& fb) {
        Combatant p = mkCombatant(r, "P", 100, 10, {"quick_jab"});
        p.ransomPool = pool;                             // begin() carries both through
        p.ransomTurnsLeft = turnsLeft;
        Combatant e = mkCombatant(r, "E", 100, 10, {"quick_jab"});
        Combat c; c.begin(p, e, {Combat::Stakes::Safe, 1});   // Ongoing: no result banner
        drawCombat(fb, c, fightView(nullptr, nullptr));
    };

    Framebuffer none(kActiveW, kActiveH), small(kActiveW, kActiveH), big(kActiveW, kActiveH);
    renderPool(0, 0, none);
    renderPool(4, 1, small);
    renderPool(400, kRansomHoldTurns, big);

    // Against bare paper (nothing drawn while there's no pool), each step up in pool size
    // and in turns owed has to be brighter than the last.
    CHECK(grayIn(small, phX, phW) > grayIn(none, phX, phW));
    CHECK(grayIn(big, phX, phW) > grayIn(small, phX, phW));         // fill width = how much
    CHECK(grayIn(small, blipX, blipW) > grayIn(none, blipX, blipW));
    CHECK(grayIn(big, blipX, blipW) > grayIn(small, blipX, blipW)); // lit blips = how long
}

// Release gate: a grayscale screenshot of LINK must stay fully readable. The verdict
// is the one status meaning on this screen, and it is carried by a WORD, so a win and
// a loss must differ in lit pixels with the hue thrown away.
void test_pvp_link_screen_verdict_grayscale() {
    const uint8_t macA[6] = {0x02, 0, 0, 0, 0, 0x01};
    const uint8_t macB[6] = {0x02, 0, 0, 0, 0, 0x02};

    auto renderVerdict = [&](bool asWinner, Framebuffer& fb) {
        Game a{StartMode::Hatched, "paypup"};
        Game b{StartMode::Hatched, "pingcub"};
        a.setLocalRadioMac(macA);
        b.setLocalRadioMac(macB);
        uint32_t t = 0;
        a.tick(t += 1000);
        b.tick(t);
        enterHackerSlot(a, HackerSlotId::Link);
        enterHackerSlot(b, HackerSlotId::Link);
        hearBeacon(a, macB, "OPERATOR_B");
        hearBeacon(b, macA, "OPERATOR_A");
        uint64_t keys[8];
        liveKeys(a, keys, 8);
        a.linkPlay().challenge(a, keys[0]);
        relayPvp(a, macA, b, macB);
        b.linkPlay().accept(b);
        relayPvp(b, macB, a, macA);
        relayPvp(a, macA, b, macB);
        relayPvp(b, macB, a, macA);
        int steps = 0;
        while (a.combat().outcome() == Combat::Outcome::Ongoing && steps++ < 500) {
            a.onButton(press(Button::A));
            b.onButton(press(Button::A));
        }
        a.onButton(press(Button::B));
        b.onButton(press(Button::B));
        // Whichever engine holds the outcome we were asked for renders the panel.
        Game& shown = a.linkPlay().session()->won == asWinner ? a : b;
        CHECK(shown.linkPlay().session()->won == asWinner);
        shown.render(fb);
    };

    Framebuffer won(kActiveW, kActiveH), lost(kActiveW, kActiveH);
    renderVerdict(true, won);
    renderVerdict(false, lost);

    // Desaturated, the two panels must still be distinguishable, if the only
    // difference were hue, these would match.
    int diff = 0;
    for (int y = 0; y < kActiveH; ++y)
        for (int x = 0; x < kActiveW; ++x)
            if (luminance(won.get(x, y)) != luminance(lost.get(x, y))) ++diff;
    CHECK(diff > 0);
}

// In a live fight, the A+C picker only offers the crew row while the player belongs
// to a crew, and committing it arms that crew's charges.
void test_crew_exploit_in_combat_picker() {
    Game g{StartMode::Hatched, "paypup"};
    g.startDummyFight(Combat::Stakes::Live);
    CHECK(g.nav() == Game::Nav::Combat);

    g.onButton({Button::A, true, true});           // A+C -> picker
    CHECK(g.combat().picker().isOpen() && g.combat().picker().bandRows(ExploitBand::Crew) == 0);
    tapC(g);                  // cancel -> no spend
    CHECK(g.combat().exploitReady());

    g.setHomeNetwork(0xAABBCCDDEEFFull, "HOME");
    CHECK(g.joinCrew(0));
    g.onButton({Button::A, true, true});
    CHECK(g.combat().picker().bandRows(ExploitBand::Crew) == 1);
    const int crewRow = g.combat().picker().bandFirst(ExploitBand::Crew);
    while (g.combat().picker().bandAt(g.combat().picker().bandPick()) != ExploitBand::Crew)
        g.onButton(press(Button::A));              // walk the bands to CREW
    g.onButton(press(Button::B));                  // open the band
    CHECK(g.combat().picker().cursor() == crewRow);
    g.onButton(press(Button::B));                  // fire it
    CHECK(g.combat().player().crewExploit.charges == kCrews[0].exploit.magnitude);
}

// v36: the crew id + home network round-trip, and an unknown crew id loads as
// unaffiliated.
void test_save_v36_crew_roundtrip() {
    SaveData a; std::strcpy(a.active.id, "paypup"); a.active.generation = 1;
    std::strcpy(a.op.crewId, "deniers_of_service");
    a.op.homeNetworkKey = 0x0123456789ABull;
    std::strcpy(a.op.homeNetworkName, "HOME_AP");
    SaveData out;
    CHECK(deserializeSave(serializeSave(a), out));
    CHECK(std::strcmp(out.op.crewId, "deniers_of_service") == 0);
    CHECK(out.op.homeNetworkKey == 0x0123456789ABull);
    CHECK(std::strcmp(out.op.homeNetworkName, "HOME_AP") == 0);

    MemSaveStore store; store.save(serializeSave(a));
    Game g(StartMode::Hatched, "paypup", &store);
    CHECK(g.operatorRecord().crewIndex == 0 && g.operatorRecord().hasHomeNetwork());
    CHECK(std::strcmp(g.operatorRecord().homeNetworkName, "HOME_AP") == 0);

    // A crew id no longer in the table loads as unaffiliated, never as whatever now
    // occupies that row.
    SaveData b = a; std::strcpy(b.op.crewId, "no_such_crew");
    MemSaveStore store2; store2.save(serializeSave(b));
    Game g2(StartMode::Hatched, "paypup", &store2);
    CHECK(g2.operatorRecord().crewIndex == -1 && g2.operatorRecord().hasHomeNetwork());
}

// buildPediaStateJson: pets{} distinguishes "seen" from "hatched"/"locked";
// malbeasts{} reflects defeated > seen > locked; achievements{} reflects the
// unlocked bits. Seeded via a v25 save load (applySave) rather than the runtime
// triggers, so this isolates the JSON-shape half from the trigger-wiring half
// (covered separately below).
void test_pedia_state_json_reveal_states() {
    SaveData a; std::strcpy(a.active.id, "pingcub"); a.active.generation = 1;
    a.op.seenCreatures.push_back(SaveId{"malbear"});   // glimpsed, not hatched
    a.op.malbeastSeen = {1 << 1};                       // Segfault Pup: seen only
    a.op.malbeastDefeated = {1 << 0};                   // GlitchHog: defeated
    MemSaveStore store; store.save(serializeSave(a));
    Game g(StartMode::Hatched, "paypup", &store);   // hatchedCreature ignored: store wins

    const std::string json = buildPediaStateJson(g);
    CHECK(json.find("\"pingcub\":\"hatched\"") != std::string::npos);
    CHECK(json.find("\"malbear\":\"seen\"") != std::string::npos);
    CHECK(json.find("\"glitchhog\":\"defeated\"") != std::string::npos);
    CHECK(json.find("\"segfault_pup\":\"seen\"") != std::string::npos);
    CHECK(json.find("\"cache_ghoul\":\"locked\"") != std::string::npos);
    CHECK(json.find("\"AIR_GAPPED\":\"incomplete\"") != std::string::npos);

    g.unlockAchievement(ach::kAirGapped);
    const std::string json2 = buildPediaStateJson(g);
    CHECK(json2.find("\"AIR_GAPPED\":\"complete\"") != std::string::npos);
    CHECK(json2.find("\"WORM_WHISPERER\":\"incomplete\"") != std::string::npos);
}

// The raised tally is what the 'Pedia reveals from, so a species stays revealed
// after the pet stops being it. Raise a line by real evolutions and every rung
// behind the live pet must still read "hatched": the possession-only test this
// replaced re-encrypted each one the moment its successor stamped over it.
void test_pedia_raised_tally_survives_evolution() {
    Game g{StartMode::Hatched, "pingcub"};
    CHECK(g.operatorRecord().shelves.creatureRaised("pingcub"));
    CHECK(g.operatorRecord().shelves.raisedCreatures.size() == 1);

    g.forceEvolution();                        // pingcub -> malbear
    uint32_t t = 0; advanceToReveal(g, t);
    g.onButton(press(Button::B));
    CHECK(g.pet() && std::strcmp(g.pet()->id, "malbear") == 0);
    CHECK(g.operatorRecord().shelves.creatureRaised("pingcub"));  // the species it evolved FROM
    CHECK(g.operatorRecord().shelves.creatureRaised("malbear"));
    CHECK(g.operatorRecord().shelves.raisedCreatures.size() == 2);

    g.model().setCareMistakes(0);
    g.forceEvolution();                        // malbear -> bruinforce
    t = 0; advanceToReveal(g, t);
    g.onButton(press(Button::B));
    CHECK(g.operatorRecord().shelves.raisedCreatures.size() == 3);

    const std::string json = buildPediaStateJson(g);
    CHECK(json.find("\"pingcub\":\"hatched\"") != std::string::npos);
    CHECK(json.find("\"malbear\":\"hatched\"") != std::string::npos);
    CHECK(json.find("\"bruinforce\":\"hatched\"") != std::string::npos);
    // The not-taken branch sibling was neither raised nor fought, so it stays locked:
    // walking a line reveals the rungs you walked, not the one you didn't.
    CHECK(!g.operatorRecord().shelves.creatureRaised("berserkernel"));
    CHECK(json.find("\"berserkernel\":\"locked\"") != std::string::npos);
}

// The splice table's own invariants, so save.h's rules are enforced rather than merely
// written down. A stale row here re-shifts a save that was already correct, which no
// other test would notice.
void test_ladder_inserts_table_invariants() {
    int n = 0;
    const LadderInsert* rows = ladderInserts(n);
    for (int i = 0; i < n; ++i) {
        // Retirement: a row whose blobs the codec no longer opens is dead weight, so
        // raising kOldestAcceptedVersion is what tells you to delete it.
        CHECK(rows[i].sinceVersion > kOldestAcceptedVersion);
        CHECK(rows[i].sinceVersion <= kSaveVersion);
        // A splice lands ON the ladder. Past its end it would be an append, which needs
        // no row at all, so such a row is a mistake, not a no-op.
        CHECK(rows[i].atIndex >= 0);
        CHECK(rows[i].atIndex < kExplSectors);
        // Oldest-first, which is what lets each atIndex read against the ladder its
        // predecessors built instead of being restated whenever a later splice lands.
        if (i > 0) CHECK(rows[i - 1].sinceVersion <= rows[i].sinceVersion);
    }
}

// What a splice row does to an old save: everything from the new rung on moves up one, the new
// rung is uncleared, and nothing below it changes.
void test_a_spliced_area_opens_a_blank_rung() {
    SaveData d;
    std::vector<uint8_t>* const fields[] = {&d.op.sectorCleared, &d.op.bossUnlocked,
                                            &d.op.subCleared, &d.op.subBossUnlocked};
    for (auto* f : fields) *f = {1, 2, 3};
    d.op.titlesUnlocked = 0b110;
    d.op.equippedTitle = 1;
    openLadderRung(d, 1);
    for (auto* f : fields) CHECK((*f == std::vector<uint8_t>{1, 0, 2, 3}));
    CHECK(d.op.titlesUnlocked == 0b1100u);
    CHECK(d.op.equippedTitle == 2);

    openLadderRung(d, 4);                             // just past what was recorded
    for (auto* f : fields) CHECK((*f == std::vector<uint8_t>{1, 0, 2, 3, 0}));
    openLadderRung(d, 9);                             // well past it: nothing to move
    for (auto* f : fields) CHECK(f->size() == 5);
    CHECK(d.op.titlesUnlocked == 0b1100u && d.op.equippedTitle == 2);

    d.op.equippedTitle = -1;                          // no Title worn
    openLadderRung(d, 0);
    CHECK(d.op.equippedTitle == -1 && d.op.titlesUnlocked == 0b11000u);

    // A blob opens the rungs it is older than and no other, oldest first: the second row's 2 is
    // counted on the ladder the first one built.
    const LadderInsert rows[] = {{1, 90}, {2, 95}};
    const auto opened = [&rows](uint16_t version) {
        SaveData old;
        old.op.sectorCleared = {1, 2, 3};
        applyLadderInserts(old, version, rows, 2);
        return old.op.sectorCleared;
    };
    CHECK((opened(89) == std::vector<uint8_t>{1, 0, 0, 2, 3}));
    CHECK((opened(90) == std::vector<uint8_t>{1, 2, 0, 3}));
    CHECK((opened(95) == std::vector<uint8_t>{1, 2, 3}));
}

// An area's sector glyph is found by its id alone, so an id with no drawing behind it shows
// an empty frame on the zone list with nothing else to say so.
void test_every_area_has_its_sector_glyph() {
    const ContentRegistry reg = ContentRegistry::embedded();
    for (int i = 0; i < kAreaCount; ++i) {
        const SpriteData* glyph = reg.derivedSprite("ICON_SECTOR_", area(i).id);
        if (!glyph) std::printf("  NO ICON_SECTOR_ GLYPH: %s\n", area(i).id);
        CHECK(glyph != nullptr);
    }
}

// The Stacker's rules (core/model/stacker.h), driven a press at a time. The model
// is deterministic on purpose (no RNG anywhere), which is what lets a run be replayed
// exactly here, and what makes the variant it backs a test of skill rather than luck.
namespace {
}  // namespace

// Two operators pressing CHALLENGE at each other at once have both said yes, so the duel
// starts with no further press. Whichever INVITE lands first, the host's session is the one
// that carries it.
void test_pvp_crossed_challenges_become_one_duel() {
    const uint8_t macA[6] = {0x02, 0, 0, 0, 0, 0x01};
    const uint8_t macB[6] = {0x02, 0, 0, 0, 0, 0x02};
    for (const bool aFirst : {true, false}) {
        Game a{StartMode::Hatched, "paypup"};
        Game b{StartMode::Hatched, "pingcub"};
        b.seedRng(0x5EED);                           // two devices never share a roll
        a.setLocalRadioMac(macA);
        b.setLocalRadioMac(macB);
        a.tick(1000);
        b.tick(1000);
        enterHackerSlot(a, HackerSlotId::Link);
        enterHackerSlot(b, HackerSlotId::Link);
        hearBeacon(a, macB, "OPERATOR_B");
        hearBeacon(b, macA, "OPERATOR_A");
        CHECK(a.linkPlay().challenge(a, packPeerKey(macB)));
        CHECK(b.linkPlay().challenge(b, packPeerKey(macA)));
        const uint32_t kept = a.linkPlay().session()->id;

        for (int i = 0; i < 4; ++i) {
            if (aFirst) relayPvp(a, macA, b, macB);
            relayPvp(b, macB, a, macA);
            if (!aFirst) relayPvp(a, macA, b, macB);
        }
        CHECK(a.linkPlay().fighting() && b.linkPlay().fighting());
        CHECK(a.linkPlay().session()->id == kept && b.linkPlay().session()->id == kept);
        CHECK(a.linkPlay().session()->challenger && !b.linkPlay().session()->challenger);
        CHECK(a.linkPlay().session()->seed == b.linkPlay().session()->seed);
    }
}

// --- Gate: no length a caller or the air can hand over reads or writes past a buffer ---
void test_pvp_lengths_never_overrun() {
    // The magic alone, and one byte short of a header, are not frames.
    uint8_t frame[kPvpFrameCap + 1] = {};
    CHECK(encodePvpBye(7, frame, sizeof(frame)) == kPvpByeSize);
    CHECK(isPvpFrame(frame, kPvpHeaderSize));
    CHECK(!isPvpFrame(frame, 4) && !isPvpFrame(frame, kPvpHeaderSize - 1));
    CHECK(!isPvpFrame(nullptr, kPvpHeaderSize));

    // The queue takes the largest frame there is, and nothing larger or empty.
    const uint8_t mac[6] = {1, 2, 3, 4, 5, 6};
    uint8_t gotMac[6] = {}, got[kPvpFrameCap] = {};
    size_t len = 0;
    PvpOutbox box;
    box.push(mac, frame, kPvpFrameCap + 1);
    box.push(mac, frame, 0);
    box.push(mac, nullptr, kPvpByeSize);
    box.push(nullptr, frame, kPvpByeSize);
    box.push(mac, frame, kPvpFrameCap);   // so the first one out
    CHECK(!box.take(gotMac, nullptr, sizeof(got), &len));
    CHECK(!box.take(gotMac, got, sizeof(got), nullptr));
    CHECK(box.take(gotMac, got, sizeof(got), &len) && len == kPvpFrameCap);
    CHECK(std::memcmp(gotMac, mac, 6) == 0 && std::memcmp(got, frame, kPvpFrameCap) == 0);
}
