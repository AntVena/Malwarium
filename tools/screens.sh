#!/usr/bin/env bash
# screens.sh: render the screen catalogue to PNGs for a visual sweep.
#
#   ./tools/screens.sh [outdir]      # default: build/screens
#
# Why this exists: the native tier can prove a STRING fits a budget, but not that two
# things drawn on the same line miss each other, and not that a panel's copy is being
# cut. Those show up the moment you look at the frame, and nowhere else: a font or a
# layout constant moves, thirty screens still "render", and a handful are quietly
# overprinting. Run this after any change to the grid (core/ui/layout.h), the font, or
# a shared widget, and look at the sheet.
#
# It is a LOOKING tool, not a gate: there are no baselines to diff and it never fails.
# The golden walks (test_golden_walks.cpp) are the regression check on frames.
#
# Each line below is one scene; the flags are dump_frame's own (see its header for the
# full vocabulary). A scene that renders the idle habitat means its flags didn't match
# and the line needs fixing: the script says so rather than leaving you to spot it in
# a sheet of twenty.
set -euo pipefail

cd "$(dirname "$0")/.."
OUT="${1:-build/screens}"
DUMP=build/dump_frame
[ -x "$DUMP" ] || { echo "build $DUMP first (./tools/gates.sh --native)"; exit 1; }

