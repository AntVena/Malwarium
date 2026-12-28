# Malwarium: Test Strategy

Defines the three test tiers and the two release gates every screen/sprite must clear. Built on
the stack in `docs/ORIENTATION.md`.

---

## The three tiers

| Tier | Command / tool | Covers | Hardware |
|---|---|---|---|
| **Native unit** | `pio test -e native` / `ctest` (dual-mode via `PIO_UNIT_TESTING`, same `test/test_native/`) | Pure game logic: stat decay, care-budget transitions, hatch sequence, state machines | None (runs on PC) |
| **Host preview** | CMake + SDL2, `./build/malwarium_host` | Game logic *and* the render pipeline on the PC: layout/rendering verifiable without hardware. The grayscale gate runs in-process against the rendered framebuffer (`test_grayscale_gate`); `tools/dump_frame` writes PPM panels for eyeballing/baselines. | None |
| **On-device** | Claude Code over USB | Drivers, ~4fps timing, SD_MMC, audio/IMU/radio | 1 board (2 for radio) |

**Simulation (Wokwi)** is deferred: no `WOKWI_CLI_TOKEN`/`wokwi-cli` in the build env and no true
ST7789 240×240 Wokwi part; the host tier's grayscale/repaint gates stand in for layout/render
acceptance, and the real board is the timing authority. Recipe + rationale: `sim/README.md`.

**The serial test-hook** (debug builds injecting synthetic `INPUT_NEXT/ACCEPT/CANCEL` tokens and
dumping current screen/state over serial, so navigation is assertable without physical buttons) is
unbuilt, so on-device navigation is checked by hand.

### How the native suite is laid out

`test/test_native/` is one gate per `void test_*()`, split across `test_<subject>.cpp`
units: combat, save, explore, audit, and so on. Three files carry the machinery:

- **`test_gates.h`**: the includes, the `CHECK` macro in both harness flavours, and the
  drivers more than one unit needs (`enterSlot`, `walkToEncounter`, `pickFirstEggLine`…).
  A helper that drives one subject stays private to its unit; it moves here when a second
  unit reaches for it.
- **`test_main.cpp`**: `MAL_RUN_ALL_GATES`, the single roster. It is
  expanded three times: once to declare every gate, and once by each harness to call them.
- **`tools/check_test_roster.py`**: a ctest entry (`test_roster`). The roster generating
  the declarations means an entry naming nothing fails to link, but a gate written and
  never listed would not run; that direction has no compiler behind it.

- **`tools/check_pedia_page.py`**: opens the web 'Pedia in a headless browser on the state
  the engine sends, with the first request left unanswered, and walks every page. The only
  gate that runs `web/app.js`: the native suite stops at the JSON.
- **`tools/check_device_pages.py`**: fills in the firmware's own setup page in a headless
  browser and reads what it posts, and what it says when the device refuses.
- **`tools/check_names.py`**: a ctest entry (`cited_names`). Every name a guide or a C++ comment
  cites (a constant, a member, a call, a path) has to exist in the code.

**What waits for what.** The gates block a release: a build that writes a bad save cannot be
taken back off a device. They run as three jobs side by side (`gates.yml`), so a release waits
for the slowest and not for their sum. `rules.yml` runs once the release has landed and blocks
nothing. It breaks each rule the release changed (`tools/break_rules.py`) and files the ones no
gate noticed as a checklist in one issue; an entry leaves by itself when a gate notices it.

**Running a few gates:** `./build/mal_tests test_idle_habitat` runs only what it is given, and
`--stop` stops at the first that fails.

**Adding a gate:** write it in the unit whose subject it belongs to, add one `RUN(...)` to
the roster. A new subject is a new file and no build edit: the sources are globbed. A
save-`vNN` migration gate sits with the feature whose field it migrates, not in a
migrations pile of its own, which is why save gates appear in several units.

---

## Two release gates (apply to *every* screen)

A screen is not done until both pass.

1. **Grayscale readability.** A grayscale screenshot of the screen must stay fully readable:
   every status meaning is dual-coded (gauge fill level, pip count + gate divider, the Critical
   ~1Hz pulse), so colour is never the only carrier. Automate it: desaturate the rendered PNG and
   assert the key elements are still distinguishable (`assets/VISUAL_LANGUAGE.md`,
   `PAL_CORE.json` rules).
2. **Legible before upscale.** A drawing must read at its authored size, before the ×1.75
   blit. If it isn't legible pre-scale, no scaling saves it. Look at the PNG itself as well as
   the 224×224 output.

For creature sprites, add the sprite gates from `assets/CREATURE_VISUAL_RULES.md §5`:
**grayscale** (distinct value steps, not one flat blob), **cover-the-eyes** (body still reads as
a solid object), **silhouette** (one clear idea at a glance).

### Text has to fit, and that half IS automated

The third way a screen fails is a line of copy wider than the room it was given. The font is monospaced at a fixed 8px advance
(`core/render/font.h`), so every width is arithmetic and no renderer is needed to measure one.

Two shapes, two homes:

- **A pair on one line** (a label with a right-aligned value) goes through
  `drawLabelValue`/`drawTextMarquee` (`core/ui/widgets.h`), which reserves the gap and clips
  so the two never print through each other. Two independent `drawText` calls overlap
  silently: the frame still renders. Native gates hold the
  content itself to the room: `test_operator_profile_rows_pack`,
  `test_creature_name_headers_pack`, `test_effect_text_fits_its_screen_budget`,
  `test_achievement_banner_lines_fit`.
- **A centred footer hint** has no widget to clip it and is cut at BOTH ends when it overruns,
  including the leading button letter. `tools/check_hint_bands.py` (the `hint_bands` ctest) reads
  the literals where they are written and measures every one, and holds a body line drawn from
  the left margin to its own 27 characters.

What none of that sees is two things drawn on the same line by different code. That is what
`./tools/screens.sh` is for: render the catalogue and look at it.

---

## Notes / limits

- **Wokwi simulates MCU + display + buttons only**, not IMU, audio/I2S, SD_MMC, battery ADC,
  Wi-Fi, or ESP-NOW. It's authoritative for UI/layout/logic; timing and the hardware layer must
  be confirmed on a real board.
- Balance constants (decay rates, countdown durations, sequence lengths) are named `config.h`/
  `tunables.h` constants so they can be tuned without code changes: test against the constants,
  not hard-coded numbers.
