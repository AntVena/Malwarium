// dump_frame.cpp: headless single-frame renderer for visual verification. Links only
// malcore (no SDL). Writes a binary PPM of the full 240 panel:
//   ./dump_frame [beats] [out.ppm] [flags...]
// flags: hungry · crit · stat · log · carousel · bottom · iconsonly · textonly
//        scene:<name> [floor:<row>] (a BACKDROP on its own, with no screen over it.
//             The names are core/render/scenes.h's, e.g. scene:pirate_bayou. `floor`
//             is the row the ground puts under it, which is the whole reason to look:
//             140 is where fighters stand and 184 where a resting pet does, and a
//             scene has to compose at both. Defaults to 184.)
//        items [picker [ingredients|keys|tools]] [row:<n>] [detail|feed] (row:<n> walks the list
//             cursor first, so a detail other than the first row is renderable)
//        feed:<item_id> (eat one named food through the real Use path and hold the
//             feeding modal: how to eyeball that its gauges follow that item's own
//             effects, e.g. feed:tortilla_chip, feed:null_noodles)
//        bonded (some fight Bond, so STAT's BOND page has a bar filling) ·
//        stat [bond|tiers|loadout|movedex|foods|buffs|species|log] [scroll:<n>] (STAT's pages;
//             "scroll:<n>" takes B n times, which walks the row window of the three pages
//             that flow prose: pair it with "fullkit" and a Daemon for the longest lists.
//             TIERS is the investment ladder, and the pet the preset levels has real
//             points in it, so the page shows held rungs and not just locked ones)
//        modspare (with mods: one spare any pet can fit, for the picker's swap readout)
//        fullkit (every unlocked move slot and every mod slot equipped)
//        spares (teach every move the pet's line can hold at its stage: a swap to show)
//        pantry (one of EVERY item in the bag. The whole icon set in a list, and the
//             deepest the combat picker's ITEMS band gets)
//        shop | modshop [full] (an area's two storefronts. The ITEM shop and the MOD
//             shop, one screen either way. "full" tops the mod pool up to
//             modStorageCap() first, which is the state the row's HAVE n/cap column and
//             the STORAGE FULL buy reason exist for)
//        story [area:<n>] [beat:<n>] [scroll:<n>] | story archive (a STORY chapter in the
//             reader, and the CHAPTERS list it lands in afterwards. "beat" is StoryBeat
//             order; 0 arrival, 1 gauntlet, 2 cleared, 3 departure; "scroll" takes B n
//             times, which is how to see a later window clear the countdown rule)
//        dying (5/5 errors: the habitat's FAILING countdown and its rescue line)
//        homeflag (the habitat's HOME NET FLAG alert)
//        versus [chase|caught] [apex] [verdict [win]] (a duel's opening card, or the
//             verdict it closes on)
//        tipcard (the one-time CARE card the first menu summon opens; pairs with crit)
//        nofood (empty the bag of anything edible; pairs with items, lockout, hungry)
//        maint [detail] [stacker [seed:<n>|slide|drop|stop ...]] [run [step:<n>]]
//             [fragger [fall:<n>|left|right|fire|crash ...]] [medium|hard] · lockout ·
//             evolve ("stacker"/"fragger" open whichever process plays that game, on
//             the dial setting named; each word after one acts on its board in order)
//             ("run" starts the focused process (QUICK defrag, or AV with row:1), and
//             "step:<n>" holds it n heartbeats in, to land on a frame of its disk map)
//        cryptogram [open:<n>] [take] [win|lose] (THE DECRYPTOGRAM's quote board, cashed
//             at the VAULT; "open:<n>" places n letters correctly so the frame shows a
//             part-solved quote, "take" leaves a letter in hand for the cell-cursor
//             control state, "win" plays it out to the attribution + prize and "lose"
//             misplaces one to hold the verdict)
//        intro (keep the one-time hatch briefing every egg-laying scene otherwise skips,
//             e.g. "hatch intro" for the first screen a fresh device shows)
//        decryption [rows|lost] (the Ransomware egg's DISK DECRYPTION board; "rows"
//             plays three attempts so the history and its corruption overlay are on
//             screen, "lost" plays all five and holds the verdict + revealed key)
//        arcade [solved] [clutch|worm|decryption|quote|chroma|fragger] [cabinet [hard]
//             [play [result]]]
//             (the GAMES list, one cabinet's page, its running board, and the payout;
//             "solved" banks the eight quote wins that reveal the DECRYPTOGRAM cabinet,
//             which "quote" then focuses)
//        clutch [aim] [round ...] | clutch win | clutch lose (the Phishing egg's Clutch
//        Pick; "aim" flips to the second half and "round" commits, interleaved to walk
//        any path: the run now resolves the instant the live egg leaves the surviving
//        span, so a "round" past that point CONTINUES the reveal instead of playing
//        another one; "win" plays it perfectly, "lose" aims wrong on purpose so it
//        resolves deterministically on round one)
//        isolation [steps:<n>] [crash] [bank] (the Worm egg's Isolation Protocol;
//             "steps:<n>" walks the worm n moves along the buffer's Hamiltonian cycle so
//             the frame shows a long coil mid-run, "crash" drives it into the wall to
//             hold the verdict, and "bank" takes the B off it to leave the Vermicell egg
//             at idle)
//        chroma [wear|half|spotted] [clean] [bank] (the Metamorphic egg's CHROMATOPHORE;
//             "wear" settles into the water for the hidden frame, "half" holds the
//             repaint mid-scatter, "spotted" wears the wrong skin into the sweep,
//             "clean" plays every round and holds the verdict, "bank" takes the B off
//             it to leave the Polystaria egg at idle)
//        ach | achburst | acheggline (the unlock announcement over the idle habitat:
//             one row by name, a collapsed burst, or the HELD new-egg-line plate that
//             waits for a button instead of timing out)
//        hatchreveal [frame:<n>] (the on-demand crack cinematic, held on frame n)
//        cfg updates [ready] [checking|nojoin|found|confirm [yes]|installing|failed|
//             flashqr] (the UPDATES screen; without "ready" it shows which setup step
//             is missing, and "flashqr" walks onto the last row and opens the USB
//             flasher's code)
//        theme:<name> (draw WHATEVER this frame is in another PAL_CORE set:
//             assets/PAL_CORE.json's `themes` block, e.g. theme:terminal. Not a screen
//             of its own: it composes with every flag here, which is the point, since
//             a theme is judged on the screens it has to carry and not on a swatch)
//        cfg [sysinfo|tag|titles|device|uimode|brightness|theme|background [earned [all]]|travel [sleeping]|
//             formatsd [yes|busy|done|failed|blocked]|radio [idle|all]|audit|
//             link|pediaap|qr|factory] (the settings tree; device/radio are the two
//             group screens ("device row:<n>" walks its cursor down), and radio is seeded with a live arbiter owner:
//             "idle" seeds nothing on air, "all" seeds every toggle on under a
//             running update job)
//        arch [stored] [rackfull] [daemons] [group:<n>] [row:<n>] [detail] [offer:<n>]
//             [confirm] (ARCH opens on its GROUP PICKER (NEW EGG · ACTIVE · one row per
//             creature family · SELL · RECORDS), so "group:<n>" is what opens a shelf
//             and "row:<n>" then walks it; rackfull buys slots
//             and fills them, so the list overflows kVisibleRows and scrolls;
//             row:<n> walks the cursor down it; daemons stocks the SELL counter, and
//             offer:<n> cycles a sale sheet to its nth offer. Pet:wire_heir makes the
//             second one a twin, so REIMAGE reads open)
//        train [slot:<n>] [trainpicker [focus]|movedetail] · combat [override [band:<n>]] [stats] [kit] (the raw dev hook;
//             stats opens the panel's STATE page, kit its second) ·
//        simbattle [fight [stats] [anim:<n>]] (the REAL entry. Buffs carried in from
//             outside, e.g. armbuffs simbattle fight stats. "anim:<n>" runs the fight n
//             combat beats further, so anim:0..N renders it frame by frame) · malbear
//        bruinforce (Good Daemon) · berserkernel (Bad Daemon) · csf (Critical Failure)
// expl [inside|bossready|endgame] (the nested area/sub-area ladder. One nav
//        LEVEL per frame: the top-level zone picker, "inside" for area 0's own block,
//        "bossready" for that block with its gauntlet unlocked, "rerun" for it already
//        beaten, "endgame" for the every-area-cleared picker) ·
//        explore [cachefind|refarm] [sector:<n>] (armed → the idle explore badge; "cachefind" states the
//             longest flavor line the walk composes, so the wrap under the BW readout is
//             visible; "refarm" arms an already-cleared sub-area, whose badge counts down
//             to the rung auto-progress steps to next; "sector:<n>" clears every area
//             below n and arms area n instead of 0, so a fight there stands on that
//             area's own backdrop: e.g. wildcombat sector:3; "sector:dive" arms the
//             DeepWeb Dive instead)
// dock [fight|deep|scout|brief] (ROCK THE DOCK's arena screen: the eight-operator
//        bracket; "fight" plays the operator's own first bout out so the frame shows a
//        settled round, "deep" plays the bracket as far forward as the pet can carry it
//        so the field has collapsed and the tree has narrowed, "scout" holds B into the
//        focused entrant's kit sheet, "brief" chords into the paged explainer)
// diveprep [standing] (DIVE PREP over a bag of dive items; "standing" with standing picks
//        and AUTO-REDIVE on, resting on DEVICE)
// explorectl [auto] (the A+C control overlay; "auto" arms AUTO-PROGRESS with the
//        second chord) · explore auto (the armed habitat with it running: the EXPL
//        globe spins, so pass a `beats` count to land on a frame) · encounter [sinkhole] ·
//        wildcombat (arm → Network Ping to a wild intro → live combat; sinkhole seeds
//        a Sinkhole Trap so the 3rd intro option shows) · walk (alias of explore)
// wifi [new|fond|hometurf] (arm → ping to the Wi-Fi network event: a bounded search,
//        auto-Sinkholes through any Wild encounters rolled along the way. The three
//        named forms seed the ledger so the discovery beat resolves that way, which is
//        what picks how far the pet eats the network glyph: pass a `beats` count to
//        land on a frame of the absorb; bare "wifi" is the empty-queue beat)
// shiboleet [hail|verdict [wrong]|refused|boon] [fight] [sigils:<n>] (the guardian
//        encounter's screens. Bare "shiboleet" is the RIDDLE drawn in the CANT; "hail" is
//        the beat before it and "verdict" the one after: what the guardian made of the
//        answer, with "wrong" picking a reply it will not take. "refused" and "boon"
//        search for the two bands that never ask anything at all (the refusal and the
//        quiet word), and land on the verdict each resolves onto ("boon" wants a high
//        `sigils:` to be reachable). "fight" carries on into the guardian's own COMBAT,
//        where its SWARM holds the rival seat.
//        `sigils` is how many letters the pet has learned to read, 0..26: at 0 the panel
//        is nonsense and at 26 it is plain English, with every stage between. `beats`
//        steps the swarm (on the FX clock on the meeting screens, on the stage's own
//        clock in a fight), and walks the riddle board's patience bar down)
// beats:<n> (any scene: override the positional beat count, for a scene whose subject has
//        to be animated into its shape before the frame is worth taking)
// rank (the Hacker Rank rank-up celebration on the idle badge: one network short of the
//        first rank, with the sighting that crosses it waiting on the walk)
//        postencounter (a wild fight ridden to its own auto-dismiss, landing the
//        frame on Nav::PostEncounter. The bandwidth/frag STATUS readout)
// outro [known] (a wild fight ridden to a WIN and held ON the combat screen, so the
//        frame lands inside the beaten rival's dissolve. Pass a `beats` count to walk
//        it. Bare "outro" shows whichever the pet's kit earns; "known" grants the
//        rival's moves first, which turns the absorb back into a shred)
// hacker [batt:<pct>] (A+C → the Hacker face home; "batt:<pct>" feeds a battery
//        reading in, which is the only way the face's glyph appears on the host.
//        There is no ADC here, and an absent reading deliberately draws nothing) ·
//        hacker profile [decorated] (the PROFILE
// viewer; "decorated" seeds the widest identity it can hold. The longest crew
// name, a Title equipped, and the rank that unlocks the longest rank title) · hacker shop [hub] [row:<n>] [buy] (the SHOP; "hub" buys the MERGE HUB
//        first, which is what reveals its two recipe rows, and row:<n> A-cycles
//        down the list to reach them) ·
// hacker merge [recipes] [stock] (the MERGE HUB craft list. The slot is itself a
//        SHOP purchase, so the scene buys it before entering) ·
// hacker vault [bulk] (the VAULT cash-in list, stocked with a Decryptogram ticket and
//        every container tier; "bulk" holds B on a cache row for the bulk-open reveal) ·
// cache [epic|rare|common] (one cache opened through the VAULT's reveal; the default
//        is an uncommon) ·
// hacker crew [joined] [unset] [netpick] [red|blue [row:<n>] [detail]] (the CREW
//        screen's four views: the Hub, the home-network picker, one side's roster,
//        and a crew's own page) ·
// hacker duel | hacker peers (LINK's list of challengeable operators, and PEERS', over the
//        same three seeded peers)
//
// This file reads the words and owns the table that picks a scene; the scenes themselves
// and the presets are in tools/dump/.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "core/render/canvas.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/panel.h"
#include "core/render/scenes.h"
#include "dump/presets.h"
#include "dump/scenes.h"

