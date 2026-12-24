// test_render.cpp: native gates for the render pipeline and the resting habitat.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these. A save-vNN gate sits with the
// feature whose field it migrates, not in a migrations pile of its own.
#include "test_gates.h"

// --- Gate: PNG round-trips to RGB565 and blits pixel-correct ---------------
void test_sprite_roundtrip() {
    // Paypup decoded to the expected sheet geometry (672x192, four rows of 12 frames of 56).
    const SpriteData& pet = ASSET_SPR_PET_PAYPUP;
    CHECK(pet.sheetW == 672);
    CHECK(pet.h == 48);
    CHECK(pet.frameW == 56);
    CHECK(pet.frames == 12);
    CHECK(pet.rows == 4);

    // Blitting frame 0 reproduces every opaque source pixel exactly.
    Framebuffer fb(kLogicalW, kLogicalH);
    fb.clear(palColor(Pal::PAPER));
    drawSprite(fb, pet, 0, 0, 0);
    int opaqueChecked = 0;
    for (int y = 0; y < pet.h; ++y) {
        for (int x = 0; x < pet.frameW; ++x) {
            if (spriteAlphaAt(pet, x, y) == 255) {
                CHECK(fb.get(x, y) == spriteColorAt(pet, x, y));
                ++opaqueChecked;
            }
        }
    }
    CHECK(opaqueChecked > 0);  // sanity: the sprite isn't fully transparent
}

// The embedded asset lookup binary-searches kAssetTable, so every entry must resolve
// to its own sprite by name, and a name absent from the table must miss.
void test_asset_lookup_resolves_every_name() {
    const AssetSource& assets = embeddedAssets();
    for (int i = 0; i < kAssetCount; ++i)
        CHECK(assets.sprite(kAssetTable[i].name) == kAssetTable[i].data);
    CHECK(assets.sprite("ICON_ITEM_NO_SUCH_ITEM") == nullptr);
    CHECK(assets.sprite("") == nullptr);
}

// A strip whose row in tools/gen_assets.py's FRAME_W_OVERRIDES goes missing is still a
// sheet: one frame, all its poses side by side, and every later frame drawn as nothing.
// These are the strips the habitat, the fight and the egg screen index into.
void test_strips_hold_every_frame_drawn() {
    struct Strip { const SpriteData& sheet; int frames; };
    const Strip strips[] = {
        {ASSET_SPR_DISGUISE_FILE, 5},         {ASSET_SPR_DISGUISE_FLOPPY, 5},
        {ASSET_SPR_DISGUISE_USB, 5},          {ASSET_SPR_DISGUISE_MONITOR, 5},
        {ASSET_SPR_DISGUISE_MALWARIUM, 5},    {ASSET_SPR_MAIL_ENVELOPE, 3},
        {ASSET_SPR_MAIL_ADDRESS, 3},          {ASSET_SPR_MAIL_PASSWORD, 3},
        {ASSET_SPR_LURE_CURSOR, 2},           {ASSET_SPR_EGG_PHISH_MICRO, 2},
        {ASSET_SPR_WORM_REPLICA_ATTACK, 6},   {ASSET_SPR_WORM_REPLICA_DEFEND, 6},
        {ASSET_SPR_EMOTE_EXCLAIM, 2},         {ASSET_SPR_EMOTE_QUESTION, 2},
        {ASSET_SPR_EMOTE_VEIN, 2},
    };
    for (const Strip& s : strips) CHECK(s.sheet.frames == s.frames);
}

// --- Gate: an oversized cell can still hold a row STACK --------------------
//
// Both halves of a sheet's grid come from override tables in tools/gen_assets.py, so
// both are one table away from being silently dropped, and dropping the HEIGHT half is
// the invisible one. `frame_rows()` falls back to a single row, so the sheet still
// decodes, still blits, and still plays its idle; the only symptom is that every clip
// naming a row past the first quietly draws nothing. This sheet stacks the most rows
// on a cell taller than PET_ROW_H, which makes it the case that proves
// ROW_H_OVERRIDES is still being read.
void test_oversized_cell_holds_a_row_stack() {
    const SpriteData& s = ASSET_SPR_PET_SYNCAELIA;
    CHECK(s.frameW == 78);   // FRAME_W_OVERRIDES: 624 does not divide by 56
    CHECK(s.frames == 8);
    CHECK(s.h == 64);        // ONE row's height, not the sheet's
    CHECK(s.rows == 3);      // ROW_H_OVERRIDES: 192 would otherwise be one 192-tall row

    // Taller than gen_assets' PET_ROW_H of 48, which is the whole reason the override
    // has to exist, if this ever stops being true the table is dead weight. The 48 is
    // a literal because it is the TOOL's constant: nothing in the firmware measures a
    // row, it is told the answer.
    CHECK(s.h > 48);
}

