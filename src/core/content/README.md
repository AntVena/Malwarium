# `src/core/content/`: the content tables

One content type per file (`content_<type>.cpp`), declared in `content_tables.h`, assembled by
`embedded_content.cpp`. A thing's effects are a structured `kind + magnitude` list on its row, and
a magnitude only one entity reads lives **on that row**, never in `tunables.h`.

| Before you… | Read |
|---|---|
| Add or edit any row, or add a new content type | [CONTENT_STANDARD.md](CONTENT_STANDARD.md): effect vocabulary · magnitudes-on-the-row · one-file-per-type · why ids stay readable words |
| Add or move an item, or find which file one is in | [items/ITEM_CONTENT_STANDARD.md](items/ITEM_CONTENT_STANDARD.md): the item families (kit, pantry, dishes, rare kit), the reward pools, and how to read the table without a flat array |
| Name a creature | [CREATURE_NAMING.md](CREATURE_NAMING.md): the phonetic-integration standard; run every candidate through its four-point checklist |
| Name an item | [ITEM_NAMING.md](ITEM_NAMING.md): the functional-clarity standard |
| Give a line its combat identity, or add a move to one | [LINE_MOVE_IDENTITIES.md](LINE_MOVE_IDENTITIES.md): what each family's kit is *for* |
| Add or edit an EXPL area | [areas/README.md](areas/README.md): the folder shape and the naming tiers |
| Add a wild malbeast, or change what one fights with | `kWildRoster` in `../model/wild_roster.cpp`: the roster is a body, a tier, and the creature's own signature move; the place that fields it names it (`AreaDef::wilds`, or `EndlessZoneDef::wildIds`); the signature's ROW is here, under "Wild SIGNATURES" in [content_moves.cpp](content_moves.cpp) |
| Add to what an endless zone meets, nameless | its `area.cpp`: a body, a word or a stray move is one entry in one list (`EndlessBody`, [AREA_CONTENT_STANDARD.md](areas/AREA_CONTENT_STANDARD.md)) |
| Add an entrant handle to ROCK THE DOCK, or retune the arena | [content_tournament.h](content_tournament.h): the bracket's shape, the level band and stage rungs an entrant is rolled at, the Exploit triggers, and the purse. `test_tourney_handles_fit_an_operator_tag` is the gate on the handle pool. |
| Add or retune an OWNABLE background, or change what earns one | [content_backgrounds.h](content_backgrounds.h): the picker's rows, their display names, and the one line each says it is earned by. Ownership is NOT stored: it derives from the raised species, the cleared areas, the bracket tally and the achievement bitset, so a row states a rule rather than setting a flag. An `Achieve` row names an achievement id and nothing else: the threshold stays on that achievement's own row. `wire` is the save's name for a row and is never reused. |
| Add or retune an OWNABLE colour set, or change what unlocks one | [content_themes.h](content_themes.h): the CFG picker's rows, their display names and the one line each says it is come by. The hexes live in `assets/PAL_CORE.json`; this table is only which sets are OFFERED and how. Ownership is NOT stored: a `Chip` row unlocks off the ever-held item shelf, so the chip can be spent and the set stays. The accessible sets are `Start` and never behind a draw. `test_theme_table_covers_the_palette` is the gate: every authored set has exactly one row here. |
| Say where a creature is at HOME, which engine-drawn backdrop stands behind it | [content_homes.h](content_homes.h). A line with a place of its own overrides how its creatures move, and how they move is the floor. Not a field on `CreatureDef`: thirty-five rows would each be restating their line's answer. `test_every_creature_has_a_home` is the gate. |
| Add a DECRYPTOGRAM quote | [content_quotes.h](content_quotes.h): the two rules a row must pass (it WRAPS into the grid; ASCII only), the wire-number discipline, and where a per-quote prize would go. `test_cryptogram_quotes_fit_the_panel` is the gate: write the row, run it. |
| Add a SHIBOLEET riddle. What a guardian can ask | [content_riddles.h](content_riddles.h). The same two rules (it WRAPS into the panel; ASCII only), plus: the FIRST reply is the true one and the three shown are shuffled, so authoring position carries no information. No wire number, because the save keeps SIGILS and nothing per-riddle. `test_riddle_pool_fits_the_panel` is the gate. |
| Change what a guardian IS, what it SAYS, or what beating one teaches | [areas/README.md](areas/README.md). A guardian is one `GuardianDef` row on its area: its banner, its own move, and its `GuardianLine` pairs (what it says in the Cant, and what the pet can see it doing. The second is always plain, because you can read a body without sharing a language). How far it out-classes the area is the same step everywhere (`kGuardian*`, `tunables.h`), per rule 2 below. |

**Renaming an id is free**: rewrite the row and add a rename row to the save codec
(`core/model/save.h`'s `renamedIds`). Never leave an alias behind in a content table.

After a struct-shape or row change, `make pedia && make pedia-check`: the web 'Pedia reads these
tables through the firmware's own code, so its data file needs regenerating and committing.
