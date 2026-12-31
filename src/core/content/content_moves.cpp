// content_moves.cpp: the combat-move roster. One content table (see content_tables.h).
//
// A row says what its move does, and what it leaves out it does not do (MoveDef's setters,
// move_defs.h). Write a magnitude in the text as `{power}`, `{pierce}`, `{dot}`..., never as a
// number: effect_text.h fills it in from the row.
//
// A move without a `forLine` is GENERIC: any pet can use it, once it has beaten something that
// carries it. Nothing else teaches one (test_every_generic_move_is_carried). A line's moves are
// what its pets hatch with.
#include "core/content/content_tables.h"

namespace mal {

const MoveDef kMoves[] = {
    // What an empty slot casts, so it is never slotted.
    attackMove("quick_jab", "Quick Jab", 6, Stage::BootSector,
               "Innate jab. Always available."),

    // --- What the wilds of every area carry, by how deep they are met (applyWildSubAreaRamp)
    attackMove("packet_storm", "Packet Storm", 12, Stage::BootSector,
               "Floods the target with packets."),
    attackMove("fork_bomb", "Fork Bomb", 12, Stage::Process,
               "Forks until the table fills, then exhausts what is left.")
        .chainsTo("process_flood"),
    braceMove("checksum_guard", "Checksum Guard", 14, Stage::BootSector,
              "Braces {power}; your next move waits {refund}% less.")
        .refunds(60),
    attackMove("buffer_overflow", "Buffer Overflow", 20, Stage::Script,
               "Overwrites the stack for a solid hit."),
    attackMove("rootkit_strike", "Rootkit Strike", 24, Stage::Daemon,
               "A stealthy hit that lands hard."),
    braceMove("null_route", "Null Route", 18, Stage::Process,
              "Reroutes the next hit to nowhere - braces {power}; your next move waits {refund}% "
              "less.")
        .refunds(55),

    // --- Wild SIGNATURES: one per malbeast (kWildRoster), worded for its body
    // Weak for its depth on purpose: the area's own moves set how hard a wild hits, and a
    // signature adds character. No two carry the same set of riders, and none locks: a wild's stun
    // spends the player's turns on nothing.
    attackMove("screen_tear", "Screen Tear", 5, Stage::BootSector,
               "Rips the frame open - the seam leaks {dot} a turn for {dotTurns}.")
        .rots(2, 2),
    attackMove("wild_pointer", "Wild Pointer", 6, Stage::BootSector,
               "Blunders into memory nobody was guarding - ignores {pierce}% armor.")
        .pierces(40),
    attackMove("dropped_packet", "Dropped Packet", 8, Stage::Process,
               "Some of what you send never arrives - takes {stealPower}% of the target's Power.")
        .stealsPower(12),
    attackMove("stale_read", "Stale Read", 7, Stage::Process,
               "Eats what you left cached - takes {stealDef}% of the target's armor.")
        .stealsDefense(12),
    attackMove("coil_overrun", "Coil Overrun", 22, Stage::Script,
               "Coils for {turns} turns, then spills past the end of the buffer.")
        .windsUp(2),
    attackMove("ring_zero", "Ring Zero", 10, Stage::Script,
               "Surfaces in ring zero and settles in - +{stackPower}% Power a hit, up to "
               "{stackPowerCap}%.")
        .stacksPower(8, 24),
    attackMove("bundled_extras", "Bundled Extras", 8, Stage::Script,
               "Installs a few extras you didn't ask for - takes {stealMaxHp}% of the target's max "
               "Health for the fight.")
        .stealsMaxHealth(8),
    attackMove("free_trial", "Free Trial", 6, Stage::Script,
               "Free for now - and next turn the trial expires.")
        .chainsTo("trial_expired"),
    attackMove("urban_legend", "Urban Legend", 8, Stage::Script,
               "Grows every time it's told - +{stackPower}% Power a hit up to {stackPowerCap}%, "
               "and ignores {pierce}% armor.")
        .stacksPower(6, 18).pierces(25),
    attackMove("fuzz_test", "Fuzz Test", 20, Stage::Script,
               "Throws junk for {turns} turns until something breaks - takes {stealDef}% of the "
               "target's armor.")
        .windsUp(2).stealsDefense(10),
    attackMove("deallocate", "Deallocate", 8, Stage::Script,
               "Reclaims whatever you weren't using - takes {stealPower}% of the target's Power "
               "and {stealDef}% of its armor.")
        .stealsPower(8).stealsDefense(8),
    attackMove("ambush", "Ambush", 6, Stage::Script,
               "Comes up from the moat - ignores {pierce}% armor, and next turn drags you under.")
        .pierces(30).chainsTo("drag_under"),
    attackMove("unclosable", "Unclosable", 6, Stage::Script,
               "The X does nothing - venom bleeds {dot} a turn for {dotTurns} turns and saps "
               "{stealPower}% of the target's Power.")
        .rots(2, 3).stealsPower(8),
    attackMove("hollow_out", "Hollow Out", 20, Stage::Script,
               "Chews for {turns} turns, then the floor gives - takes {stealMaxHp}% of the "
               "target's max Health for the fight.")
        .windsUp(2).stealsMaxHealth(8),
    attackMove("untraceable", "Untraceable", 6, Stage::Script,
               "Nobody saw who did it - ignores {pierce}% armor and bleeds {dot} a turn for "
               "{dotTurns} turns.")
        .pierces(25).rots(2, 3),
    attackMove("weaponized", "Weaponized", 20, Stage::Script,
               "Circles for {turns} turns while the bug goes public, then strikes - ignores "
               "{pierce}% armor.")
        .windsUp(2).pierces(30),

    // --- The DeepWeb Dive's strays (kStrayIds), worded for any body
    attackMove("out_of_bounds", "Out Of Bounds", 6, Stage::Script,
               "Lands one past the end - bleeds {dot} a turn for {dotTurns} turns and takes "
               "{stealDef}% of the target's armor.")
        .rots(2, 3).stealsDefense(8),
    attackMove("null_deref", "Null Deref", 6, Stage::Script,
               "You reach for something and there is nothing there - takes {stealPower}% of the "
               "target's Power, and {stealMaxHp}% of its max Health for the fight.")
        .stealsPower(4).stealsMaxHealth(4),
    attackMove("dangling_pointer", "Dangling Hook", 6, Stage::Script,
               "Baited with something already gone - takes {stealPower}% of the target's Power, "
               "and next turn it pulls.")
        .stealsPower(8).chainsTo("use_after_free"),
    attackMove("memory_leak", "Memory Leak", 5, Stage::Script,
               "Never gives any of it back - leaks {dot} a turn for {dotTurns} turns and takes "
               "{stealMaxHp}% of the target's max Health for the fight.")
        .rots(2, 2).stealsMaxHealth(4),
    attackMove("cron_job", "Cron Job", 20, Stage::Script,
               "Runs every {turns} turns whether you are ready or not - +{stackPower}% Power a "
               "run, up to {stackPowerCap}%.")
        .windsUp(2).stacksPower(8, 24),
    attackMove("legacy_code", "Legacy Code", 8, Stage::Script,
               "Older than anything you wrote to stop it - ignores {pierce}% armor and takes "
               "{stealMaxHp}% of the target's max Health for the fight.")
        .pierces(25).stealsMaxHealth(4),
    attackMove("hull_breach", "Hull Breach", 7, Stage::Script,
               "Finds the seam and lets the water in - ignores {pierce}% armor and takes "
               "{stealDef}% of what is left.")
        .pierces(25).stealsDefense(8),
    attackMove("backpressure", "Backpressure", 6, Stage::Script,
               "Everything sent down here pushes back up - +{stackPower}% Power a hit up to "
               "{stackPowerCap}%, and takes {stealMaxHp}% of the target's max Health for the "
               "fight.")
        .stacksPower(6, 18).stealsMaxHealth(4),
    attackMove("crash_dive", "Crash Dive", 6, Stage::Script,
               "Takes you down with it - takes {stealMaxHp}% of the target's max Health for the "
               "fight, and next turn you find the bottom.")
        .stealsMaxHealth(4).chainsTo("core_dump"),
    attackMove("deep_freeze", "Deep Freeze", 18, Stage::Script,
               "Everything slows down for {turns} turns, then stops - takes {stealPower}% of the "
               "target's Power.")
        .windsUp(2).stealsPower(8),

    // --- The DarkWeb Crawl's strays, worded for any body
    attackMove("persistence", "Persistence", 6, Stage::Script,
               "Still here after every reboot - +{stackPower}% Power a hit up to {stackPowerCap}%, "
               "and takes {stealDef}% of the target's armor.")
        .stacksPower(6, 18).stealsDefense(8),
    attackMove("sidejack", "Sidejack", 7, Stage::Script,
               "Carries on as if it were you - ignores {pierce}% armor and takes {stealPower}% of "
               "the target's Power.")
        .pierces(25).stealsPower(6),
    attackMove("dead_drop", "Dead Drop", 7, Stage::Script,
               "Left where you were sure to find it - takes {stealDef}% of the target's armor, and "
               "{stealMaxHp}% of its max Health for the fight.")
        .stealsDefense(6).stealsMaxHealth(4),
    attackMove("heap_spray", "Heap Spray", 18, Stage::Script,
               "Winds up for {turns} turns, then goes everywhere at once - bleeds {dot} a turn for "
               "{dotTurns} turns.")
        .windsUp(2).rots(3, 3),
    attackMove("peer_to_peer", "Peer To Peer", 6, Stage::Script,
               "More of it joins in every time - +{stackPower}% Power a hit up to "
               "{stackPowerCap}%, and bleeds {dot} a turn for {dotTurns} turns.")
        .stacksPower(6, 18).rots(2, 2),
    attackMove("hidden_service", "Hidden Service", 6, Stage::Script,
               "You are further in than you think - takes {stealDef}% of the target's armor, and "
               "next turn there is no way out.")
        .stealsDefense(8).chainsTo("no_exit"),
    attackMove("skimmer", "Skimmer", 6, Stage::Script,
               "A little off the top of every swipe - takes {stealPower}% of the target's Power, "
               "and +{stackPower}% Power a hit up to {stackPowerCap}%.")
        .stacksPower(6, 18).stealsPower(4),
    attackMove("data_broker", "Data Broker", 6, Stage::Script,
               "Puts everything you have up for sale - bleeds {dot} a turn for {dotTurns} turns, "
               "and next turn somebody buys.")
        .rots(2, 2).chainsTo("highest_bidder"),
    attackMove("audit_trail", "Audit Trail", 6, Stage::Script,
               "Every step you took is written down - +{stackPower}% Power a hit up to "
               "{stackPowerCap}%, and next turn it catches up.")
        .stacksPower(6, 18).chainsTo("cornered"),
    attackMove("exit_scam", "Exit Scam", 18, Stage::Script,
               "Earns your trust for {turns} turns, then leaves with everything - and the turn "
               "after that you notice what is missing.")
        .windsUp(2).chainsTo("rug_pull"),

    // --- METAMORPHIC: a cast becomes a random move of its kind
    // Drawn from the generic moves and the two lines named. Phishing is named on attacks alone,
    // since its defence is a pool and not a brace.
    attackMove("instruction_swap", "Instruction Swap", 0, Stage::Process,
               "Swaps in an instruction it saw somewhere else - a random Ransomware or Trojan "
               "attack, or one from the common pool.")
        .forLine("metamorphic").drawsFrom("ransomware", "trojan"),
    attackMove("register_rename", "Register Rename", 0, Stage::Process,
               "Same operation, different register - a random Phishing or Worm attack, or one from "
               "the common pool.")
        .forLine("metamorphic").drawsFrom("phishing", "worm"),
    attackMove("junk_insertion", "Junk Insertion", 0, Stage::Script,
               "Pads itself with something borrowed until nothing matches - a random Ransomware or "
               "Worm attack, or one from the common pool.")
        .forLine("metamorphic").drawsFrom("ransomware", "worm"),
    attackMove("subroutine_shuffle", "Subroutine Shuffle", 0, Stage::Script,
               "Reorders itself mid-run - a random Phishing or Trojan attack, or one from the "
               "common pool.")
        .forLine("metamorphic").drawsFrom("phishing", "trojan"),
    attackMove("permutation_pass", "Permutation Pass", 0, Stage::Daemon,
               "Rewrites every line and means the same thing - a random Ransomware or Phishing "
               "attack, or one from the common pool.")
        .forLine("metamorphic").drawsFrom("ransomware", "phishing"),
    attackMove("entry_point_swap", "Entry-Point Swap", 0, Stage::Daemon,
               "Starts somewhere nobody was watching - a random Trojan or Worm attack, or one from "
               "the common pool.")
        .forLine("metamorphic").drawsFrom("trojan", "worm"),
    braceMove("signature_drift", "Signature Drift", 0, Stage::Process,
              "Drifts out from under its own signature - a random Ransomware or Trojan defence, or "
              "one from the common pool.")
        .forLine("metamorphic").drawsFrom("ransomware", "trojan"),
    braceMove("decoy_rewrite", "Decoy Rewrite", 0, Stage::Script,
              "Rewrites the part they are looking at - a random Ransomware or Worm defence, or one "
              "from the common pool.")
        .forLine("metamorphic").drawsFrom("ransomware", "worm"),
    braceMove("shell_recompile", "Shell Recompile", 0, Stage::Daemon,
              "Builds a new shell out of whatever compiled - a random Trojan or Worm defence, or "
              "one from the common pool.")
        .forLine("metamorphic").drawsFrom("trojan", "worm"),

    // --- RANSOMWARE, attack: each hit makes the next one bigger
    // All of them add to one pile, and a row stops adding once the pile reaches its own cap. So
    // the shallow row climbs slowly to the highest cap and a deep one gets there fast and stops
    // low: the first move learned is still worth its slot at Daemon. The shallow rows also hit for
    // a share of the held ransom, which grows with whatever is hitting the pet. The line never
    // heals.
    attackMove("payload_drop", "Payload Drop", 14, Stage::Process,
               "Drops a payload, and the ransom with it - +{cash}% of the held pool; "
               "+{stackPower}% Power on landing (to +{stackPowerCap}%).")
        .forLine("ransomware").stacksPower(8, 72).cashesRansom(150),
    attackMove("double_extortion", "Double Extortion", 24, Stage::Script,
               "Encrypt AND leak - +{cash}% of the held pool; +{stackPower}% Power on landing (to "
               "+{stackPowerCap}%).")
        .forLine("ransomware").stacksPower(12, 48).cashesRansom(75),
    attackMove("mbr_wipe", "MBR Wipe", 30, Stage::Daemon,
               "Overwrites the boot sector. Ignores {pierce}% armor; +{stackPower}% Power (to "
               "+{stackPowerCap}%).")
        .forLine("ransomware").stacksPower(18, 36).pierces(50),

    // --- RANSOMWARE, defend: each brace makes the wall thicker, and holds the next hit
    // Capped the same way round, because a full wall is what seizes the move that hits it
    // (RansomSeizure): the deep row is full in one cast, the shallow one ends far higher.
    braceMove("aes_lockbox", "AES Lockbox", 18, Stage::Process,
              "Encrypts a brace, arms the ransom and demands {cash}% of the held pool. +{stackDef} "
              "DEF on cast (to +{stackDefCap}).")
        .forLine("ransomware").stacksDefense(12, 96).armsTheRansom().cashesRansom(75),
    braceMove("rsa_vault", "RSA Vault", 28, Stage::Script,
              "Seals the AES key, arms the ransom and demands {cash}% of the held pool. "
              "+{stackDef} DEF on cast (to +{stackDefCap}).")
        .forLine("ransomware").stacksDefense(18, 54).armsTheRansom().cashesRansom(50),
    braceMove("full_disk_encryption", "Full-Disk Encryption", 40, Stage::Daemon,
              "Locks the whole drive, arms the ransom and demands {cash}% of the held pool. "
              "+{stackDef} DEF on cast (to +{stackDefCap}).")
        .forLine("ransomware").stacksDefense(25, 25).armsTheRansom().cashesRansom(30),

    // --- PHISHING, defend: a second Health bar that stacks
    // A hit the pool covers whole lands none of its riders either, which no card says. The poison
    // passes every cut, brace and pool, so it stays small.
    braceMove("spoof_bubble", "Spoof-Bubble", 12, Stage::Process,
              "A decoy identity that soaks {power} damage before it pops.")
        .forLine("phishing").pools(),
    braceMove("proxy_shell", "Proxy-Shell", 17, Stage::Script,
              "A thinner false front, salted - {power}-damage pool, and reading it costs "
              "{dot}/turn for {dotTurns}.")
        .forLine("phishing").pools(5, 2),
    braceMove("bathyspoof", "Bathyspoof", 32, Stage::Daemon,
              "The deepest buried identity - a {power}-damage shield, salted at {dot}/turn for "
              "{dotTurns}.")
        .forLine("phishing").pools(8, 3),

    // --- PHISHING, attack: a lure, then the strike it chains to
    // The lure is where the siphons are. Speed and current Health come only through a live pool.
    attackMove("smish_hook", "Smish-Hook", 6, Stage::Process,
               "Sprays a lure - takes {stealMaxHp}% of the target's max Health, siphons power, and "
               "mid-bite drains {stealHp}% Health and {stealSpeed}% speed.")
        .forLine("phishing").stealsPower(8).stealsSpeed(6).stealsHealth(6).stealsMaxHealth(6)
        .chainsTo("smish_strike"),
    attackMove("spear_strike", "Spear-Strike", 8, Stage::Script,
               "Picks one mark - takes {stealMaxHp}% of its max Health, siphons {stealPower}% and "
               "mid-bite drains {stealHp}% Health and {stealSpeed}% speed.")
        .forLine("phishing").stealsPower(16).stealsSpeed(8).stealsHealth(4).stealsMaxHealth(10)
        .chainsTo("spear_run"),
    attackMove("whaling_harpoon", "Whaling-Harpoon", 10, Stage::Daemon,
               "Sets into the biggest catch - takes {stealMaxHp}% of its max Health, siphons "
               "{stealPower}% power, and mid-bite drains {stealHp}% Health and {stealSpeed}% "
               "speed.")
        .forLine("phishing").stealsPower(26).stealsSpeed(16).stealsHealth(8).stealsMaxHealth(14)
        .chainsTo("harpoon_haul"),

    // --- TROJAN, attack: straight through armour
    attackMove("backdoor_breach", "Backdoor-Breach", 16, Stage::Process,
               "Strikes from inside - ignores {pierce}% of armor.")
        .forLine("trojan").pierces(100),
    attackMove("payload_puncture", "Payload-Puncture", 26, Stage::Script,
               "Detonates past every defence - ignores {pierce}% of armor.")
        .forLine("trojan").pierces(100),
    attackMove("rootkit_rupture", "Rootkit-Rupture", 34, Stage::Daemon,
               "Ruptures from ring 0 - ignores {pierce}% of armor.")
        .forLine("trojan").pierces(100),

    // --- TROJAN, defend: arms a trap for the next hit
    // A trap still held raises the chance of hijacking the enemy's move.
    braceMove("logic_bomb", "Logic-Bomb", 0, Stage::Process,
              "Arms a trap: evades {evade}%, reflects {rebound}%, rots {armorRot} DEF, "
              "+{trapBonus}% override chance.")
        .forLine("trojan")
        .armsTrap({/*evasion=*/20, /*rebound=*/40, /*armorRot=*/12, /*override=*/10}),
    braceMove("sandbox_snare", "Sandbox-Snare", 0, Stage::Script,
              "A deeper trap: evades {evade}%, reflects {rebound}%, rots {armorRot} DEF, "
              "+{trapBonus}% override chance.")
        .forLine("trojan")
        .armsTrap({/*evasion=*/30, /*rebound=*/50, /*armorRot=*/20, /*override=*/15}),
    braceMove("killswitch", "Killswitch", 0, Stage::Daemon,
              "The deadliest trap: evades {evade}%, reflects {rebound}%, rots {armorRot} DEF, "
              "+{trapBonus}% override chance.")
        .forLine("trojan")
        .armsTrap({/*evasion=*/45, /*rebound=*/60, /*armorRot=*/30, /*override=*/20}),

    // --- WORM, attack: a weak swing that may leave a copy behind
    // The copies are where a worm's damage comes from. The first row still beats Quick Jab, or it
    // would be worth a slot only for its roll, and its copies are worth the largest share of it,
    // so it keeps pace with the deep ones.
    attackMove("mass_mailer", "Mass-Mailer", 8, Stage::Process,
               "Mails itself everywhere - {replicaChance}% chance to spawn a copy worth "
               "{replicaPower}%, per defender standing.")
        .forLine("worm").spawnsAttacker(50, 150),
    attackMove("subnet_sweep", "Subnet-Sweep", 11, Stage::Script,
               "Sweeps the whole subnet - {replicaChance}% chance to spawn a copy worth "
               "{replicaPower}%, per defender standing.")
        .forLine("worm").spawnsAttacker(60, 110),
    attackMove("slammer_burst", "Slammer-Burst", 15, Stage::Daemon,
               "Saturates every link at once - {replicaChance}% chance to spawn a copy worth "
               "{replicaPower}%, per defender standing.")
        .forLine("worm").spawnsAttacker(70, 80),

    // --- WORM, defend: a copy that takes the hits
    // The brace is what the turn is worth when there is no room for another.
    braceMove("host_squat", "Host-Squat", 13, Stage::Process,
              "Parks a copy in the way - a body worth {replicaHealth}% Health per copy out. Braces "
              "{power} when the slots are full.")
        .forLine("worm").spawnsDefender(20),
    braceMove("swarm_wall", "Swarm-Wall", 19, Stage::Script,
              "Stacks the copies into a wall - {replicaHealth}% Health per copy out; braces "
              "{power} when slots are full.")
        .forLine("worm").spawnsDefender(25),
    braceMove("botnet_bulwark", "Botnet-Bulwark", 25, Stage::Daemon,
              "The whole swarm takes the hit - {replicaHealth}% Health per copy out; braces "
              "{power} when slots are full.")
        .forLine("worm").spawnsDefender(30),

    // --- PURE RIDERS: no damage, so nothing can stand in front of the effect
    // Every defence works by eating damage (combat.h). Phishing's opens late, because until Daemon
    // the line has one attack slot and this would be its only attack. Rot stacks on recast, so it
    // starts low.
    attackMove("screen_locker", "Screen Locker", 0, Stage::Process,
               "Encrypts nothing and takes nothing - locks the screen for {lock} turns, and arms "
               "the ransom.")
        .forLine("ransomware").locks(4).armsTheRansom(),
    attackMove("vish_hold", "Vish-Hold", 0, Stage::Daemon,
               "Calls the mark and keeps them on hold - frozen for {lock} turns.")
        .forLine("phishing").locks(3),
    attackMove("sleeper_dropper", "Sleeper-Dropper", 0, Stage::Script,
               "Leaves another payload behind and walks away - +{dot} a turn, for {dotTurns}.")
        .forLine("trojan").rots(4, 6),
    attackMove("cycle_leech", "Cycle-Leech", 0, Stage::Script,
               "Eats more of the host's idle cycles - +{dot} a turn, for {dotTurns}.")
        .forLine("worm").rots(3, 6),

    // --- THREATS: what an area's last boss does that its own mods answer
    // AreaDef::apexThreatMoveId.
    attackMove("system_hang", "System Hang", 10, Stage::BootSector,
               "A hit that freezes the target for {lock} turns.")
        .locks(2),
    attackMove("data_rot", "Data Rot", 6, Stage::BootSector,
               "A hit that corrupts - {dot} damage/turn for {dotTurns} turns.")
        .rots(5, 3),
    attackMove("decoy_download", "Decoy Download", 8, Stage::BootSector,
               "The button that wasn't the button - frozen for {lock} turns.")
        .locks(3),
    attackMove("nag_screen", "Nag Screen", 8, Stage::BootSector,
               "A modal you can't dismiss - frozen {lock} turn, then {dot} damage/turn for "
               "{dotTurns} turns.")
        .locks(1).rots(6, 3),

    // --- BOSS MOVES: one per boss, learned by beating it
    // Here to let a build do something it could not, so they do not climb in power. A lock or a
    // rot lands with any hit, so a hit of 3 with a large one is a working move. An attack never
    // has a power of 1 or 2: a softened pet's multiplier would round that to nothing, and its
    // steals with it.

    // --- Citrus Circuit
    attackMove("fake_seed", "Fake Seed", 3, Stage::BootSector,
               "It isn't what the filename said - strips {stealDef}% of the target's armor.")
        .stealsDefense(25),
    attackMove("stall_loop", "Stall Loop", 3, Stage::Process,
               "Hangs the target for {lock} turn. Hits for almost nothing - the turn is the point.")
        .locks(1),
    attackMove("infinite_loop", "Infinite Loop", 3, Stage::Process,
               "Never terminates - {dot} damage/turn for {dotTurns} turns, the longest rot there "
               "is.")
        .rots(5, 6),
    attackMove("shared_folder", "Shared Folder", 4, Stage::BootSector,
               "Everything in the folder at once - {dot} damage/turn for {dotTurns} turns, and "
               "strips {stealDef}% armor.")
        .rots(3, 3).stealsDefense(15),
    attackMove("toll_charge", "Toll Charge", 6, Stage::Process,
               "Bills by the minute - takes {stealMaxHp}% of the target's max Health for the "
               "fight.")
        .stealsMaxHealth(8),
    attackMove("helper_monkey", "Helper Monkey", 5, Stage::Process,
               "Won't be dismissed - freezes {lock} turn AND rots {dot}/turn for {dotTurns} turns.")
        .locks(1).rots(4, 3),

    // --- The Pirate Bayou: the cracking area, so it pierces
    attackMove("remote_handle", "Remote Handle", 10, Stage::Process,
               "Drives it from somewhere else - ignores {pierce}% of armor.")
        .pierces(25),
    attackMove("seed_leech", "Seed Leech", 5, Stage::Process,
               "Takes and never gives - {stealMaxHp}% of the target's max Health, for the fight.")
        .stealsMaxHealth(15),
    attackMove("keygen_cut", "Keygen Cut", 14, Stage::Process,
               "Generates the key rather than asking - ignores {pierce}% of armor.")
        .pierces(50),
    attackMove("nuked_release", "Nuked Release", 8, Stage::Process,
               "Dumps a bad rip - {dot} damage/turn for {dotTurns}, and the nuke follows.")
        .rots(6, 3).chainsTo("scene_nuke"),
    attackMove("backdoor_knock", "Backdoor Knock", 9, Stage::Process,
               "Already had a key - ignores ALL {pierce}% armor and freezes {lock} turn.")
        .pierces(100).locks(1),
    attackMove("crack_the_keys", "Crack The Keys", 20, Stage::Script,
               "No wall was ever the problem - ignores ALL {pierce}% of armor.")
        .pierces(100),

    // --- Net-Sea Crossing: everything arrives attached to something else
    attackMove("bundle_wrap", "Bundle Wrap", 7, Stage::Process,
               "Three things you didn't ask for - {dot}/turn for {dotTurns} turns and "
               "{stealMaxHp}% of max Health.")
        .rots(3, 3).stealsMaxHealth(10),
    attackMove("popup_storm", "Pop-Up Storm", 3, Stage::Script,
               "They keep opening - {dot} damage/turn for {dotTurns} turns.")
        .rots(9, 5),
    braceMove("cert_spoof", "Cert Spoof", 26, Stage::Script,
              "Wears a certificate that isn't its own - braces {power}; your next move waits "
              "{refund}% less.")
        .refunds(45),
    attackMove("fake_codec", "Fake Codec", 8, Stage::Process,
               "The video was never a video - frozen for {lock} turns.")
        .locks(2),
    attackMove("mirror_click", "Mirror Click", 3, Stage::Script,
               "The other download button - strips {stealDef}% of the target's armor.")
        .stealsDefense(60),
    attackMove("toolbar_convoy", "Toolbar Convoy", 6, Stage::Script,
               "Arrives in a stack - {dot}/turn for {dotTurns}, strips {stealDef}% armor, takes "
               "{stealMaxHp}% max Health.")
        .rots(5, 3).stealsDefense(30).stealsMaxHealth(6),

    // --- Napstorrent Moors
    attackMove("admin_reversal", "Admin Reversal", 4, Stage::Script,
               "Reads the privilege backwards - strips ALL {stealDef}% of the target's armor.")
        .stealsDefense(100),
    attackMove("mail_storm", "Mail Storm", 38, Stage::Script,
               "Mails itself to everyone at once. No rider, no wind-up - just the biggest swing."),
    attackMove("self_reference", "Self-Reference", 12, Stage::Script,
               "A copy that describes how to copy it - {dot} damage/turn for {dotTurns} turns.")
        .rots(8, 4),
    braceMove("evade_trace", "Evade Trace", 32, Stage::Script,
              "Catch it if you can - braces {power}; your next move waits {refund}% less.")
        .refunds(40),
    attackMove("attachment_bait", "Attachment Bait", 16, Stage::Script,
               "You opened it - frozen {lock} turns, then {dot}/turn for {dotTurns}.")
        .locks(2).rots(4, 3),
    attackMove("runaway_fork", "Runaway Fork", 52, Stage::Script,
               "Winds up {turns} turns, reinfecting what it already took - then {dot}/turn for "
               "{dotTurns}.")
        .windsUp(3).rots(8, 4),

    // --- Castle Rapidscare
    attackMove("rank_advance", "Rank Advance", 12, Stage::Script,
               "One square, every square, at once - ignores {pierce}% armor, {dot}/turn for "
               "{dotTurns}.")
        .pierces(30).rots(4, 2),
    attackMove("mail_merge", "Mail Merge", 3, Stage::Daemon,
               "Fifty at a time, from your own address book - {dot} damage/turn for {dotTurns} "
               "turns.")
        .rots(14, 4),
    attackMove("false_positive", "False Positive", 5, Stage::Script,
               "Sells the cure for the disease it invented - takes {stealMaxHp}% of max Health.")
        .stealsMaxHealth(20),
    attackMove("wild_card", "Wild Card", 22, Stage::Daemon,
               "Whatever it needs to be - ignores {pierce}% armor, freezes {lock} turn, {dot}/turn "
               "for {dotTurns}.")
        .pierces(60).locks(1).rots(5, 3),
    braceMove("premium_wait", "Premium Wait", 44, Stage::Daemon,
              "Your download will begin shortly - braces {power}; your next move waits {refund}% "
              "less.")
        .refunds(30),
    attackMove("domain_flux", "Domain Flux", 18, Stage::Daemon,
               "A new address every day - {dot}/turn for {dotTurns} turns, and strips {stealDef}% "
               "armor.")
        .rots(10, 5).stealsDefense(40),

    // --- The Silk Lode: what it takes is the player's hand
    attackMove("dead_link", "Dead Link", 6, Stage::Script,
               "What was here is not here - takes {stealMaxHp}% of the target's max Health.")
        .stealsMaxHealth(18),
    attackMove("funnel_web", "Funnel Web", 11, Stage::Script,
               "It only goes one way - strips {stealDef}% armor and {dot}/turn for {dotTurns}.")
        .rots(6, 3).stealsDefense(35),
    attackMove("unwrite", "Unwrite", 15, Stage::Script,
               "It does not damage the file, it removes the fact of it - ignores {pierce}% armor, "
               "{dot}/turn for {dotTurns}.")
        .pierces(40).rots(7, 4),
    attackMove("raise_host", "Raise Host", 5, Stage::Script,
               "Something else wakes up every turn you are still here - {dot} damage/turn for "
               "{dotTurns} turns.")
        .rots(12, 5),
    attackMove("polymorph", "Polymorph", 17, Stage::Daemon,
               "It is not the same thing twice - ignores {pierce}% armor and strips {stealDef}%.")
        .pierces(50).stealsDefense(45),
    // Three turns is about what a median fight has left once this lands. Longer would be the whole
    // fight, which is the DarkWeb Crawl's own rule and not a move's.
    attackMove("c2_hijack", "C2 Hijack", 8, Stage::Daemon,
               "Takes the channel you give orders on - your override reads in a hand you did not "
               "write for {scramble} turns.")
        .scrambles(3),
    attackMove("legion", "Legion", 30, Stage::Daemon,
               "We are many, and that was always a count - ignores ALL {pierce}% armor, freezes "
               "{lock} turn, and scrambles for {scramble}.")
        .pierces(100).locks(1).scrambles(2),

    // --- GUARDIAN MOVES: one per area's guardian
    // A guardian decides you may not pass, so its move denies more than it hurts.
    attackMove("ratio_debt", "Ratio Debt", 4, Stage::BootSector,
               "It has been keeping count the whole time - {dot} damage/turn for {dotTurns} turns.")
        .rots(4, 4),
    attackMove("port_knock", "Port Knock", 5, Stage::Process,
               "The right sequence, or none - ignores {pierce}% armor and freezes {lock} turn.")
        .pierces(20).locks(1),
    attackMove("deep_listen", "Deep Listen", 6, Stage::Process,
               "It has heard where you leave off - strips {stealDef}% of the target's armor.")
        .stealsDefense(30),
    attackMove("delisted", "Delisted", 7, Stage::Script,
               "Delisted, not deleted - freezes {lock} turn and takes {stealMaxHp}% of max Health.")
        .locks(1).stealsMaxHealth(6),
    attackMove("no_such_name", "No Such Name", 9, Stage::Daemon,
               "The wall is not there because you are not - ignores {pierce}% of armor.")
        .pierces(45),
    attackMove("held_thread", "Held Thread", 6, Stage::Daemon,
               "You have been standing on it the whole time - freezes {lock} turns.")
        .locks(2),

    // --- ZONE MOVES: an attack and a brace for every wild in the zone (wildAttackMoveId)
    // The attack is a weaker version of what the zone's bosses teach. The brace is only its
    // number, higher the deeper the zone.

    // --- Citrus Circuit
    attackMove("partial_download", "Partial Download", 5, Stage::BootSector,
               "Stops at ninety-nine and stays there - {dot} damage/turn for {dotTurns} turns.")
        .rots(2, 3),
    braceMove("cache_miss", "Cache Miss", 10, Stage::BootSector,
              "The file was never really there - braces {power}; your next move waits {refund}% "
              "less.")
        .refunds(60),

    // --- The Pirate Bayou
    attackMove("keygen_hum", "Keygen Hum", 8, Stage::Process,
               "The chiptune plays while the lock opens - ignores {pierce}% of armor.")
        .pierces(15),
    braceMove("rar_password", "RAR Password", 16, Stage::Process,
              "The archive wants a password nobody posted - braces {power}; your next move waits "
              "{refund}% less.")
        .refunds(55),

    // --- Net-Sea Crossing
    attackMove("install_wizard", "Install Wizard", 7, Stage::Process,
               "Next, next, next, finish - frozen for {lock} turn.")
        .locks(1),
    braceMove("eula_wall", "EULA Wall", 22, Stage::Process,
              "Forty pages nobody has ever read - braces {power}; your next move waits {refund}% "
              "less.")
        .refunds(50),

    // --- Napstorrent Moors
    attackMove("chain_letter", "Reply All", 18, Stage::Script,
               "Forward it to everyone. No rider, no wind-up - just the swing."),
    braceMove("private_tracker", "Private Tracker", 30, Stage::Script,
              "Invite only, and you weren't invited - braces {power}; your next move waits "
              "{refund}% less.")
        .refunds(45),

    // --- Castle Rapidscare, whose brace is Captcha Gate below
    attackMove("bandwidth_cap", "Bandwidth Cap", 9, Stage::Script,
               "You have used your quota - takes {stealMaxHp}% of the target's max Health for the "
               "fight.")
        .stealsMaxHealth(10),

    // --- The Silk Lode
    attackMove("snag_line", "Snag Line", 12, Stage::Script,
               "You brushed something that was already there - strips {stealDef}% of the target's "
               "armor.")
        .stealsDefense(35),
    braceMove("sheet_web", "Sheet Web", 42, Stage::Daemon,
              "It does not chase - braces {power}; your next move waits {refund}% less.")
        .refunds(28),
    braceMove("captcha_gate", "Captcha Gate", 38, Stage::Script,
              "Prove you are not a robot - braces {power}; your next move waits {refund}% less.")
        .refunds(35),

    // --- The DeepWeb Dive
    attackMove("exit_node", "Exit Node", 10, Stage::Daemon,
               "Everything you sent, read on the way out - strips {stealDef}% of the target's "
               "armor.")
        .stealsDefense(35),
    braceMove("onion_layer", "Onion Layer", 48, Stage::Daemon,
              "One more hop, one more layer - braces {power}; your next move waits {refund}% less.")
        .refunds(30),

    // --- The DarkWeb Crawl
    attackMove("doxxed", "Doxxed", 10, Stage::Daemon,
               "Your name, posted where everyone can use it - {dot} damage/turn for {dotTurns} "
               "turns.")
        .rots(5, 5),
    braceMove("burner_account", "Burner Account", 52, Stage::Daemon,
              "Used once and thrown away - braces {power}; your next move waits {refund}% less.")
        .refunds(28),

    // --- ROCK THE DOCK's own (kTourneyMovePool), learned nowhere else. What each does is only
    // worth a slot against something with a real kit.
    attackMove("takedown_notice", "Takedown Notice", 18, Stage::Process,
               "Served on what a rival has built: a trap, a copy, and {strip}% of its bubble and "
               "stacked DEF come down first.")
        .tearsDown(60),
    attackMove("replay_attack", "Replay Attack", 16, Stage::Process,
               "Plays their last move back at them, whatever it was and whoever may use it.")
        .replaysLast(),
};
const int kMovesCount = sizeof(kMoves) / sizeof(kMoves[0]);

}  // namespace mal