// --- Gate: indexed storage decodes at every bit width ----------------------
// The generated round-trip above reads the sheet through the same accessors it blits
// with, so a packing error would agree with itself. This plants bytes worked out by hand
// against widths that straddle byte boundaries (3 bits over a 5px row, 5 bits over a
// 3px one), which is the case the shift math exists for, and the one a power-of-two-only
// packer would never reach.
void test_indexed_sprite_decodes_across_byte_boundaries() {
    static const uint16_t pal[] = {0x0000, 0x1111, 0x2222, 0x3333, 0x4444, 0x5555};
    static const uint8_t palA[] = {0, 255, 255, 128, 255, 64};
    // Rows 1,2,3,4,5 then 5,4,3,2,1 at 3bpp: 15 bits a row, padded to 2 bytes, plus the
    // one trailing byte the two-byte read window needs on the last pixel.
    static const uint8_t bits3[] = {0x29, 0xCA, 0xB1, 0xA2, 0x00};
    SpriteData s{};
    s.sheetW = 5; s.h = 2; s.frameW = 5; s.frames = 1; s.rows = 1;
    s.bits = bits3; s.pal = pal; s.palA = palA; s.bpp = 3;

    CHECK(!spriteIsMask(s));                     // a palette means it keeps its colours
    CHECK(spriteIndexStride(s) == 2);
    for (int x = 0; x < 5; ++x) {
        CHECK(spriteIndexAt(s, x, 0) == x + 1);
        CHECK(spriteIndexAt(s, x, 1) == 5 - x);
        CHECK(spriteColorAt(s, x, 0) == pal[x + 1]);
        CHECK(spriteAlphaAt(s, x, 0) == palA[x + 1]);
    }

    // 5bpp: indices 1, 17, 31 over three pixels, so the middle one spans two bytes.
    static const uint8_t bits5[] = {0x0C, 0x7E, 0x00};
    SpriteData w{};
    w.sheetW = 3; w.h = 1; w.frameW = 3; w.frames = 1; w.rows = 1;
    w.bits = bits5; w.pal = pal; w.palA = palA; w.bpp = 5;
    CHECK(spriteIndexAt(w, 0, 0) == 1);
    CHECK(spriteIndexAt(w, 1, 0) == 17);
    CHECK(spriteIndexAt(w, 2, 0) == 31);
}

// --- Gate: tiled storage resolves a pixel through the grid ------------------
// Hand-built: a 2x1 grid of 4px tiles where BOTH positions point at the same tile, which
// is the whole of what dedup is, plus a zero-width tile standing for the empty margin.
// A sheet-wide packer error would show up as the two halves disagreeing.
void test_tiled_sprite_shares_one_tile_between_positions() {
    static const uint16_t pal[] = {0x0000, 0x1111, 0x2222, 0x3333};
    static const uint8_t palA[] = {0, 255, 255, 128};
    // Tile at offset 0: width 2, sixteen 2-bit fields reading 0,1,2,3 across each row.
    // Tile at offset 5: width 0. One palette entry all through, so it stores no body.
    static const uint8_t tiles[] = {2, 0x1B, 0x1B, 0x1B, 0x1B, 0, 0};
    static const uint16_t tmap[] = {0, 0, 5, 0};   // row 0: the drawing twice; row 1: empty, drawing
    SpriteData s{};
    s.sheetW = 8; s.h = 8; s.frameW = 4; s.frames = 2; s.rows = 1;
    s.pal = pal; s.palA = palA; s.tiles = tiles; s.tmap = tmap; s.tileShift = 2;

    CHECK(!spriteIsMask(s));
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) {
            CHECK(spriteTileIndexAt(s, x, y) == x);          // left copy
            CHECK(spriteTileIndexAt(s, x + 4, y) == x);      // right copy, same bytes
            CHECK(spriteTileIndexAt(s, x, y + 4) == 0);      // the zero-width tile
        }
    CHECK(spriteColorAt(s, 3, 0) == pal[3]);
    CHECK(spriteAlphaAt(s, 3, 0) == 128);
    CHECK(spriteAlphaAt(s, 0, 0) == 0);                      // entry 0 is transparent
}