using namespace mal;
using namespace mal::dump;

namespace {

// The active canvas composed into the full panel and written out as binary PPM: the
// one exit both the screen path and the bare-backdrop path below take.
int writePanel(const Framebuffer& fb, const char* out, int beats) {
    std::vector<Rgb565> panel;
    composePanel(fb, panel);

    FILE* f = std::fopen(out, "wb");
    if (!f) { std::perror("fopen"); return 1; }
    std::fprintf(f, "P6\n%d %d\n255\n", kPanelW, kPanelH);
    for (Rgb565 c : panel) {
        unsigned char rgb[3] = {r8(c), g8(c), b8(c)};
        std::fwrite(rgb, 1, 3, f);
    }
    std::fclose(f);
    std::printf("wrote %s (beat %d)\n", out, beats);
    return 0;
}

// A backdrop on its own, with no screen composed over it. Nothing about a scene needs a
// Game, and the whole question a look at one answers (does it still read with its floor
// somewhere else) is a question about the ground it is handed.
int dumpBackdrop(const Words& words, const char* name, const char* out, int beats) {
    // Painted out of palColor and sceneTint like everything else, but with no unlock to
    // play through: nothing owns a backdrop, so the palette index is set directly.
    if (const char* theme = words.after("theme:")) setPalTheme(palThemeByName(theme));
    const SceneId id = sceneByName(name);
    if (id == SceneId::None) {
        std::fprintf(stderr, "no scene named '%s'\n", name);
        return 2;
    }
    Framebuffer fb(kActiveW, kActiveH);
    drawScene(fb, id, beats, sceneGround(words.number("floor:", kLivingBottom)));
    return writePanel(fb, out, beats);
}

// The creature the frame starts on. "pet:<id>" is any on the roster; "evolve" starts on the
// Boot-Sector CryptoShell, so the evolution boundary has a successor to reveal.
const char* startCreature(const Words& words) {
    if (const char* id = words.after("pet:")) return id;
    if (words.has("evolve")) return "cryptoshell";
    for (const char* id : {"malbear", "berserkernel", "bruinforce"})
        if (words.has(id)) return id;
    return "paypup";
}

// Which scene a word asks for. The first row whose word is on wins, and the order is what
// lets a scene's own words reuse another's name: "hacker shop" is the Hacker face's SHOP,
// "arcade clutch" a cabinet, "stat loadout" a page. A word ending in ':' carries a value.
struct SceneRow {
    const char* word;
    void (*draw)(Session&);
};
constexpr SceneRow kScenes[] = {
    {"feed:", feedScene},
    {"rollback", rollbackScene},
    {"repartition", repartitionScene},
    {"stat", statScene},
    {"cache", cacheScene},
    {"items", itemsScene},
    {"maint", maintScene},
    {"cfg", cfgScene},
    {"arch", archScene},
    {"mods", modsScene},
    {"arcade", arcadeScene},
    {"loadout", loadoutScene},
    {"train", trainScene},
    {"simbattle", simBattleScene},
    {"combat", combatScene},
    {"csf", csfScene},
    {"deepweb", deepWebScene},
    {"farm", farmScene},
    {"diveprep", divePrepScene},
    {"expl", explScene},
    {"story", storyScene},
    {"dock", dockScene},
    {"hacker", hackerScene},
    {"explorectl", exploreCtlScene},
    {"warp", warpScene},
    {"encounter", encounterScene},
    {"wildcombat", wildCombatScene},
    {"wifi", wifiScene},
    {"shiboleet", shiboleetScene},
    {"rank", rankScene},
    {"shop", shopScene},
    {"modshop", modShopScene},
    {"outro", outroScene},
    {"postencounter", postEncounterScene},
    {"explore", exploreScene},
    {"walk", exploreScene},
    {"bottom", bottomScene},
    {"carousel", carouselScene},
    {"cryptogram", cryptogramScene},
    {"decryption", decryptionScene},
    {"clutch", clutchScene},
    {"isolation", isolationScene},
    {"chroma", chromaScene},
    {"hatchreveal", hatchRevealScene},
    {"evolve", evolveScene},
    {"versus", versusScene},
};

bool asksFor(const Words& words, const char* word) {
    const size_t n = std::strlen(word);
    return word[n - 1] == ':' ? words.after(word) != nullptr : words.has(word);
}

}  // namespace

