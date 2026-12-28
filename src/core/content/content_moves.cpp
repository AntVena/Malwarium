// content_moves.cpp: the combat-move roster (MoveDef).
//
// One content table (see content_tables.h). Edit rows here; the registry picks
// them up unchanged via embedded_content.cpp.
#include "core/content/content_tables.h"

namespace mal {

// Seed moves. `quick_jab` is the innate DEFAULT: always
// available, outside the equip slots, never slotted. Single-turn unless
// channelTurns > 1 (Runaway Fork winds up for 3: the one row where the wind-up IS the
// move, and priced for it; the rest of the two-beat kit CHAINS instead, so both of its
// turns do something. See MoveDef::chainNextId and content_chain_steps.cpp).
//
// These seven are the GENERIC roster (line = nullptr): no pet owns them from
// hatch. A pet's own line moves (below) are its nature and are what it starts
// with (MoveLoadout::startingForLine()). The generic pool is instead the rare,
// desirable kit earned by taming a malbeast. The wild-win move-drop roll in
// Game::applyCombatResult (game_combat.cpp) is the only source that grants
// these.: the trailing `minStage` is the evolution stage each move
// UNLOCKS at (defs.h); buffer_overflow (Script) and rootkit_strike (Daemon)
// are the apex drops, fork_bomb + null_route open at Process.
//
// Never type a magnitude into the description text: write `{power}` / `{pierce}` /
// `{stackPower}` / `{evade}` and effect_text.h substitutes it from this same row, so
// retuning a number retunes the prose. The move picker also draws a derived stat line
// (statLine()) carrying power, channel and every rider whatever the prose says.
const MoveDef kMoves[] = {
    {"quick_jab", "Quick Jab", MoveDef::Kind::Attack, 6, 1,
     "Innate jab. Always available.", Stage::BootSector},
    {"packet_storm", "Packet Storm", MoveDef::Kind::Attack, 12, 1,
     "Floods the target with packets.", Stage::BootSector},
    // No stun on the fork. Enemy kits field this row (enemy_scaling.cpp), so a lock here
    // spends the PLAYER's turns doing nothing, and a turn where nothing happens is still a
    // turn: it pushed the measured fight length past its design band from the enemy side.
    // The ramp is the flavour, and the ramp is damage.
    {"fork_bomb", "Fork Bomb", MoveDef::Kind::Attack, 12, 1,
     "Forks until the table fills, then exhausts what is left.",
     Stage::Process, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/0, /*lockTurns=*/0,
     /*dotDamage=*/0, /*dotTurns=*/0, 0, 0, 0, 0, /*stealMaxHpPct=*/0,
     /*shieldPool=*/0, /*trapArm=*/0, 0, 0, 0, 0, /*replicaSpawnPct=*/0, 0, 0,
     /*chainNextId=*/"process_flood"},
    braceRow("checksum_guard", "Checksum Guard", 14,
             "Braces {power}; your next move waits {refund}% less.",
             Stage::BootSector, /*speedRefundPct=*/60),
    {"buffer_overflow", "Buffer Overflow", MoveDef::Kind::Attack, 20, 1,
     "Overwrites the stack for a solid hit.", Stage::Script},
    {"rootkit_strike", "Rootkit Strike", MoveDef::Kind::Attack, 24, 1,
     "A stealthy hit that lands hard.", Stage::Daemon},
    braceRow("null_route", "Null Route", 18,
             "Reroutes the next hit to nowhere - braces {power}; your next move waits "
             "{refund}% less.",
             Stage::Process, /*speedRefundPct=*/55),

    // --- Wild SIGNATURES. One per malbeast --------------------------------------
    // Generic on purpose (line == nullptr), because these are what a wild TEACHES: a win
    // drops out of the beaten enemy's own kit (rollEnemyMoveDrop), and
    // a line-exclusive row would be a prize half the roster could never field. Which
    // creature carries which is the roster itself (CombatEnemy::signatureMoveId,
    // kWildRoster, model/wild_roster.cpp); this file only says what each one DOES.
    //
    // Each signature's SET of riders is unique across the roster (the rider-set gate in
    // test_progression.cpp). Only riders a wild can land are used: the speed and
    // current-Health steals fire only through an Obfuscation bubble, which no wild raises.
    //
    // POWER is small deliberately. A wild's kit is the depth rung it was met at plus its
    // area's pair plus this, and the rungs are ordered by EFFECTIVE per-turn damage
    // (applyWildSubAreaRamp): a signature that out-hit the rung would flatten the ramp
    // the ladder exists to build. What a signature adds is character, never a tier.
    //
    // minStage climbs with the tier that carries it, so what a creature is worth learning
    // out of matches how deep you had to go to meet it: the same ladder buffer_overflow
    // and rootkit_strike sit on. No lockTurns anywhere here, for the reason fork_bomb's
    // row gives: a stun in an enemy kit spends the PLAYER's turns doing nothing.
    {"screen_tear", "Screen Tear", MoveDef::Kind::Attack, 5, 1,
     "Rips the frame open - the seam leaks {dot} a turn for {dotTurns}.",
     Stage::BootSector, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/0, /*lockTurns=*/0,
     /*dotDamage=*/2, /*dotTurns=*/2},
    {"wild_pointer", "Wild Pointer", MoveDef::Kind::Attack, 6, 1,
     "Blunders into memory nobody was guarding - ignores {pierce}% armor.",
     Stage::BootSector, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/40},
    {"dropped_packet", "Dropped Packet", MoveDef::Kind::Attack, 8, 1,
     "Some of what you send never arrives - takes {stealPower}% of the target's Power.",
     Stage::Process, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/0, /*lockTurns=*/0,
     /*dotDamage=*/0, /*dotTurns=*/0, /*stealPowerPct=*/12},
    {"stale_read", "Stale Read", MoveDef::Kind::Attack, 7, 1,
     "Eats what you left cached - takes {stealDef}% of the target's armor.",
     Stage::Process, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/0, /*lockTurns=*/0,
     /*dotDamage=*/0, /*dotTurns=*/0, /*stealPowerPct=*/0, /*stealDefensePct=*/12},
    {"coil_overrun", "Coil Overrun", MoveDef::Kind::Attack, 22, 2,
     "Coils for {turns} turns, then spills past the end of the buffer.", Stage::Script},
    {"ring_zero", "Ring Zero", MoveDef::Kind::Attack, 10, 1,
     "Surfaces in ring zero and settles in - +{stackPower}% Power a hit, "
     "up to {stackPowerCap}%.",
     Stage::Script, nullptr, /*stackPowerPct=*/8, /*stackPowerCap=*/24},
    // Net-Sea Crossing's pair. Bloatfish's steal is max Health, which fires without a
    // bubble and lasts the rest of the fight.
    {"bundled_extras", "Bundled Extras", MoveDef::Kind::Attack, 8, 1,
     "Installs a few extras you didn't ask for - takes {stealMaxHp}% of the target's "
     "max Health for the fight.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPowerPct=*/0,
     /*stealDefensePct=*/0, /*stealSpeedPct=*/0, /*stealCurrentHpPct=*/0,
     /*stealMaxHpPct=*/8},
    // Trialobite's chains into trial_expired (content_chain_steps.cpp): 6 then 14 averages
    // 10 a turn, ring_zero's rate, so the chain does not out-hit the depth ramp.
    {"free_trial", "Free Trial", MoveDef::Kind::Attack, 6, 1,
     "Free for now - and next turn the trial expires.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     /*shieldPool=*/0, /*trapArm=*/0, 0, 0, 0, 0, /*replicaSpawnPct=*/0, 0, 0,
     /*chainNextId=*/"trial_expired"},
    // Napstorrent Moors' pair. Every single rider a wild can land is already some other
    // signature's, so from here on a signature is a PAIR of riders, and the Moors' boss
    // rider (data_rot's bleed) is left out.
    {"urban_legend", "Urban Legend", MoveDef::Kind::Attack, 8, 1,
     "Grows every time it's told - +{stackPower}% Power a hit up to {stackPowerCap}%, "
     "and ignores {pierce}% armor.",
     Stage::Script, nullptr, /*stackPowerPct=*/6, /*stackPowerCap=*/18, 0, 0,
     /*armorPiercePct=*/25},
    {"fuzz_test", "Fuzz Test", MoveDef::Kind::Attack, 20, 2,
     "Throws junk for {turns} turns until something breaks - takes {stealDef}% of the "
     "target's armor.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPowerPct=*/0,
     /*stealDefensePct=*/10},
    // Castle Rapidscare's pair. Leaves out the max-Health steal the Castle's wild attack
    // already carries (bandwidth_cap) and its boss rider's freeze and bleed (nag_screen).
    // Ambush chains into drag_under (content_chain_steps.cpp).
    {"deallocate", "Deallocate", MoveDef::Kind::Attack, 8, 1,
     "Reclaims whatever you weren't using - takes {stealPower}% of the target's Power "
     "and {stealDef}% of its armor.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPowerPct=*/8,
     /*stealDefensePct=*/8},
    {"ambush", "Ambush", MoveDef::Kind::Attack, 6, 1,
     "Comes up from the moat - ignores {pierce}% armor, and next turn drags you under.",
     Stage::Script, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/30, 0, 0, 0, 0, 0, 0, 0, 0,
     /*shieldPool=*/0, /*trapArm=*/0, 0, 0, 0, 0, /*replicaSpawnPct=*/0, 0, 0,
     /*chainNextId=*/"drag_under"},
    // The Silk Lode's pair. Leaves out the armour strip the Lode's wild attack already
    // carries (snag_line) and its boss rider's scramble (c2_hijack).
    {"unclosable", "Unclosable", MoveDef::Kind::Attack, 6, 1,
     "The X does nothing - venom bleeds {dot} a turn for {dotTurns} turns and saps "
     "{stealPower}% of the target's Power.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/2, /*dotTurns=*/3,
     /*stealPowerPct=*/8},
    {"hollow_out", "Hollow Out", MoveDef::Kind::Attack, 20, 2,
     "Chews for {turns} turns, then the floor gives - takes {stealMaxHp}% of the "
     "target's max Health for the fight.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPowerPct=*/0,
     /*stealDefensePct=*/0, /*stealSpeedPct=*/0, /*stealCurrentHpPct=*/0,
     /*stealMaxHpPct=*/8},
    // The Darkweb Crawl's pair. Leaves out its boss rider's scramble (c2_hijack), which the
    // zone already lays over every fight.
    {"untraceable", "Untraceable", MoveDef::Kind::Attack, 6, 1,
     "Nobody saw who did it - ignores {pierce}% armor and bleeds {dot} a turn for "
     "{dotTurns} turns.",
     Stage::Script, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/25, 0, /*dotDamage=*/2,
     /*dotTurns=*/3},
    {"weaponized", "Weaponized", MoveDef::Kind::Attack, 20, 2,
     "Circles for {turns} turns while the bug goes public, then strikes - ignores "
     "{pierce}% armor.",
     Stage::Script, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/30},
    // The Deepweb Dive's strays (kStrayIds), any of which any nameless thing down there may
    // carry, so the words describe the move and never a body. Leaves out the plain armour
    // strip the dive's wild attack already carries (exit_node).
    // Dangling Hook chains into use_after_free (content_chain_steps.cpp).
    {"out_of_bounds", "Out Of Bounds", MoveDef::Kind::Attack, 6, 1,
     "Lands one past the end - bleeds {dot} a turn for {dotTurns} turns and "
     "takes {stealDef}% of the target's armor.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/2, /*dotTurns=*/3,
     /*stealPowerPct=*/0, /*stealDefensePct=*/8},
    {"null_deref", "Null Deref", MoveDef::Kind::Attack, 6, 1,
     "You reach for something and there is nothing there - takes {stealPower}% of the "
     "target's Power, and {stealMaxHp}% of its max Health for the fight.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPowerPct=*/4,
     /*stealDefensePct=*/0, /*stealSpeedPct=*/0, /*stealCurrentHpPct=*/0,
     /*stealMaxHpPct=*/4},
    {"dangling_pointer", "Dangling Hook", MoveDef::Kind::Attack, 6, 1,
     "Baited with something already gone - takes {stealPower}% of the target's "
     "Power, and next turn it pulls.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPowerPct=*/8, 0, 0, 0, 0,
     /*shieldPool=*/0, /*trapArm=*/0, 0, 0, 0, 0, /*replicaSpawnPct=*/0, 0, 0,
     /*chainNextId=*/"use_after_free"},
    {"memory_leak", "Memory Leak", MoveDef::Kind::Attack, 5, 1,
     "Never gives any of it back - leaks {dot} a turn for {dotTurns} turns and takes "
     "{stealMaxHp}% of the target's max Health for the fight.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/2, /*dotTurns=*/2,
     /*stealPowerPct=*/0, /*stealDefensePct=*/0, /*stealSpeedPct=*/0,
     /*stealCurrentHpPct=*/0, /*stealMaxHpPct=*/4},
    {"cron_job", "Cron Job", MoveDef::Kind::Attack, 20, 2,
     "Runs every {turns} turns whether you are ready or not - +{stackPower}% Power a run, "
     "up to {stackPowerCap}%.",
     Stage::Script, nullptr, /*stackPowerPct=*/8, /*stackPowerCap=*/24},
    {"legacy_code", "Legacy Code", MoveDef::Kind::Attack, 8, 1,
     "Older than anything you wrote to stop it - ignores {pierce}% armor and takes "
     "{stealMaxHp}% of the target's max Health for the fight.",
     Stage::Script, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/25, 0, 0, 0,
     /*stealPowerPct=*/0, /*stealDefensePct=*/0, /*stealSpeedPct=*/0,
     /*stealCurrentHpPct=*/0, /*stealMaxHpPct=*/4},
    {"hull_breach", "Hull Breach", MoveDef::Kind::Attack, 7, 1,
     "Finds the seam and lets the water in - ignores {pierce}% armor and takes {stealDef}% "
     "of what is left.",
     Stage::Script, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/25, 0, 0, 0,
     /*stealPowerPct=*/0, /*stealDefensePct=*/8},
    {"backpressure", "Backpressure", MoveDef::Kind::Attack, 6, 1,
     "Everything sent down here pushes back up - +{stackPower}% Power a hit up to "
     "{stackPowerCap}%, and takes {stealMaxHp}% of the target's max Health for the fight.",
     Stage::Script, nullptr, /*stackPowerPct=*/6, /*stackPowerCap=*/18, 0, 0, 0, 0, 0, 0,
     /*stealPowerPct=*/0, /*stealDefensePct=*/0, /*stealSpeedPct=*/0,
     /*stealCurrentHpPct=*/0, /*stealMaxHpPct=*/4},
    {"crash_dive", "Crash Dive", MoveDef::Kind::Attack, 6, 1,
     "Takes you down with it - takes {stealMaxHp}% of the target's max Health for the "
     "fight, and next turn you find the bottom.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, /*stealMaxHpPct=*/4,
     /*shieldPool=*/0, /*trapArm=*/0, 0, 0, 0, 0, /*replicaSpawnPct=*/0, 0, 0,
     /*chainNextId=*/"core_dump"},
    {"deep_freeze", "Deep Freeze", MoveDef::Kind::Attack, 18, 2,
     "Everything slows down for {turns} turns, then stops - takes {stealPower}% of the "
     "target's Power.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPowerPct=*/8},
    // The Darkweb Crawl's strays, worded for any body as the Dive's are. They leave out the
    // scramble the zone already lays over every fight. Hidden Service chains into no_exit
    // (content_chain_steps.cpp).
    {"persistence", "Persistence", MoveDef::Kind::Attack, 6, 1,
     "Still here after every reboot - +{stackPower}% Power a hit up to {stackPowerCap}%, "
     "and takes {stealDef}% of the target's armor.",
     Stage::Script, nullptr, /*stackPowerPct=*/6, /*stackPowerCap=*/18, 0, 0, 0, 0, 0, 0,
     /*stealPowerPct=*/0, /*stealDefensePct=*/8},
    {"sidejack", "Sidejack", MoveDef::Kind::Attack, 7, 1,
     "Carries on as if it were you - ignores {pierce}% armor and takes {stealPower}% of "
     "the target's Power.",
     Stage::Script, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/25, 0, 0, 0,
     /*stealPowerPct=*/6},
    {"dead_drop", "Dead Drop", MoveDef::Kind::Attack, 7, 1,
     "Left where you were sure to find it - takes {stealDef}% of the target's armor, and "
     "{stealMaxHp}% of its max Health for the fight.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPowerPct=*/0,
     /*stealDefensePct=*/6, /*stealSpeedPct=*/0, /*stealCurrentHpPct=*/0,
     /*stealMaxHpPct=*/4},
    {"heap_spray", "Heap Spray", MoveDef::Kind::Attack, 18, 2,
     "Winds up for {turns} turns, then goes everywhere at once - bleeds {dot} a turn "
     "for {dotTurns} turns.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/3, /*dotTurns=*/3},
    {"peer_to_peer", "Peer To Peer", MoveDef::Kind::Attack, 6, 1,
     "More of it joins in every time - +{stackPower}% Power a hit up to {stackPowerCap}%, "
     "and bleeds {dot} a turn for {dotTurns} turns.",
     Stage::Script, nullptr, /*stackPowerPct=*/6, /*stackPowerCap=*/18, 0, 0, 0, 0,
     /*dotDamage=*/2, /*dotTurns=*/2},
    {"hidden_service", "Hidden Service", MoveDef::Kind::Attack, 6, 1,
     "You are further in than you think - takes {stealDef}% of the target's armor, and "
     "next turn there is no way out.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, 0, /*stealDefensePct=*/8, 0, 0, 0,
     /*shieldPool=*/0, /*trapArm=*/0, 0, 0, 0, 0, /*replicaSpawnPct=*/0, 0, 0,
     /*chainNextId=*/"no_exit"},
    {"skimmer", "Skimmer", MoveDef::Kind::Attack, 6, 1,
     "A little off the top of every swipe - takes {stealPower}% of the target's Power, and "
     "+{stackPower}% Power a hit up to {stackPowerCap}%.",
     Stage::Script, nullptr, /*stackPowerPct=*/6, /*stackPowerCap=*/18, 0, 0, 0, 0, 0, 0,
     /*stealPowerPct=*/4},
    {"data_broker", "Data Broker", MoveDef::Kind::Attack, 6, 1,
     "Puts everything you have up for sale - bleeds {dot} a turn for {dotTurns} turns, and "
     "next turn somebody buys.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/2, /*dotTurns=*/2, 0, 0, 0, 0, 0,
     /*shieldPool=*/0, /*trapArm=*/0, 0, 0, 0, 0, /*replicaSpawnPct=*/0, 0, 0,
     /*chainNextId=*/"highest_bidder"},
    {"audit_trail", "Audit Trail", MoveDef::Kind::Attack, 6, 1,
     "Every step you took is written down - +{stackPower}% Power a hit up to "
     "{stackPowerCap}%, and next turn it catches up.",
     Stage::Script, nullptr, /*stackPowerPct=*/6, /*stackPowerCap=*/18, 0, 0, 0, 0, 0, 0, 0,
     0, 0, 0, 0,
     /*shieldPool=*/0, /*trapArm=*/0, 0, 0, 0, 0, /*replicaSpawnPct=*/0, 0, 0,
     /*chainNextId=*/"cornered"},
    {"exit_scam", "Exit Scam", MoveDef::Kind::Attack, 18, 2,
     "Earns your trust for {turns} turns, then leaves with everything - and the turn after "
     "that you notice what is missing.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     /*shieldPool=*/0, /*trapArm=*/0, 0, 0, 0, 0, /*replicaSpawnPct=*/0, 0, 0,
     /*chainNextId=*/"rug_pull"},

    // --- Metamorphic LINE moves -------------------------------------------------
    // line = "metamorphic". None of these casts itself: each rolls a move out of the
    // generic roster of its own KIND plus the two lines it names (Combat::resolveTurn via
    // wildPick), and the pet keeps whatever passive a borrowed row brings with it. The
    // pair is the only thing an operator tailors about a wildcard, which is what makes
    // nine rows worth owning separately instead of one row worth equipping four times.
    //
    // Every ATTACK pair appears once (six of them across the four other lines), and the
    // DEFEND rows pair only lines that HAVE a defend track. Phishing's defence is its
    // Obfuscation pool, authored on rows the shared roster already reaches, so a Defend
    // wildcard naming it would name a line with nothing of that kind to give and quietly
    // hand its whole weight back to generic.
    //
    // Power is 0 on all nine (see wildRow): what a cast is worth is whatever it rolled.
    wildRow("instruction_swap", "Instruction Swap", MoveDef::Kind::Attack,
            "Swaps in an instruction it saw somewhere else - a random Ransomware or "
            "Trojan attack, or one from the common pool.",
            Stage::Process, "ransomware", "trojan"),
    wildRow("register_rename", "Register Rename", MoveDef::Kind::Attack,
            "Same operation, different register - a random Phishing or Worm attack, or "
            "one from the common pool.",
            Stage::Process, "phishing", "worm"),
    wildRow("junk_insertion", "Junk Insertion", MoveDef::Kind::Attack,
            "Pads itself with something borrowed until nothing matches - a random "
            "Ransomware or Worm attack, or one from the common pool.",
            Stage::Script, "ransomware", "worm"),
    wildRow("subroutine_shuffle", "Subroutine Shuffle", MoveDef::Kind::Attack,
            "Reorders itself mid-run - a random Phishing or Trojan attack, or one from "
            "the common pool.",
            Stage::Script, "phishing", "trojan"),
    wildRow("permutation_pass", "Permutation Pass", MoveDef::Kind::Attack,
            "Rewrites every line and means the same thing - a random Ransomware or "
            "Phishing attack, or one from the common pool.",
            Stage::Daemon, "ransomware", "phishing"),
    wildRow("entry_point_swap", "Entry-Point Swap", MoveDef::Kind::Attack,
            "Starts somewhere nobody was watching - a random Trojan or Worm attack, or "
            "one from the common pool.",
            Stage::Daemon, "trojan", "worm"),
    wildRow("signature_drift", "Signature Drift", MoveDef::Kind::Defend,
            "Drifts out from under its own signature - a random Ransomware or Trojan "
            "defence, or one from the common pool.",
            Stage::Process, "ransomware", "trojan"),
    wildRow("decoy_rewrite", "Decoy Rewrite", MoveDef::Kind::Defend,
            "Rewrites the part they are looking at - a random Ransomware or Worm "
            "defence, or one from the common pool.",
            Stage::Script, "ransomware", "worm"),
    wildRow("shell_recompile", "Shell Recompile", MoveDef::Kind::Defend,
            "Builds a new shell out of whatever compiled - a random Trojan or Worm "
            "defence, or one from the common pool.",
            Stage::Daemon, "trojan", "worm"),

    // --- Ransomware LINE moves ---------
    // line = "ransomware" → only Ransomware pets can learn/equip these. Lockout track
    // (attack, single-turn) stacks the caster's Power on landing; Cipher track (defend)
    // stacks the caster's Defense on cast. Fields after minStage: line, stackPowerPct,
    // stackPowerCap, stackDefensePct, stackDefenseCap, armorPiercePct. The line NEVER
    // heals (a hard identity pillar): no restore effect appears on any row here.
    // The track's comparison is the roster's PLAIN swings, since a Lockout row carries no
    // rider but its own ramp: Packet Storm 12 (BootSector), Buffer Overflow 20 (Script),
    // Rootkit Strike 24 (Daemon). It shipped tying two of them. A line-exclusive Process
    // row worth exactly the generic every hatchling can field, and a Script row worth
    // exactly the generic apex drop, so the ramp was the whole of what the line was paid,
    // and the ramp is small early. Each row now opens a rung above the generic it is read
    // against and the caps climb with it, so the ramp is a second reason to equip the row
    // rather than the only one.
    //
    // The Lockout ladder runs INVERTED, like the Cipher one below and for the same kind of
    // reason: the stack is one pile shared by every row, and a row stops adding once the
    // pile reaches ITS cap. So the shallow row climbs in small steps to the highest
    // ceiling and the deep row gets there fast but stops low: the hatchling's move is the
    // one that keeps a Daemon getting angrier, and a kit carrying both pays for it.
    //
    // The shallow rows also CASH the ransom (MoveDef::ransomCashPct): they hit for a share
    // of the live pool on top of their power, the shallowest for the most. A low row's power
    // cannot keep up at Daemon on its own, but the pool it cashes grows with whatever is
    // hitting the pet, so it keeps a job the stage does not take away. MBR Wipe answers
    // armour instead, and needs no help.
    lockoutRow("payload_drop", "Payload Drop", 14,
               "Drops a payload, and the ransom with it - +{cash}% of the held pool; "
               "+{stackPower}% Power on landing (to +{stackPowerCap}%).",
               Stage::Process, /*stackPowerPct=*/8, /*stackPowerCap=*/72,
               /*armorPiercePct=*/0, /*ransomCashPct=*/150),
    lockoutRow("double_extortion", "Double Extortion", 24,
               "Encrypt AND leak - +{cash}% of the held pool; +{stackPower}% Power on "
               "landing (to +{stackPowerCap}%).",
               Stage::Script, /*stackPowerPct=*/12, /*stackPowerCap=*/48,
               /*armorPiercePct=*/0, /*ransomCashPct=*/75),
    lockoutRow("mbr_wipe", "MBR Wipe", 30,
               "Overwrites the boot sector. Ignores {pierce}% armor; +{stackPower}% Power "
               "(to +{stackPowerCap}%).",
               Stage::Daemon, /*stackPowerPct=*/18, /*stackPowerCap=*/36,
               /*armorPiercePct=*/50, /*ransomCashPct=*/0),
    // The Cipher ladder runs INVERTED, and the reason is the seizure (RansomSeizure): a
    // full wall is what lets a brace take the attack that hits it, so where a row's CAP
    // sits decides how soon that row can do the line's real job. The deep row therefore
    // caps LOW in one big step: it is finished the moment it is cast, and finished is the
    // point. The shallow row climbs in small steps to a much higher ceiling: slower to
    // arm anything, but the wall it eventually builds is far bigger, and a seized move
    // hits for the wall behind it. So the beginner's row is the long game and the
    // endgame's row is the fast one, which is the opposite of how a ladder usually reads
    // and exactly right here.
    //
    // A Cipher row's BRACE is read against the generic braces unlocking beside it: Null
    // Route 18 (Process), Cert Spoof 26 / Captcha Gate 38 (Script), Sheet Web 42 / Onion
    // Layer 48 (Daemon). It shipped under every one of them AND without the tempo refund
    // those rows carry (MoveDef::speedRefundPct is 0 on any Defend that also does something
    // else), so the stack was paying for two disadvantages rather than one. Each row now
    // braces at the low end of its stage's generic band: still under the biggest wall, and
    // still refund-free, but a real brace with the line's ratchet on top of it.
    //
    // Every Cipher cast also ARMS the ransom (cipherRow): the next hit is held rather than
    // rolled for. That is the kit's loop: brace, get hit, hold the grudge, and the held
    // pool works the pet up on every cast after (kRansomBracePowerPctByStage). Each cast
    // also DEMANDS a share of that pool straight off the opponent, the shallow row the
    // most, so a body built mostly of Cipher slots still hurts on the turns it braces.
    cipherRow("aes_lockbox", "AES Lockbox", 18,
              "Encrypts a brace, arms the ransom and demands {cash}% of the held pool. "
              "+{stackDef} DEF on cast (to +{stackDefCap}).",
              Stage::Process, /*stackDefensePct=*/12, /*stackDefenseCap=*/96,
              /*ransomCashPct=*/75),
    cipherRow("rsa_vault", "RSA Vault", 28,
              "Seals the AES key, arms the ransom and demands {cash}% of the held pool. "
              "+{stackDef} DEF on cast (to +{stackDefCap}).",
              Stage::Script, /*stackDefensePct=*/18, /*stackDefenseCap=*/54,
              /*ransomCashPct=*/50),
    cipherRow("full_disk_encryption", "Full-Disk Encryption", 40,
              "Locks the whole drive, arms the ransom and demands {cash}% of the held pool. "
              "+{stackDef} DEF on cast (to +{stackDefCap}).",
              Stage::Daemon, /*stackDefensePct=*/25, /*stackDefenseCap=*/25,
              /*ransomCashPct=*/30),

    // Phishing LINE moves -------------------------
    // line = "phishing" → only Phishing pets can learn/equip these.
    // Obfuscation track: shieldPool=1 → these POOL into a second health bar (shieldHp)
    // that stacks on recast and pops when overrun, not the one-shot guard brace. Fields
    // after line: stackPowerPct, stackPowerCap, stackDefensePct, stackDefenseCap,
    // armorPiercePct, lockTurns, dotDamage, dotTurns, stealPowerPct, stealDefensePct,
    // stealSpeedPct, stealCurrentHpPct, stealMaxHpPct, shieldPool (defs.h has the
    // per-field detail).
    // stealPowerPct: a landed hit always siphons this of the target's CURRENT attack
    // power. stealSpeedPct/stealCurrentHpPct only fire while THIS move's caster has an
    // Obfuscation bubble up (shieldHp > 0, cast via spoof_bubble/proxy_shell/
    // bathyspoof). The "Perfect Bite" passive (content_passives.h, Combat::
    // applyEffect) then has a stage-scaled chance to double whichever of the two lands.
    // WHAT A POOL IS WORTH BEYOND THE NUMBER: a hit the pool covers ENTIRELY lands none of
    // its riders either (no stun, no scramble, no DoT), because the rider rode on damage
    // the pool ate (Combat::applyOnHitRiders). That is not on the effect line (the budget
    // will not carry it), so it is a thing a player finds out, and it is most of why a deep
    // pool beats a brace of the same size against a rider kit. The counter is the PURE
    // RIDER band below: a cast with no damage has nothing for a bubble to eat.
    //
    // The Obfuscation ladder is a decoy that learns to bite. The first rung is pure
    // padding; the second trades depth for POISONED DATA: read the decoy and something in
    // it reads back, which is the line's conversion from defence into damage and the one
    // that sits where a defend-heavy pet will actually hold it; the third does both
    // properly. A retaliation DoT passes no cut, brace, pool or hit cap, so it stays small.
    // The pool numbers are read against the same-stage generic braces (Null Route 18, Cert
    // Spoof 26, Onion Layer 48) with one adjustment in the line's favour: a pool STACKS on
    // recast and carries between turns where a brace is spent on one hit, so it is worth
    // more per point and belongs under them. The first rung shipped at 8, which a Process
    // wild's opening swing popped outright: the bubble that gates Perfect Bite and the
    // frenzy was, at that rung, never actually up on the pet's own turn.
    poolRow("spoof_bubble", "Spoof-Bubble", 12,
            "A decoy identity that soaks {power} damage before it pops.",
            Stage::Process, /*retaliateDot=*/0, /*retaliateTurns=*/0),
    poolRow("proxy_shell", "Proxy-Shell", 17,
            "A thinner false front, salted - {power}-damage pool, and reading it costs "
            "{dot}/turn for {dotTurns}.",
            Stage::Script, /*retaliateDot=*/5, /*retaliateTurns=*/2),
    poolRow("bathyspoof", "Bathyspoof", 32,
            "The deepest buried identity - a {power}-damage shield, salted at "
            "{dot}/turn for {dotTurns}.",
            Stage::Daemon, /*retaliateDot=*/8, /*retaliateTurns=*/3),
    // The LURE half of the line's two-beat hunt: it bites small, takes what it came for,
    // and hands the slot to its strike step (content_chain_steps.cpp) for the next turn.
    // Both turns are real casts: the track used to spend its first turn winding up,
    // which cost it more than every siphon here was worth.
    //
    // stealMaxHpPct is the lure's signature take, and it is the one steal that keeps
    // paying: the pool MOVES (combat.cpp), so a landed lure hands the pet a bigger tank
    // for the rest of the fight, which the frenzy heal is then able to fill. The volatile
    // pair (speed + current Health) stays bubble-gated as it always was: a separate
    // bargain from the chain, and one that still asks for the shield first.
    {"smish_hook", "Smish-Hook", MoveDef::Kind::Attack, 6, 1,
     "Sprays a lure - takes {stealMaxHp}% of the target's max Health, siphons "
     "power, and mid-bite drains {stealHp}% Health and {stealSpeed}% speed.",
     Stage::Process, "phishing", 0, 0, 0, 0, 0, 0, 0, 0, /*stealPowerPct=*/8,
     /*stealDefensePct=*/0, /*stealSpeedPct=*/6, /*stealCurrentHpPct=*/6,
     /*stealMaxHpPct=*/6, /*shieldPool=*/0, /*trapArm=*/0, 0, 0, 0, 0,
     /*replicaSpawnPct=*/0, 0, 0, /*chainNextId=*/"smish_strike"},
    {"spear_strike", "Spear-Strike", MoveDef::Kind::Attack, 8, 1,
     "Picks one mark - takes {stealMaxHp}% of its max Health, siphons {stealPower}% "
     "and mid-bite drains {stealHp}% Health and {stealSpeed}% speed.",
     Stage::Script, "phishing", 0, 0, 0, 0, 0, 0, 0, 0, /*stealPowerPct=*/16,
     /*stealDefensePct=*/0, /*stealSpeedPct=*/8, /*stealCurrentHpPct=*/4,
     /*stealMaxHpPct=*/10, /*shieldPool=*/0, /*trapArm=*/0, 0, 0, 0, 0,
     /*replicaSpawnPct=*/0, 0, 0, /*chainNextId=*/"spear_run"},
    {"whaling_harpoon", "Whaling-Harpoon", MoveDef::Kind::Attack, 10, 1,
     "Sets into the biggest catch - takes {stealMaxHp}% of its max Health, siphons "
     "{stealPower}% power, and mid-bite drains {stealHp}% Health and {stealSpeed}% speed.",
     Stage::Daemon, "phishing", 0, 0, 0, 0, 0, 0, 0, 0, /*stealPowerPct=*/26,
     /*stealDefensePct=*/0, /*stealSpeedPct=*/16, /*stealCurrentHpPct=*/8,
     /*stealMaxHpPct=*/14, /*shieldPool=*/0, /*trapArm=*/0, 0, 0, 0, 0,
     /*replicaSpawnPct=*/0, 0, 0, /*chainNextId=*/"harpoon_haul"},

    // --- Trojan LINE moves -------------------------
    // line = "trojan" → only Trojan pets (Keyloggerhead + its Daemon) can learn/equip.
    // Attacks strike from "already inside": armorPiercePct = 100, so they ignore ALL of
    // the target's defense (DEF rating + brace). Defends ARM a trap (trapArm=1) that fires on
    // the enemy's next hit (evasion + rebound + armor-rot), and feeds the
    // Execution-Override passive. Fields after minStage/line: stackPowerPct, stackPowerCap,
    // stackDefensePct, stackDefenseCap, armorPiercePct, lockTurns, dotDamage, dotTurns,
    // stealPowerPct, stealDefensePct, stealSpeedPct, stealCurrentHpPct, stealMaxHpPct,
    // shieldPool, trapArm, trapEvasionPct, trapReboundPct, trapArmorRot, trapPassiveBonusPct.
    // Magnitudes scale by stage; the line never heals: evasion is its survival tool.
    // Pierce is the one rider the GENERIC roster also sells at full strength, so this track
    // is the roster's closest comparison and it shipped losing it. Backdoor Knock (generic,
    // Process) pierces 100% AND freezes a turn for 9 power against Backdoor-Breach's 12;
    // Crack The Keys (generic, Script) was power 20 at pierce 100: the same two numbers as
    // Payload-Puncture, so the line row and the boss drop were the identical move. A row
    // only the line can field has to be worth more than the row anyone can be taught, so
    // each now sits a clear step over the generic that matches it (16 / 26 / 34 against
    // Backdoor Knock 9, Crack The Keys 20, and (at Daemon, where nothing generic pierces
    // in full outside the banner's own Legion 30) Wild Card's 22 at pierce 60).
    {"backdoor_breach", "Backdoor-Breach", MoveDef::Kind::Attack, 16, 1,
     "Strikes from inside - ignores {pierce}% of armor.", Stage::Process,
     "trojan", 0, 0, 0, 0, /*armorPiercePct=*/100},
    {"payload_puncture", "Payload-Puncture", MoveDef::Kind::Attack, 26, 1,
     "Detonates past every defence - ignores {pierce}% of armor.", Stage::Script,
     "trojan", 0, 0, 0, 0, /*armorPiercePct=*/100},
    {"rootkit_rupture", "Rootkit-Rupture", MoveDef::Kind::Attack, 34, 1,
     "Ruptures from ring 0 - ignores {pierce}% of armor.", Stage::Daemon,
     "trojan", 0, 0, 0, 0, /*armorPiercePct=*/100},
    // Held traps also feed the Execution-Override hijack chance, so each names the
    // bonus it contributes ({trapBonus}) alongside what it does on its own.
    {"logic_bomb", "Logic-Bomb", MoveDef::Kind::Defend, 0, 1,
     "Arms a trap: evades {evade}%, reflects {rebound}%, rots {armorRot} DEF, "
     "+{trapBonus}% override chance.", Stage::Process,
     "trojan", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     /*trapArm=*/1, /*evasion=*/20, /*rebound=*/40, /*armorRot=*/12, /*passiveBonus=*/10},
    {"sandbox_snare", "Sandbox-Snare", MoveDef::Kind::Defend, 0, 1,
     "A deeper trap: evades {evade}%, reflects {rebound}%, rots {armorRot} DEF, "
     "+{trapBonus}% override chance.", Stage::Script,
     "trojan", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     /*trapArm=*/1, /*evasion=*/30, /*rebound=*/50, /*armorRot=*/20, /*passiveBonus=*/15},
    {"killswitch", "Killswitch", MoveDef::Kind::Defend, 0, 1,
     "The deadliest trap: evades {evade}%, reflects {rebound}%, rots {armorRot} "
     "DEF, +{trapBonus}% override chance.", Stage::Daemon,
     "trojan", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     /*trapArm=*/1, /*evasion=*/45, /*rebound=*/60, /*armorRot=*/30, /*passiveBonus=*/20},

    // --- Worm LINE moves -------------------------
    // line = "worm" → only Worm pets can learn/equip. The line does not fight with its
    // moves, it fights with the BOARD they build: every row's own `power` is the lowest
    // on any line's track, and the damage arrives from the attacking copies piling onto
    // each swing (Combat::applyEffect, wormReplicaDamage). Fields after minStage/line
    // run to replicaSpawnPct, replicaPowerPct, replicaHealthPct (defs.h), with the 19
    // untouched effect fields between zeroed.
    //
    // The two tracks are deliberately asymmetric. An ATTACK rolls for its copy: the
    // swing still lands if the roll misses, so replication is the bonus. A DEFEND is
    // certain, because a defender IS the move; the row keeps a real `power` only so the
    // turn still braces when every replication slot is already full.
    // The floor sits above Quick Jab's 6, the innate default a pet casts out of an empty
    // slot: at or under it, the line's own opening attack would be worth equipping only
    // for the roll attached to it. The track is still the lowest on any line (8/11/15
    // against Ransomware's 14/24/30), because the damage is meant to arrive from the board.
    // replicaPowerPct is a share of THIS power, so the copies rise with it, and it runs
    // INVERTED down the ladder, like the Ransomware tracks: the shallow row's copies are
    // worth the biggest share of its small hit, so a Daemon's early row still puts a copy on
    // the board that keeps pace with the deep one's.
    {"mass_mailer", "Mass-Mailer", MoveDef::Kind::Attack, 8, 1,
     "Mails itself everywhere - {replicaChance}% chance to spawn a copy worth "
     "{replicaPower}%, per defender standing.",
     Stage::Process, "worm", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     /*replicaSpawnPct=*/50, /*replicaPowerPct=*/150},
    {"subnet_sweep", "Subnet-Sweep", MoveDef::Kind::Attack, 11, 1,
     "Sweeps the whole subnet - {replicaChance}% chance to spawn a copy worth "
     "{replicaPower}%, per defender standing.",
     Stage::Script, "worm", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     /*replicaSpawnPct=*/60, /*replicaPowerPct=*/110},
    {"slammer_burst", "Slammer-Burst", MoveDef::Kind::Attack, 15, 1,
     "Saturates every link at once - {replicaChance}% chance to spawn a copy worth "
     "{replicaPower}%, per defender standing.",
     Stage::Daemon, "worm", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     /*replicaSpawnPct=*/70, /*replicaPowerPct=*/80},
    // The Defend rows' own `power` is the full-slots fallback, so it is what the turn is
    // worth on the one cast that cannot spawn: it is read against the same-stage generic
    // braces like the Cipher rows are, at the bottom of the band.
    {"host_squat", "Host-Squat", MoveDef::Kind::Defend, 13, 1,
     "Parks a copy in the way - a body worth {replicaHealth}% Health per copy out. "
     "Braces {power} when the slots are full.",
     Stage::Process, "worm", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     /*replicaSpawnPct=*/100, /*replicaPowerPct=*/0, /*replicaHealthPct=*/20},
    {"swarm_wall", "Swarm-Wall", MoveDef::Kind::Defend, 19, 1,
     "Stacks the copies into a wall - {replicaHealth}% Health per copy out; braces "
     "{power} when slots are full.",
     Stage::Script, "worm", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     /*replicaSpawnPct=*/100, /*replicaPowerPct=*/0, /*replicaHealthPct=*/25},
    {"botnet_bulwark", "Botnet-Bulwark", MoveDef::Kind::Defend, 25, 1,
     "The whole swarm takes the hit - {replicaHealth}% Health per copy out; braces "
     "{power} when slots are full.",
     Stage::Daemon, "worm", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     /*replicaSpawnPct=*/100, /*replicaPowerPct=*/0, /*replicaHealthPct=*/30},

    // --- The PURE RIDER band. One per line ----------------------------------------
    // Power 0 on every row (riderRow), which is what lets the effect past a pool, a
    // mirror, a trap or a swarm (the PURE RIDER rule, defs.h): the caster trades the
    // whole turn's damage for an effect no defence can stand in front of. They are the
    // low-economy answer to a stacked defence, and the Metamorphic line reaches all four
    // through its wildcard pairs rather than owning a fifth.
    //
    // A stun's worth is counted in turns, so it keeps its value at every stage and opens
    // early, except Phishing's, whose Process and Script bodies have one Attack slot, where
    // a pure rider would be the pet's only way to deal damage at all. A DoT rider STACKS on
    // recast (stackDot, combat.cpp), so its per-turn number starts low: the row is a ramp
    // the caster builds over the fight, not one big plant.
    // The Worm's row is only pure on an empty board: attacking copies pile onto every
    // swing (wormReplicaDamage), so with them out it is a hit like any other.
    // Screen Locker also arms the ransom, so the first swing out of the freeze is held, and
    // spends its turn working the pet up the way a brace does: the line's pure rider
    // feeds and reads its pool like the rest of the kit.
    riderRow("screen_locker", "Screen Locker",
             "Encrypts nothing and takes nothing - locks the screen for {lock} turns, and "
             "arms the ransom.",
             Stage::Process, "ransomware", /*lockTurns=*/4, /*dotDamage=*/0, /*dotTurns=*/0,
             /*armsRansom=*/true),
    riderRow("vish_hold", "Vish-Hold",
             "Calls the mark and keeps them on hold - frozen for {lock} turns.",
             Stage::Daemon, "phishing", /*lockTurns=*/3, /*dotDamage=*/0, /*dotTurns=*/0),
    riderRow("sleeper_dropper", "Sleeper-Dropper",
             "Leaves another payload behind and walks away - +{dot} a turn, for {dotTurns}.",
             Stage::Script, "trojan", /*lockTurns=*/0, /*dotDamage=*/4, /*dotTurns=*/6),
    riderRow("cycle_leech", "Cycle-Leech",
             "Eats more of the host's idle cycles - +{dot} a turn, for {dotTurns}.",
             Stage::Script, "worm", /*lockTurns=*/0, /*dotDamage=*/3, /*dotTurns=*/6),

    // --- The THREAT moves (Watchdog / Faraday counter these) -----------------------
    // Generic ENEMY-flavoured attacks that carry a rider (lockTurns / dot*). Each is an
    // AreaDef::apexThreatMoveId, debuting on the signature boss of the area whose own loot
    // table pays out its counter-mod, and, like every move an enemy carries, LEARNABLE by
    // beating the thing that swung it (Game::rollEnemyMoveDrop). Fields after
    // armorPiercePct(0): lockTurns, dotDamage, dotTurns.
    {"system_hang", "System Hang", MoveDef::Kind::Attack, 10, 1,
     "A hit that freezes the target for {lock} turns.", Stage::BootSector,
     nullptr, 0, 0, 0, 0, 0, /*lockTurns=*/2, /*dot=*/0, 0},
    {"data_rot", "Data Rot", MoveDef::Kind::Attack, 6, 1,
     "A hit that corrupts - {dot} damage/turn for {dotTurns} turns.", Stage::BootSector,
     nullptr, 0, 0, 0, 0, 0, /*lockTurns=*/0, /*dotDamage=*/5, /*dotTurns=*/3},
    // The Net-Sea's apex (THE GREEN BUTTON) wields the STUN rider the Bayou debuted,
    // one turn longer: the fake download button doesn't corrupt anything, it just takes
    // the next few turns away from you. So the Net-Sea's own pool re-stocks Watchdog
    // Timer rather than paying out a third counter: a longer freeze is still a freeze,
    // and the mod clamps any of them to one turn.
    {"decoy_download", "Decoy Download", MoveDef::Kind::Attack, 8, 1,
     "The button that wasn't the button - frozen for {lock} turns.", Stage::BootSector,
     nullptr, 0, 0, 0, 0, 0, /*lockTurns=*/3, /*dot=*/0, 0},
    // Castle Rapidscare's apex carries BOTH riders at once: the keep asks for the two
    // counters the earlier areas handed out separately, and re-stocks them in its own
    // mod pool for a player who never rolled one.
    {"nag_screen", "Nag Screen", MoveDef::Kind::Attack, 8, 1,
     "A modal you can't dismiss - frozen {lock} turn, then {dot} damage/turn for "
     "{dotTurns} turns.", Stage::BootSector,
     nullptr, 0, 0, 0, 0, 0, /*lockTurns=*/1, /*dotDamage=*/6, /*dotTurns=*/3},

    // === THE BOSS POOL: one move per boss, learned by beating the boss that swings it ==
    //
    // Generic (line = nullptr), so any pet can be taught any of them. Each is named by
    // exactly one boss's AreaDef::subBosses[].teaches (or its area's areaBossMoveId), which
    // is what makes it findable at all: drops come from the defeated enemy's kit, so a move
    // no boss carries cannot be earned. test_every_generic_move_is_carried holds that line.
    //
    // These are NICHE-first, not ladder-first: the rows do not sort by power, because what
    // they are for is giving a build something it could not do before. Two engine facts
    // make the extremes real rather than decorative:
    //
    //   * The STUN and DoT riders fire on any landed cast, damage or not (combat.cpp's
    //     applyEffect), only the steal track is gated on dmg > 0. So a ~0-power move with
    //     a big rider is a working move, not a wasted turn: pure control, no impact.
    //   * A hit whose PRE-mitigation damage was non-zero is floored at 1 (the minimum
    //     penetration rule in Combat::applyEffect). So a low-power shred lands through any
    //     wall however braced the target is: the shred is the payload, the damage the
    //     delivery.
    //
    // Nothing here goes below power 3: `power * powerMultPct / 100` is what the floor tests,
    // and a Good-branch pet's softer multiplier truncates 1 and 2 to zero, which would take
    // the steal track down with it.
    //
    // Fields after minStage: line, stackPowerPct, stackPowerCap, stackDefensePct,
    // stackDefenseCap, armorPiercePct, lockTurns, dotDamage, dotTurns, stealPowerPct,
    // stealDefensePct, ... (defs.h). The stack*/shieldPool/trap*/replica* fields and
    // stealPowerPct stay ZERO on every row here: each belongs to a LINE's identity, and
    // stealPowerPct additionally feeds the Phishing frenzy combo on any move that carries
    // it, which a generic move must not do.

    // --- Citrus Circuit ------------------------------------------------------------
    {"fake_seed", "Fake Seed", MoveDef::Kind::Attack, 3, 1,
     "It isn't what the filename said - strips {stealDef}% of the target's armor.",
     Stage::BootSector, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPower=*/0,
     /*stealDefensePct=*/25},
    {"stall_loop", "Stall Loop", MoveDef::Kind::Attack, 3, 1,
     "Hangs the target for {lock} turn. Hits for almost nothing - the turn is the point.",
     Stage::Process, nullptr, 0, 0, 0, 0, 0, /*lockTurns=*/1},
    {"infinite_loop", "Infinite Loop", MoveDef::Kind::Attack, 3, 1,
     "Never terminates - {dot} damage/turn for {dotTurns} turns, the longest rot there is.",
     Stage::Process, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/5, /*dotTurns=*/6},
    {"shared_folder", "Shared Folder", MoveDef::Kind::Attack, 4, 1,
     "Everything in the folder at once - {dot} damage/turn for {dotTurns} turns, and "
     "strips {stealDef}% armor.",
     Stage::BootSector, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/3, /*dotTurns=*/3,
     /*stealPower=*/0, /*stealDefensePct=*/15},
    {"toll_charge", "Toll Charge", MoveDef::Kind::Attack, 6, 1,
     "Bills by the minute - takes {stealMaxHp}% of the target's max Health for the fight.",
     Stage::Process, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPower=*/0, /*stealDef=*/0,
     /*stealSpeed=*/0, /*stealHp=*/0, /*stealMaxHpPct=*/8},
    {"helper_monkey", "Helper Monkey", MoveDef::Kind::Attack, 5, 1,
     "Won't be dismissed - freezes {lock} turn AND rots {dot}/turn for {dotTurns} turns.",
     Stage::Process, nullptr, 0, 0, 0, 0, 0, /*lockTurns=*/1, /*dotDamage=*/4,
     /*dotTurns=*/3},

    // --- The Pirate Bayou: the cracking area, so ARMOR PIERCE is its family --------
    {"remote_handle", "Remote Handle", MoveDef::Kind::Attack, 10, 1,
     "Drives it from somewhere else - ignores {pierce}% of armor.", Stage::Process,
     nullptr, 0, 0, 0, 0, /*armorPiercePct=*/25},
    {"seed_leech", "Seed Leech", MoveDef::Kind::Attack, 5, 1,
     "Takes and never gives - {stealMaxHp}% of the target's max Health, for the fight.",
     Stage::Process, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPower=*/0, /*stealDef=*/0,
     /*stealSpeed=*/0, /*stealHp=*/0, /*stealMaxHpPct=*/15},
    {"keygen_cut", "Keygen Cut", MoveDef::Kind::Attack, 14, 1,
     "Generates the key rather than asking - ignores {pierce}% of armor.", Stage::Process,
     nullptr, 0, 0, 0, 0, /*armorPiercePct=*/50},
    {"nuked_release", "Nuked Release", MoveDef::Kind::Attack, 8, 1,
     "Dumps a bad rip - {dot} damage/turn for {dotTurns}, and the nuke follows.",
     Stage::Process, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/0, /*lockTurns=*/0,
     /*dotDamage=*/6, /*dotTurns=*/3, 0, 0, 0, 0, /*stealMaxHpPct=*/0,
     /*shieldPool=*/0, /*trapArm=*/0, 0, 0, 0, 0, /*replicaSpawnPct=*/0, 0, 0,
     /*chainNextId=*/"scene_nuke"},
    {"backdoor_knock", "Backdoor Knock", MoveDef::Kind::Attack, 9, 1,
     "Already had a key - ignores ALL {pierce}% armor and freezes {lock} turn.",
     Stage::Process, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/100, /*lockTurns=*/1},
    {"crack_the_keys", "Crack The Keys", MoveDef::Kind::Attack, 20, 1,
     "No wall was ever the problem - ignores ALL {pierce}% of armor.", Stage::Script,
     nullptr, 0, 0, 0, 0, /*armorPiercePct=*/100},

    // --- Net-Sea Crossing: everything here arrives attached to something else ------
    {"bundle_wrap", "Bundle Wrap", MoveDef::Kind::Attack, 7, 1,
     "Three things you didn't ask for - {dot}/turn for {dotTurns} turns and "
     "{stealMaxHp}% of max Health.",
     Stage::Process, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/3, /*dotTurns=*/3,
     /*stealPower=*/0, /*stealDef=*/0, /*stealSpeed=*/0, /*stealHp=*/0,
     /*stealMaxHpPct=*/10},
    {"popup_storm", "Pop-Up Storm", MoveDef::Kind::Attack, 3, 1,
     "They keep opening - {dot} damage/turn for {dotTurns} turns.", Stage::Script,
     nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/9, /*dotTurns=*/5},
    braceRow("cert_spoof", "Cert Spoof", 26,
             "Wears a certificate that isn't its own - braces {power}; your next move "
             "waits {refund}% less.",
             Stage::Script, /*speedRefundPct=*/45),
    {"fake_codec", "Fake Codec", MoveDef::Kind::Attack, 8, 1,
     "The video was never a video - frozen for {lock} turns.", Stage::Process,
     nullptr, 0, 0, 0, 0, 0, /*lockTurns=*/2},
    {"mirror_click", "Mirror Click", MoveDef::Kind::Attack, 3, 1,
     "The other download button - strips {stealDef}% of the target's armor.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPower=*/0,
     /*stealDefensePct=*/60},
    {"toolbar_convoy", "Toolbar Convoy", MoveDef::Kind::Attack, 6, 1,
     "Arrives in a stack - {dot}/turn for {dotTurns}, strips {stealDef}% armor, takes "
     "{stealMaxHp}% max Health.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/5, /*dotTurns=*/3,
     /*stealPower=*/0, /*stealDefensePct=*/30, /*stealSpeed=*/0, /*stealHp=*/0,
     /*stealMaxHpPct=*/6},

    // --- Napstorrent Moors ---------------------------------------------------------
    {"admin_reversal", "Admin Reversal", MoveDef::Kind::Attack, 4, 1,
     "Reads the privilege backwards - strips ALL {stealDef}% of the target's armor.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPower=*/0,
     /*stealDefensePct=*/100},
    {"mail_storm", "Mail Storm", MoveDef::Kind::Attack, 38, 1,
     "Mails itself to everyone at once. No rider, no wind-up - just the biggest swing.",
     Stage::Script},
    {"self_reference", "Self-Reference", MoveDef::Kind::Attack, 12, 1,
     "A copy that describes how to copy it - {dot} damage/turn for {dotTurns} turns.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/8, /*dotTurns=*/4},
    braceRow("evade_trace", "Evade Trace", 32,
             "Catch it if you can - braces {power}; your next move waits {refund}% less.",
             Stage::Script, /*speedRefundPct=*/40),
    {"attachment_bait", "Attachment Bait", MoveDef::Kind::Attack, 16, 1,
     "You opened it - frozen {lock} turns, then {dot}/turn for {dotTurns}.", Stage::Script,
     nullptr, 0, 0, 0, 0, 0, /*lockTurns=*/2, /*dotDamage=*/4, /*dotTurns=*/3},
    {"runaway_fork", "Runaway Fork", MoveDef::Kind::Attack, 52, 3,
     "Winds up {turns} turns, reinfecting what it already took - then {dot}/turn for "
     "{dotTurns}.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/8, /*dotTurns=*/4},

    // --- Castle Rapidscare ---------------------------------------------------------
    {"rank_advance", "Rank Advance", MoveDef::Kind::Attack, 12, 1,
     "One square, every square, at once - ignores {pierce}% armor, {dot}/turn for "
     "{dotTurns}.",
     Stage::Script, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/30, 0, /*dotDamage=*/4,
     /*dotTurns=*/2},
    {"mail_merge", "Mail Merge", MoveDef::Kind::Attack, 3, 1,
     "Fifty at a time, from your own address book - {dot} damage/turn for {dotTurns} turns.",
     Stage::Daemon, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/14, /*dotTurns=*/4},
    {"false_positive", "False Positive", MoveDef::Kind::Attack, 5, 1,
     "Sells the cure for the disease it invented - takes {stealMaxHp}% of max Health.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPower=*/0, /*stealDef=*/0,
     /*stealSpeed=*/0, /*stealHp=*/0, /*stealMaxHpPct=*/20},
    {"wild_card", "Wild Card", MoveDef::Kind::Attack, 22, 1,
     "Whatever it needs to be - ignores {pierce}% armor, freezes {lock} turn, {dot}/turn "
     "for {dotTurns}.",
     Stage::Daemon, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/60, /*lockTurns=*/1,
     /*dotDamage=*/5, /*dotTurns=*/3},
    braceRow("premium_wait", "Premium Wait", 44,
             "Your download will begin shortly - braces {power}; your next move "
             "waits {refund}% less.",
             Stage::Daemon, /*speedRefundPct=*/30),
    {"domain_flux", "Domain Flux", MoveDef::Kind::Attack, 18, 1,
     "A new address every day - {dot}/turn for {dotTurns} turns, and strips {stealDef}% "
     "armor.",
     Stage::Daemon, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/10, /*dotTurns=*/5,
     /*stealPower=*/0, /*stealDefensePct=*/40},

    // --- The Silk Lode: the family is SEVERANCE, so what it takes is your HAND ------
    // Every other area takes Health, armour or turns. This one takes the player's reach
    // into the fight: the A+C picker is the one place a hand goes in, and `c2_hijack`
    // below is what closes it. The rest of the family are the smaller ways a thread
    // catches something you were about to do.
    {"dead_link", "Dead Link", MoveDef::Kind::Attack, 6, 1,
     "What was here is not here - takes {stealMaxHp}% of the target's max Health.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPower=*/0, /*stealDef=*/0,
     /*stealSpeed=*/0, /*stealHp=*/0, /*stealMaxHpPct=*/18},
    {"funnel_web", "Funnel Web", MoveDef::Kind::Attack, 11, 1,
     "It only goes one way - strips {stealDef}% armor and {dot}/turn for {dotTurns}.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/6, /*dotTurns=*/3,
     /*stealPower=*/0, /*stealDefensePct=*/35},
    {"unwrite", "Unwrite", MoveDef::Kind::Attack, 15, 1,
     "It does not damage the file, it removes the fact of it - ignores {pierce}% armor, "
     "{dot}/turn for {dotTurns}.",
     Stage::Script, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/40, 0, /*dotDamage=*/7,
     /*dotTurns=*/4},
    {"raise_host", "Raise Host", MoveDef::Kind::Attack, 5, 1,
     "Something else wakes up every turn you are still here - {dot} damage/turn for "
     "{dotTurns} turns.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/12, /*dotTurns=*/5},
    {"polymorph", "Polymorph", MoveDef::Kind::Attack, 17, 1,
     "It is not the same thing twice - ignores {pierce}% armor and strips {stealDef}%.",
     Stage::Daemon, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/50, 0, 0, 0,
     /*stealPower=*/0, /*stealDefensePct=*/45},
    // The area's THREAT (AreaDef::apexThreatMoveId), answered by Crib Sheet in its own
    // loot table. Power is modest on purpose: what it costs the player is the picker, and
    // a rider that also hit hard would be paid for twice.
    //
    // THREE TURNS is the median number of player turns LEFT once it lands. Measured over
    // 2000 fights against the boss that carries it: the rider connects in 31% of them, on
    // player turn 2 (p75 turn 3), of a fight that runs 4 player turns (p75 6). Leaving a
    // median of 3. So it covers the rest of a median fight and no more. Longer and it is
    // the whole fight, which is what the DARKWEB CRAWL's permanent scramble is for and
    // should not be a move; shorter and the one Exploit a battle allows is simply spent
    // after it lifts.
    severRow("c2_hijack", "C2 Hijack", 8,
             "Takes the channel you give orders on - your override reads in a hand you "
             "did not write for {scramble} turns.",
             Stage::Daemon, /*scrambleTurns=*/3),
    // The banner's own, carried by the final round of its gauntlet and nowhere else.
    // "We are many" was never a metaphor; it was a count.
    severRow("legion", "Legion", 30,
             "We are many, and that was always a count - ignores ALL {pierce}% armor, "
             "freezes {lock} turn, and scrambles for {scramble}.",
             Stage::Daemon, /*scrambleTurns=*/2, /*armorPiercePct=*/100, /*lockTurns=*/1),

    // === THE GUARDIAN POOL: one move per area guardian, taught nowhere else ========
    //
    // Generic (line = nullptr) and reachable exactly as the two pools around it are: a
    // guardian's kit is what a drop is rolled off, and each of these is named by exactly
    // one AreaDef::guardian.teaches. A guardian is met on the WALK rather than on the
    // ladder (game_shiboleet.cpp), so this is the only family in the game whose earn
    // path does not run through the EXPL list at all.
    //
    // The family is DENIAL. A malbeast hurts you; a guardian ARBITRATES: it decides you
    // may not pass, and the damage is incidental to the ruling. So every row here spends
    // its budget on the rider (a stun, a pierce, a stripped guard) and keeps its raw
    // power modest, which also keeps them from out-classing the boss pool they are
    // fought alongside. Each guardian carries exactly ONE, so no move here has a second
    // way in and no boss's prize is quietly duplicated.
    //
    // Same field discipline as the two pools around it: stack*/shieldPool/trap*/replica*
    // and stealPowerPct stay ZERO on every row.
    {"ratio_debt", "Ratio Debt", MoveDef::Kind::Attack, 4, 1,
     "It has been keeping count the whole time - {dot} damage/turn for {dotTurns} turns.",
     Stage::BootSector, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/4, /*dotTurns=*/4},
    {"port_knock", "Port Knock", MoveDef::Kind::Attack, 5, 1,
     "The right sequence, or none - ignores {pierce}% armor and freezes {lock} turn.",
     Stage::Process, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/20, /*lockTurns=*/1},
    {"deep_listen", "Deep Listen", MoveDef::Kind::Attack, 6, 1,
     "It has heard where you leave off - strips {stealDef}% of the target's armor.",
     Stage::Process, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPower=*/0,
     /*stealDefensePct=*/30},
    {"delisted", "Delisted", MoveDef::Kind::Attack, 7, 1,
     "Delisted, not deleted - freezes {lock} turn and takes {stealMaxHp}% of max Health.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, /*lockTurns=*/1, 0, 0, /*stealPower=*/0,
     /*stealDef=*/0, /*stealSpeed=*/0, /*stealHp=*/0, /*stealMaxHpPct=*/6},
    {"no_such_name", "No Such Name", MoveDef::Kind::Attack, 9, 1,
     "The wall is not there because you are not - ignores {pierce}% of armor.",
     Stage::Daemon, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/45},
    {"held_thread", "Held Thread", MoveDef::Kind::Attack, 6, 1,
     "You have been standing on it the whole time - freezes {lock} turns.",
     Stage::Daemon, nullptr, 0, 0, 0, 0, 0, /*lockTurns=*/2},

    // === THE WILD POOL: one Attack + one Defend per zone, farmed off its own wilds ==
    //
    // Generic (line = nullptr), like the boss pool above and reachable the same way: a
    // drop is drawn from the defeated enemy's kit, so a move is findable exactly where
    // something carries it. What carries these is not a boss but the ORDINARY wild: each
    // zone names its pair (wildAttackMoveId/wildDefendMoveId on AreaDef and EndlessZoneDef),
    // and enemy_scaling.h's applyWildSubAreaRamp/applyEndlessScale hand it to every malbeast
    // met there.
    //
    // So this pool answers a different question from the one above it. A boss move is a
    // prize for beating the wall at the end of a stretch; a wild move is what the stretch
    // is MADE of, and so what makes an area read as itself in a fight rather than as a
    // difficulty tier. Each pair is a weaker echo of the family its zone's bosses teach, so
    // the boss's move reads as the full-strength version of one already met.
    //
    // The ATTACK carries its zone's family rider (the Bayou pierces, the Moors just swings,
    // the crossing freezes) and the DEFEND is a plain brace, because a brace IS its power:
    // every rider fires on the Attack branch only (Combat::applyEffect), and the defensive
    // tracks (shieldPool, trapArm, replica*) each belong to a LINE. So the braces are
    // a ladder of one number, deepest zone highest.
    //
    // Same field discipline as the boss pool: stack*/shieldPool/trap*/replica* and
    // stealPowerPct stay ZERO on every row here.

    // --- Citrus Circuit: nothing here ever finishes -------------------------------
    {"partial_download", "Partial Download", MoveDef::Kind::Attack, 5, 1,
     "Stops at ninety-nine and stays there - {dot} damage/turn for {dotTurns} turns.",
     Stage::BootSector, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/2, /*dotTurns=*/3},
    braceRow("cache_miss", "Cache Miss", 10,
             "The file was never really there - braces {power}; your next move "
             "waits {refund}% less.",
             Stage::BootSector, /*speedRefundPct=*/60),

    // --- The Pirate Bayou: the cracking water, so its wilds pierce too -------------
    {"keygen_hum", "Keygen Hum", MoveDef::Kind::Attack, 8, 1,
     "The chiptune plays while the lock opens - ignores {pierce}% of armor.",
     Stage::Process, nullptr, 0, 0, 0, 0, /*armorPiercePct=*/15},
    braceRow("rar_password", "RAR Password", 16,
             "The archive wants a password nobody posted - braces {power}; your next move "
             "waits {refund}% less.",
             Stage::Process, /*speedRefundPct=*/55),

    // --- Net-Sea Crossing: it takes the turn, not the Health ----------------------
    {"install_wizard", "Install Wizard", MoveDef::Kind::Attack, 7, 1,
     "Next, next, next, finish - frozen for {lock} turn.", Stage::Process,
     nullptr, 0, 0, 0, 0, 0, /*lockTurns=*/1},
    braceRow("eula_wall", "EULA Wall", 22,
             "Forty pages nobody has ever read - braces {power}; your next move "
             "waits {refund}% less.",
             Stage::Process, /*speedRefundPct=*/50),

    // --- Napstorrent Moors: the mail area, and mail is just the swing --------------
    {"chain_letter", "Reply All", MoveDef::Kind::Attack, 18, 1,
     "Forward it to everyone. No rider, no wind-up - just the swing.", Stage::Script},
    braceRow("private_tracker", "Private Tracker", 30,
             "Invite only, and you weren't invited - braces {power}; your next move "
             "waits {refund}% less.",
             Stage::Script, /*speedRefundPct=*/45),

    // --- Castle Rapidscare: the keep charges for everything ------------------------
    {"bandwidth_cap", "Bandwidth Cap", MoveDef::Kind::Attack, 9, 1,
     "You have used your quota - takes {stealMaxHp}% of the target's max Health for "
     "the fight.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPower=*/0, /*stealDef=*/0,
     /*stealSpeed=*/0, /*stealHp=*/0, /*stealMaxHpPct=*/10},
    // The Silk Lode's pair: the family's cheap version, farmable at every rung. The
    // Attack is a thread you walked into rather than one aimed at you; the brace is the
    // flattest and most patient web there is.
    {"snag_line", "Snag Line", MoveDef::Kind::Attack, 12, 1,
     "You brushed something that was already there - strips {stealDef}% of the target's "
     "armor.",
     Stage::Script, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPower=*/0,
     /*stealDefensePct=*/35},
    braceRow("sheet_web", "Sheet Web", 42,
             "It does not chase - braces {power}; your next move waits {refund}% less.",
             Stage::Daemon, /*speedRefundPct=*/28),
    braceRow("captcha_gate", "Captcha Gate", 38,
             "Prove you are not a robot - braces {power}; your next move "
             "waits {refund}% less.",
             Stage::Script, /*speedRefundPct=*/35),

    // --- DeepWeb Dive: everything you send, somebody else handles -------------------
    {"exit_node", "Exit Node", MoveDef::Kind::Attack, 10, 1,
     "Everything you sent, read on the way out - strips {stealDef}% of the target's armor.",
     Stage::Daemon, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, /*stealPower=*/0,
     /*stealDefensePct=*/35},
    braceRow("onion_layer", "Onion Layer", 48,
             "One more hop, one more layer - braces {power}; your next move "
             "waits {refund}% less.",
             Stage::Daemon, /*speedRefundPct=*/30),

    // --- DarkWeb Crawl: nobody down here has a name, and it would like yours --------
    // The bleed is sized so a crawl runs as deep as it does against the Dive's pair.
    {"doxxed", "Doxxed", MoveDef::Kind::Attack, 10, 1,
     "Your name, posted where everyone can use it - {dot} damage/turn for {dotTurns} turns.",
     Stage::Daemon, nullptr, 0, 0, 0, 0, 0, 0, /*dotDamage=*/5, /*dotTurns=*/5},
    braceRow("burner_account", "Burner Account", 52,
             "Used once and thrown away - braces {power}; your next move "
             "waits {refund}% less.",
             Stage::Daemon, /*speedRefundPct=*/28),
};
const int kMovesCount = sizeof(kMoves) / sizeof(kMoves[0]);

}  // namespace mal