// --- Gate: x1.75 upscale has clean logical-pixel boundaries ----------------
void test_upscale_boundaries() {
    Framebuffer fb(kLogicalW, kLogicalH);
    // Distinct value per source column so we can verify the mapping exactly.
    for (int y = 0; y < kLogicalH; ++y)
        for (int x = 0; x < kLogicalW; ++x) fb.set(x, y, static_cast<Rgb565>(x));

    std::vector<Rgb565> out;
    upscale(fb, out, kScaleNum, kScaleDen);
    CHECK(static_cast<int>(out.size()) == kActiveW * kActiveH);

    // Every output pixel equals its nearest source column (no blending).
    for (int ox = 0; ox < kActiveW; ++ox) {
        int expected = ox * kScaleDen / kScaleNum;
        CHECK(out[ox] == static_cast<Rgb565>(expected));
    }
    // 7/4 expands each run of 4 source columns into 7 output columns.
    CHECK(kActiveW == 224 && kActiveH == 224);
    CHECK((out[6] == 3) && (out[7] == 4));  // the 2,2,2,1 boundary
}

// --- Gate: PAL_CORE zones are luminance-ordered (grayscale survives) -------
void test_palette_luminance_ordered() {
    // calm < warn < hot must be monotonic so status reads without colour.
    CHECK(palLum(Pal::HOT) < palLum(Pal::WARN));
    CHECK(palLum(Pal::WARN) < palLum(Pal::CALM));
    // ink-on-paper is the highest-contrast pair.
    CHECK(std::fabs(palLum(Pal::INK) - palLum(Pal::PAPER)) > 0.5f);
}

// --- T1 idle canvas helpers ------------------------------------------------
static void renderIdleAtBeat(Framebuffer& fb, int beat, bool hungry) {
    Game game{StartMode::Hatched};
    // The raising loop owns Hunger now; drive the model directly to the Critical
    // band (not 0: that would fire the Lockout modal instead of the idle alert).
    if (hungry) game.model().setHunger(10);
    for (int i = 0; i <= beat; ++i)
        game.tick(static_cast<uint32_t>(i) * kHeartbeatMs);
    game.render(fb);
}

// --- Resting habitat: pet in the living area, carousel always framing it.
void test_idle_habitat() {
    Framebuffer fb(kActiveW, kActiveH);
    renderIdleAtBeat(fb, 0, /*hungry=*/false);

    // Pet occupies the living band; the carousel tracks are always drawn now.
    CHECK(anyNonPaper(fb, 0, kLivingTop, kActiveW, kLivingBottom));   // pet
    CHECK(anyNonPaper(fb, 0, 0, kActiveW, kTrackH));                  // top track icons
    CHECK(anyNonPaper(fb, 0, kLivingBottom, kActiveW, kActiveH));     // bottom track icons
    // Resting = no cursor: no focused-slot caption in the top edge band, and no
    // focus box (slot-1 box pixel reads as bare track, not accent; cf.
    // test_carousel_focus_grayscale which summons the cursor there).
    CHECK(!anyNonPaper(fb, 0, kLivingTop, kActiveW, kLivingTop + 12));
    CHECK(luminance(fb.get(12, 3)) < 0.4f);
}

// --- T1: hunger alert is gated on the hungry state -------------------------
// Now sits in the living area's top-right (the top track is the icon shelf).
void test_hunger_alert_gated() {
    const int x0 = kActiveW - 24, y0 = kLivingTop + 2, y1 = kLivingTop + 26;
    Framebuffer calm(kActiveW, kActiveH), hungry(kActiveW, kActiveH);
    renderIdleAtBeat(calm, 0, false);
    renderIdleAtBeat(hungry, 0, true);   // beat 0 is an "on" blink phase
    // The two frames differ only in the hunger state, and the backdrop behind them is
    // the same place at the same beat, so a difference in this slot IS the alert. An
    // alert drawn unconditionally would leave the slot identical and fail here.
    CHECK(regionDiffers(calm, hungry, x0, y0, kActiveW, y1));
    CHECK(anyLitGray(hungry, x0, y0, kActiveW, y1));
}

// --- T1: the idle loop animates (frames differ across the heartbeat) -------
void test_idle_breathe_animates() {
    Framebuffer a(kActiveW, kActiveH), b(kActiveW, kActiveH);
    renderIdleAtBeat(a, 0, false);   // idle_a
    renderIdleAtBeat(b, 1, false);   // idle_b
    int diff = 0;
    for (int y = 0; y < kActiveH; ++y)
        for (int x = 0; x < kActiveW; ++x)
            if (a.get(x, y) != b.get(x, y)) ++diff;
    CHECK(diff > 0);
}