mkdir -p "$OUT"
rm -f "$OUT"/*.ppm
"$DUMP" 3 "$OUT/_idle.ppm" >/dev/null

SCENES=(
  "expl_cats|expl cats"             "expl|expl"
  "expl_inside|expl inside"
  "story|story"                     "story_scrolled|story scroll:1"
  "story_boss|story beat:1"         "story_archive|story archive"
  "dock|dock"                       "dock_round2|dock fight"
  "dock_scout|dock scout"           "dock_brief|dock brief"
  "stat|stat"                       "stat_index|stat index"
  "stat_index_tiers|stat tiers index"
  "stat_species|stat species"
  "stat_buffs|stat buffs armbuffs"  "stat_buffs_scrolled|stat buffs armbuffs scroll:1"
  "stat_bond|stat bond"              "stat_bond_filled|stat bond bonded"
  "stat_loadout|stat loadout"
  "stat_loadout_full|stat loadout fullkit pet:wire_heir"
  "stat_loadout_scrolled|stat loadout fullkit pet:wire_heir scroll:1"
  "stat_tiers|stat tiers"           "stat_tiers_scrolled|stat tiers scroll:1"
  "stat_species_long|stat species pet:wire_heir"
  "stat_log|stat log"               "items|items"
  "item_detail|items detail"        "arcade|arcade"
  "arcade_cabinet|arcade cabinet"   "arcade_board|arcade cabinet play"
  "arcade_result|arcade cabinet play result"
  "cryptogram|cryptogram"           "cryptogram_part|cryptogram open:4"
  "cryptogram_hold|cryptogram open:2 take"
  "cryptogram_win|cryptogram win"   "cryptogram_lost|cryptogram lose"
  "clutch|clutch aim"               "clutch_win|clutch win"
  "clutch_lose|clutch lose"
  "loadout|loadout"
  "mods|mods"                       "mod_detail|mods detail"
  "mod_picker|mods picker modlocked"
  "train|train"
  "move_picker|train trainpicker focus"
  "move_detail|train movedetail"    "maint|maint"
  "maint_detail|maint detail"       "arch|arch"
  "maint_defrag|maint detail run step:4"
  "maint_av|maint row:1 detail run step:4"
  "maint_av_detail|maint row:1 detail"
  "maint_stacker|maint stacker drop slide drop"
  "stacker_called|maint stacker seed:1 drop slide slide slide slide drop slide slide slide slide slide slide slide slide slide slide slide slide slide slide"
  "stacker_impact|maint stacker seed:1 drop slide slide slide slide drop drop slide slide slide slide drop drop slide slide slide slide drop drop slide slide slide slide drop slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide"
  "stacker_held|maint stacker seed:1 drop slide slide slide slide drop drop slide slide slide slide drop drop slide slide slide slide drop drop slide slide slide slide drop slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide"
  "stacker_breach|maint stacker seed:1 drop drop drop slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide"
  "stacker_spent|maint stacker medium seed:1 drop slide slide slide slide drop drop slide slide slide slide drop drop slide slide slide slide drop drop slide slide slide slide drop drop slide slide slide slide drop slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide slide"
  "maint_fragger|maint fragger fall:7 right fire"
  "maint_fragger_crash|maint fragger fall:4 fire crash"
  "arcade_fragger|arcade fragger cabinet"
  "arch_scroll|arch rackfull row:8" "cfg|cfg"
  "arch_sell|arch daemons group:7"
  "arch_sale|arch daemons group:7 detail"
  "arch_sale_twin|arch daemons pet:wire_heir group:7 row:1 detail offer:1"
  "arch_sale_confirm|arch daemons group:7 detail confirm"
  "arch_new_egg|arch group:0"       "arch_new_egg_confirm|arch group:0 confirm"
  "cfg_sysinfo|cfg sysinfo"         "cfg_tag|cfg tag"
  "cfg_titles|cfg titles"           "cfg_radio|cfg radio all"
  "duel_versus|versus beats:8"              "duel_caught|versus caught beats:8"
  "duel_taken|versus chase verdict win beats:9"   "duel_lost|versus caught apex verdict beats:9"
  "cfg_link|cfg link"               "home_flag|homeflag beats:16"
  "cfg_audit|cfg audit"             "cfg_updates|cfg updates ready found"
  "cfg_confirm|cfg updates ready confirm"
  "cfg_device|cfg device"           "cfg_theme|cfg theme"
  "cfg_formatsd|cfg formatsd yes"   "cfg_formatsd_done|cfg formatsd done"
  # One screen per THEME, and deliberately not the picker: a set is judged on the
  # screens it has to carry, and the two hardest are the ones with the least writing
  # on them. STAT is every gauge and ladder at once; DISK DECRYPTION is a board whose
  # whole vocabulary is colour, so a theme that flattened its five rungs shows here.
  "theme_hc_stat|stat theme:high-contrast"
  "theme_synthwave_stat|stat theme:synthwave"
  "theme_terminal_stat|stat theme:terminal"
  "theme_amber_stat|stat theme:amber"
  "theme_daylight_stat|stat theme:daylight"
  "theme_dotmatrix_stat|stat theme:dot-matrix"
  "theme_nightvision_stat|stat theme:night-vision"
  # ...and the board, in the two sets that run their ladders the other way up. A light
  # theme is where a hardcoded "bright means lit" would show, and DISK DECRYPTION is the
  # screen with nothing written on it to fall back on.
  "theme_daylight_decryption|decryption theme:daylight"
  "theme_dotmatrix_decryption|decryption theme:dot-matrix"
  "explore_cachefind|explore cachefind"
  "explore_refarm|explore refarm"
  "explorectl|explorectl"         "explorectl_dive|explorectl sector:dive"
  "endless_list|deepweb list"       "endless_dive|deepweb"
  "endless_crawl|deepweb crawl"
  "diveprep|diveprep"               "diveprep_standing|diveprep standing"
  "wifi|wifi"                       "wifi_new|wifi new"
  "hacker_profile|hacker profile"   "hacker_shop|hacker shop hub"
  "hacker_batt_low|hacker batt:8"   "hacker_batt_full|hacker batt:96"
  "hacker_batt_charging|hacker batt:47 charging"
  "hacker_services|hacker shop services board"
  "hacker_services_ask|hacker shop services ask board row:2"
  "hacker_service_info|hacker shop services info"
  "hacker_profile_wide|hacker profile decorated"
  "hacker_vault|hacker vault"       "hacker_crew|hacker crew joined"
  "hacker_vault_bulk|hacker vault bulk"   "cache_yield|cache epic"
  "hacker_link|hacker duel"          "hacker_peers|hacker peers"
  "hacker_crew_unset|hacker crew unset"
  "hacker_crew_side|hacker crew joined blue"
  "hacker_crew_scroll|hacker crew joined blue row:3"
  "hacker_crew_detail|hacker crew red row:1 detail"
  "hacker_crew_netpick|hacker crew netpick"
  "hacker_merge|hacker merge recipes stock"
  "shiboleet|shiboleet"           "shiboleet_half|shiboleet sigils:13"
  "shiboleet_fluent|shiboleet sigils:24"
  # FX_SWARM: the guardian's body, one scene per FlockMood. A swarm is judged on whether
  # the moods read as different creatures, and that is a looking question, not a gate one.
  # The `beats` count runs the flock to its shape before the frame is taken.
  "shiboleet_hail|shiboleet hail beats:70"
  "shiboleet_hail_half|shiboleet hail sigils:13 beats:70"
  "shiboleet_verdict|shiboleet verdict beats:70"
  "shiboleet_verdict_fluent|shiboleet verdict sigils:24 beats:70"
  "shiboleet_refused|shiboleet refused beats:70"
  "shiboleet_boon|shiboleet boon sigils:26 beats:70"
  "shiboleet_verdict_wrong|shiboleet verdict wrong sigils:13 beats:70"
  # ...and the other screen its body is on: the guardian's own fight, where the swarm holds
  # the rival seat that used to be a borrowed pet sheet.
  "guardian_fight|shiboleet refused fight beats:60"
  # No "encounter" scene: a walk resolves every wild itself (Game::startEncounter), so the
  # Fight/Flee intro is never reached in play and a walk cannot stop on it.
  "shop|shop"                       "warp|warp"
  "warp_tokenonly|warp tokenonly"
  "modshop|modshop"                 "modshop_full|modshop full"
  "combat|combat"                   "postencounter|postencounter"
  "combat_stats|combat stats"       "combat_kit|combat kit"
  "combat_bands|combat override crew pantry"
  "combat_band_rows|combat override crew pantry band:1"
  "combat_wide|combat pet:baitracuda"
  "lockout|lockout"
  "decryption|decryption"               "decryption_rows|decryption rows"
  "decryption_lost|decryption lost"
  "isolation|isolation steps:600"   "isolation_crash|isolation crash"
  "worm_egg|isolation crash bank"
  "ach_egg_line|acheggline"
  "chroma|chroma wear"                "chroma_half|chroma half"
  "chroma_spotted|chroma spotted"     "chroma_clean|chroma clean"
  "meta_egg|chroma clean bank"
  "worm_home|pet:nodeatode"           "worm_script|pet:rootgrub"
  "cfg_factory|cfg factory"           "hatch_reveal|hatchreveal"
  "rank_up|rank"
  # The codes a phone has to read, one of them on a theme whose ink is the dark colour.
  "cfg_installing|cfg updates ready installing"
  "cfg_qr|cfg qr"                   "cfg_qr_daylight|cfg qr theme:daylight"
  "cfg_flashqr|cfg updates flashqr"
  # Pages with one thing to do, open and stopped.
  "sim_tier|loadout sim"            "arch_active|arch group:1 detail"
  "arch_active_full|arch rackfull group:1 detail"
  "arch_new_egg_full|arch rackfull group:0"
  "arch_sale_shut|arch daemons group:7 detail offer:2"
)

n=0
for scene in "${SCENES[@]}"; do
  name="${scene%%|*}"; args="${scene#*|}"
  n=$((n + 1))
  # shellcheck disable=SC2086  # the flags are meant to word-split
  "$DUMP" 3 "$OUT/$(printf %03d $n)_$name.ppm" $args >/dev/null
  if cmp -s "$OUT/$(printf %03d $n)_$name.ppm" "$OUT/_idle.ppm"; then
    echo "  no-op: '$name' [$args] rendered the idle habitat: its flags matched nothing"
  fi
done

python3 - "$OUT" <<'PY'
import glob, os, sys
try:
    from PIL import Image, ImageDraw
except ImportError:
    sys.exit("contact sheet needs Pillow; the .ppm frames are in " + sys.argv[1])
out = sys.argv[1]
fs = sorted(glob.glob(os.path.join(out, "[0-9]*.ppm")))
ims = [(os.path.basename(f)[4:-4], Image.open(f)) for f in fs]
# Two scenes on one frame: one of them is not showing what its name says.
seen = {}
for n, im in ims:
    twin = seen.setdefault(im.tobytes(), n)
    if twin != n:
        print(f"  same frame: '{twin}' and '{n}'")
w, h = ims[0][1].size
cols = 5
rows = (len(ims) + cols - 1) // cols
sheet = Image.new("RGB", (w * cols + 10 * (cols - 1), (h + 14) * rows), (12, 12, 16))
d = ImageDraw.Draw(sheet)
for i, (n, im) in enumerate(ims):
    x, y = (i % cols) * (w + 10), (i // cols) * (h + 14)
    sheet.paste(im, (x, y + 14))
    d.text((x + 2, y + 2), n, fill=(150, 160, 175))
sheet.save(os.path.join(out, "contact_sheet.png"))
print(f"{len(ims)} screens -> {out}/contact_sheet.png")
PY