int main(int argc, char** argv) {
    const Words words(argc, argv);
    const char* out = (argc > 2) ? argv[2] : "frame.ppm";
    // A SCENE may name its own beat count, which the positional one cannot express: the
    // contact sheet runs every screen at the same beat (tools/screens.sh), and a scene
    // whose subject has to be animated INTO its shape (a guardian's swarm settling out
    // of the scatter it was reset from) is otherwise stuck being dumped mid-arrival.
    const int beats = words.number("beats:", (argc > 1) ? std::atoi(argv[1]) : 0);

    if (const char* name = words.after("scene:")) return dumpBackdrop(words, name, out, beats);

    // An already-hatched pet by default; "hatch" starts from an empty save instead.
    Game game{words.has("hatch") ? StartMode::FreshHatch : StartMode::Hatched,
              startCreature(words)};
    Session session{game, words, beats};
    dressDevice(session);
    game.tick(0);
    session.run(beats);
    // Navigation comes AFTER the beats, so the 5s auto-defocus timer (which keys off the
    // last tick) doesn't collapse the menu before the frame is drawn.
    dressPet(session);
    for (const SceneRow& row : kScenes) {
        if (!asksFor(words, row.word)) continue;
        row.draw(session);
        break;
    }

    Framebuffer fb(kActiveW, kActiveH);   // active canvas is the compositor
    game.render(fb);
    return writePanel(fb, out, beats);
}