// SD-present icon: reveals when the card becomes present, then hides after the
// window; a re-read of an already-present card doesn't re-flash it, but a
// re-insert (absent -> present) does.
void test_sd_icon_reveal_window() {
    Game g{StartMode::Hatched};
    CHECK(!g.sdIconVisible());                       // no card -> no icon

    g.setSdStatus({true, 8000});                     // card present -> reveal arms (t=0)
    CHECK(g.sdIconVisible());
    g.tick(kSdIconRevealMs / 2);
    CHECK(g.sdIconVisible());                         // still within the window
    g.tick(kSdIconRevealMs + kHeartbeatMs);
    CHECK(!g.sdIconVisible());                        // window elapsed -> hidden
    CHECK(g.deviceStatus().sdStatus().present);                      // ...card still present (SD line stays)

    g.setSdStatus({true, 8000});                     // same card, fresh reading
    CHECK(!g.sdIconVisible());                        // no re-flash on a non-transition

    g.setSdStatus({false, 0});                       // pulled
    g.setSdStatus({true, 8000});                     // re-inserted -> re-flash
    CHECK(g.sdIconVisible());
}

// The capture-phase badge tracks the Audit SM through every phase (the string
// that renders top-right on the idle screen). Disarmed shows nothing.
void test_capture_badge_phases() {
    Game g{StartMode::Hatched};
    char buf[16];
    CHECK(!g.captureBadge(buf, sizeof buf));         // Disarmed -> no badge
    CHECK(buf[0] == '\0');

    g.setAuditCaptureEnabled(true);                  // -> Armed
    CHECK(g.captureBadge(buf, sizeof buf));
    CHECK(std::strncmp(buf, "ARM", 3) == 0);

    const uint8_t bssid[6] = {0xde, 0xad, 0xbe, 0xef, 0x00, 0x01};
    g.registerHandshake(bssid);                      // Armed -> Hot
    CHECK(g.airwaves().capture().broadcasting());
    CHECK(g.captureBadge(buf, sizeof buf));
    CHECK(std::strncmp(buf, "HOT", 3) == 0);

    g.tick(kAuditHotBroadcastMs + kHeartbeatMs);     // Hot expires -> Cooldown
    CHECK(!g.airwaves().capture().broadcasting());
    CHECK(g.captureBadge(buf, sizeof buf));
    CHECK(std::strncmp(buf, "COOL", 4) == 0);        // the radio-off window

    // Cooldown elapses with the toggle still on -> auto re-arm -> ARM again.
    g.tick(kAuditHotBroadcastMs + kHeartbeatMs + kAuditRearmCooldownMs);
    CHECK(g.captureBadge(buf, sizeof buf));
    CHECK(std::strncmp(buf, "ARM", 3) == 0);
}

// Render the idle screen with any subset of the status conditions active at beat
// 0 (the hunger blink is "on" there). `hot` drives the capture SM to Hot so the
// top-right phase badge renders.
static void renderIdleStatus(Framebuffer& fb, bool hungry, bool sd, bool hot) {
    Game g{StartMode::Hatched};
    if (hungry) g.model().setHunger(10);
    if (hot) {
        g.setAuditCaptureEnabled(true);
        const uint8_t bssid[6] = {0xde, 0xad, 0xbe, 0xef, 0x00, 0x01};
        g.registerHandshake(bssid);                  // -> Hot (badge "HOT ...")
    }
    if (sd) g.setSdStatus({true, 8000});             // arms the reveal at t=0
    g.tick(0);                                       // beat 0
    g.render(fb);
}

// THE GATE: the idle status indicators sit in distinct, non-colliding slots so a
// grayscale screenshot separates them by shape + position. Hunger top-right
// (upper), the capture badge top-right (lower), the SD flash top-left. Each reads
// in grayscale against the dark paper, and the SD flash is independently gated.
void test_idle_status_icons_grayscale() {
    const int hx0 = kActiveW - 24, hy0 = kLivingTop + 2, hy1 = kLivingTop + 26;
    const int sx0 = 2, sx1 = 22, sy0 = kLivingTop + 2, sy1 = kLivingTop + 22;
    const int bx0 = kActiveW - 64, bx1 = kActiveW - 2,
              by0 = kLivingTop + 28, by1 = kLivingTop + 40;

    Framebuffer all(kActiveW, kActiveH);
    renderIdleStatus(all, /*hungry=*/true, /*sd=*/true, /*hot=*/true);
    CHECK(anyNonPaper(all, hx0, hy0, kActiveW, hy1));   // hunger present (top-right upper)
    CHECK(anyLitGray(all, sx0, sy0, sx1, sy1));         // SD flash reads in grayscale
    CHECK(anyLitGray(all, bx0, by0, bx1, by1));         // capture badge reads in grayscale

    // The SD flash is independently gated (its slot clears when no card) while the
    // capture badge stays: positions don't collide.
    Framebuffer noSd(kActiveW, kActiveH);
    renderIdleStatus(noSd, true, /*sd=*/false, /*hot=*/true);
    CHECK(regionDiffers(all, noSd, sx0, sy0, sx1, sy1));   // the flash slot follows the card
    CHECK(!regionDiffers(all, noSd, bx0, by0, bx1, by1));  // ...and the badge slot does not
    CHECK(anyLitGray(noSd, bx0, by0, bx1, by1));           // badge still shown
}

// Runtime SD re-check engine seam (mirrors the netScan one-shot). CFG sets it;
// the device tier reads + clears it after re-mounting.
void test_sd_recheck_request_seam() {
    Game g{StartMode::Hatched};
    CHECK(!g.deviceStatus().sdRecheckRequested());
    g.requestSdRecheck();
    CHECK(g.deviceStatus().sdRecheckRequested());
    g.clearSdRecheck();
    CHECK(!g.deviceStatus().sdRecheckRequested());
}

// --- Gate: the Hacker face's battery readout -------------------------------
//
// The glyph is the one part of the readout that has to survive desaturation on its
// own, so this counts LIT pixels rather than looking at colour: a fuller battery
// lights more of the shell than a flatter one, which is the dual-coding rule's
// non-colour channel for this widget.
//
// Measured over a column strip the width of the glyph, across the whole living area,
// rather than at a fixed row: every other line on the face is identical between the
// two renders, so whatever differs in that strip IS the battery. That keeps the gate
// about the readout instead of about where the layout happens to put it today.
static int litInStrip(const Framebuffer& fb) {
    const int x0 = kMargin, x1 = kMargin + ASSET_ICON_SYS_BATTERY.frameW;
    int n = 0;
    for (int y = kLivingTop; y < kLivingBottom; ++y)
        for (int x = x0; x < x1; ++x)
            if (luminance(fb.get(x, y)) > 0.12f) ++n;
    return n;
}

// Build the Hacker face carrying `pct`, or carrying no reading at all when `present`
// is false. A fresh Game each time because setPowerStatus SMOOTHS: feeding one game
// 100 then 5 lands at neither, which is the point of the smoothing and the wrong tool
// for asking what a given reading draws.
static void renderHackerFaceAt(Framebuffer& fb, bool present, int pct) {
    Game g{StartMode::Hatched};
    g.onButton({Button::A, true, true});        // A+C -> the Hacker face
    CHECK(g.face() == Game::Face::Hacker);
    if (present) {
        PowerStatus p;
        p.present = true;
        p.percent = pct;
        g.setPowerStatus(p);
        CHECK(g.deviceStatus().batteryLevel() == batteryLevel(pct));   // first reading lands as-is
    } else {
        CHECK(g.deviceStatus().batteryLevel() == -1);                  // host default: nothing to draw
    }
    g.render(fb);
}

void test_hacker_face_battery_readout() {
    Framebuffer absent(kActiveW, kActiveH), flat(kActiveW, kActiveH),
                full(kActiveW, kActiveH);
    renderHackerFaceAt(absent, false, 0);
    renderHackerFaceAt(flat, true, 2);          // below the bottom band: bare shell
    renderHackerFaceAt(full, true, 100);        // every bar

    // A reading puts something in the strip that no reading does not.
    CHECK(litInStrip(absent) < litInStrip(flat));
    // ...and a fuller pack fills more of it, with no colour involved.
    CHECK(litInStrip(flat) < litInStrip(full));

    // The shell is drawn even at the empty level, so "flat" reads as a battery with
    // nothing in it rather than as a missing readout.
    CHECK(regionDiffers(absent, flat, kMargin, kLivingTop,
                        kMargin + ASSET_ICON_SYS_BATTERY.frameW, kLivingBottom));

    // Every band draws a distinct fill, which is what makes the glyph countable.
    int prev = -1;
    for (int lvl = 0; lvl < kBatteryLevels; ++lvl) {
        Framebuffer fb(kActiveW, kActiveH);
        renderHackerFaceAt(fb, true, kBatteryLevelFloorPct[lvl]);
        const int lit = litInStrip(fb);
        CHECK(lit > prev);
        prev = lit;
    }
}
