// content_mods.cpp: the hardware-mod roster. One content table (see content_tables.h).
#include "core/content/content_tables.h"

namespace mal {

// In ladder order: by tier, the depth of the area that drops a mod, then by the level a pet
// needs to wear it. test_mod_equip_ladder_is_ordered_and_dense holds the two in step and leaves
// no stretch of levels without something new.
//
// A line's mod is one of two shapes. A GENERIC effect with a `line` helps anyone and helps that
// line more. An effect that feeds the line's passive would do nothing on another pet, so it is
// `requiresLine`, and refused at equip time. A line is owed one at every tier, and worn by its
// line it beats everything the same family has offered so far: matching the plain row would be
// no reason to take the slot (test_a_line_is_paid_at_every_depth).
//
// `wire` is the save identity and is spent for good once used (mod_defs.h). A new row needs an
// ICON_MOD_<UPPER ID> sheet, or it draws nothing. Write a magnitude in the text as `{mag}`,
// `{mag2}` or `{magBonus}`, never as a number (effect_text.h).
//
// After the text: spent when it triggers, rarity (how often it drops, not how good it is), tier,
// level to wear it, effect, its two magnitudes, the line it favours and by how much more.
//
// A line's row may also carry a `lineEffect`, which is how a plain mod comes to feel like its line's.
// It comes on top of the bigger number, and always as a plus.
const MoveDef kOpeningTrap =
    braceMove("autorun_stub", "Autorun Stub", 0, Stage::Process, "").forLine("trojan").armsTrap(10);
const MoveDef kOpeningCopy =
    attackMove("mailing_list", "Mailing List", 8, Stage::Process, "").forLine("worm").spawnsAttacker(60);

const ModDef kMods[] = {
    // --- CITRUS CIRCUIT (tier 1)
    {/*wire=*/2, "packet_sniffer", "Packet Sniffer", "+BITS",
     "Earns {mag} extra Bits from a won fight.",
     false, ItemDef::Rarity::Common, 1, 0, ModEffect::PostBattleBits, 8},
    {/*wire=*/18, "scratch_disk_buffer", "Scratch Disk Buffer", "+DEF",
     "Raises DEF by {mag}.",
     false, ItemDef::Rarity::Common, 1, 0, ModEffect::Defense, 9},
    {/*wire=*/70, "nop_sled", "NOP Sled", "+SPD",
     "Land anywhere, keep sliding: {mag} initiative ({magBonus} for Metamorphic).",
     false, ItemDef::Rarity::Common, 1, 1, ModEffect::Speed, 3, 0, "metamorphic", 4},
    {/*wire=*/1, "clock_speed_boost", "Clock-Speed Boost", "+SPD",
     "Raises battle initiative speed by {mag}.",
     false, ItemDef::Rarity::Common, 1, 2, ModEffect::Speed, 4},
    {/*wire=*/49, "thermal_paste", "Thermal Paste", "-FRAG",
     "Runs cool enough to skip the mess: cuts battle-fatigue Frag by {mag}%.",
     false, ItemDef::Rarity::Common, 1, 3, ModEffect::FatigueFragCut, 15},
    {/*wire=*/35, "spare_ram_stick", "Spare RAM Stick", "+HP",
     "Raises max Health by {mag}.",
     false, ItemDef::Rarity::Common, 1, 4, ModEffect::MaxHealth, 12},
    {/*wire=*/67, "locked_sector", "Locked Sector", "+HP",
     "Nothing leaves until it is paid for: raises max Health by {mag} ({magBonus} for "
     "Ransomware).",
     false, ItemDef::Rarity::Uncommon, 1, 5, ModEffect::MaxHealth, 11, 0, "ransomware", 17},
    {/*wire=*/3, "crypto_coprocessor", "Crypto Coprocessor", "+POW",
     "Raises attack power by {mag}%.",
     false, ItemDef::Rarity::Uncommon, 1, 6, ModEffect::PowerPct, 10},
    // First-hit cuts do not add: the highest one worn is the only one that counts (mod_state.cpp).
    {/*wire=*/66, "lure_page", "Lure Page", "1ST-CUT",
     "Cuts the first hit {mag}% ({magBonus}% for Phishing, whose bubble spills nothing and is back "
     "a turn sooner).",
     false, ItemDef::Rarity::Uncommon, 1, 7, ModEffect::FirstHitCutPct, 35, 0, "phishing", 25, nullptr,
     ModEffect::BubbleNoSpill, 1, 1},
    {/*wire=*/36, "capacitor_bank", "Capacitor Bank", "THORNS",
     "Holds a charge: chips any attacker that hits you for {mag}.",
     false, ItemDef::Rarity::Uncommon, 1, 8, ModEffect::Thorns, 1},
    {/*wire=*/50, "brownout_boost", "Brownout Boost", "COMEBACK",
     "Sags, then surges: below {mag}% Health, attack power rises {mag2}%.",
     false, ItemDef::Rarity::Uncommon, 1, 9, ModEffect::LowHealthPowerPct, 25, 20},
    {/*wire=*/17, "canary_trap", "Canary Trap", "1ST-CUT",
     "First hit taken each fight is cut an extra {mag}%.",
     false, ItemDef::Rarity::Rare, 1, 10, ModEffect::FirstHitCutPct, 50},
    {/*wire=*/68, "autorun_stub", "Autorun Stub", "GAMBLE",
     "{mag}% chance ({magBonus}% Trojan) to raise attack power {mag2}% for the fight. "
     "A Trojan starts with a trap set.",
     false, ItemDef::Rarity::Uncommon, 1, 11, ModEffect::GambleBattlePowerPct, 25, 35,
     "trojan", 30, nullptr, ModEffect::OpeningTraps, 1},
    {/*wire=*/69, "chain_letter", "Chain Letter", "THORNS",
     "Chips any attacker that hits you for {mag} ({magBonus} for Worm, and for hitting its copies "
     "too).",
     false, ItemDef::Rarity::Uncommon, 1, 11, ModEffect::Thorns, 1, 0, "worm", 3, nullptr,
     ModEffect::CopyThorns, 1},

    // --- THE PIRATE BAYOU (tier 2)
    {/*wire=*/5, "solid_state_cache", "Solid-State Cache", "+HP",
     "Raises max Health by {mag}.",
     false, ItemDef::Rarity::Uncommon, 2, 12, ModEffect::MaxHealth, 18},
    {/*wire=*/4, "tpm_chip", "TPM Chip", "+DEF",
     "Raises DEF by {mag}.",
     false, ItemDef::Rarity::Uncommon, 2, 13, ModEffect::Defense, 18},
    {/*wire=*/37, "spoof_header", "Spoof Header", "+SPD",
     "Forged and first in the queue: {mag} initiative ({magBonus} for Phishing).",
     false, ItemDef::Rarity::Uncommon, 2, 14, ModEffect::Speed, 4, 0, "phishing", 4},
    {/*wire=*/38, "escrow_buffer", "Escrow Buffer", "+HP",
     "Raises max Health by {mag} ({magBonus} for Ransomware).",
     false, ItemDef::Rarity::Uncommon, 2, 15, ModEffect::MaxHealth, 22, 0, "ransomware", 24},
    {/*wire=*/19, "botnet_swarm", "Botnet Swarm", "+POW/ATK",
     "Attack power rises {mag}% per equipped Attack move.",
     false, ItemDef::Rarity::Uncommon, 2, 16, ModEffect::AttackCountPowerPct, 6},
    {/*wire=*/47, "junk_padding", "Junk Padding", "+DEF",
     "Padded until nothing matches: raises DEF by {mag} ({magBonus} for Metamorphic).",
     false, ItemDef::Rarity::Uncommon, 2, 16, ModEffect::Defense, 16, 0, "metamorphic", 19},
    {/*wire=*/20, "airgap_ward", "Air-Gap Ward", "+DEF/DEF",
     "DEF rises {mag} per equipped Defend move.",
     false, ItemDef::Rarity::Uncommon, 2, 17, ModEffect::DefendCountDefense, 7},
    {/*wire=*/39, "dropper_payload", "Dropper Payload", "+POW",
     "Raises attack power by {mag}% ({magBonus}% for Trojan, whose strips take {lineMag} more DEF).",
     false, ItemDef::Rarity::Uncommon, 2, 18, ModEffect::PowerPct, 14, 0, "trojan", 20, nullptr,
     ModEffect::DeeperStrips, 8},
    {/*wire=*/40, "fork_spur", "Fork Spur", "THORNS",
     "Chips any attacker that hits you for {mag} ({magBonus} for Worm, and for hitting its copies "
     "too).",
     false, ItemDef::Rarity::Rare, 2, 19, ModEffect::Thorns, 2, 0, "worm", 3, nullptr,
     ModEffect::CopyThorns, 1},
    {/*wire=*/22, "cold_storage", "Cold Storage", "+HP/-SPD",
     "Raises max Health by {mag}; costs {mag2} initiative.",
     false, ItemDef::Rarity::Uncommon, 2, 20, ModEffect::MaxHealth, 30, 2},
    {/*wire=*/21, "tripwire", "Tripwire", "THORNS",
     "Below {mag2}% Health, reflects {mag} damage to any attacker.",
     false, ItemDef::Rarity::Rare, 2, 21, ModEffect::ConditionalThorns, 10, 40},
    // Pierce does nothing to a pet that spent nothing on defence, and a wall can spend Defence
    // points on resisting it (kLevelDefensePierceResist*).
    {/*wire=*/62, "drm_stripper", "DRM Stripper", "PIERCE",
     "Protection was never the product: your hits ignore {mag}% of enemy defence.",
     false, ItemDef::Rarity::Rare, 2, 21, ModEffect::ArmorPiercePct, 12},
    // Every pet hatches with this one installed (ModSlots::starting), so the DEF rows are
    // weighed as what a second slot adds to its 67, and stop a step short for it.
    {/*wire=*/6, "firewall_patch", "Firewall Patch", "+DEF",
     "Raises DEF by {mag}.",
     false, ItemDef::Rarity::Rare, 2, 22, ModEffect::Defense, 67},
    {/*wire=*/15, "watchdog_timer", "Watchdog Timer", "UNLOCK",
     "Never frozen more than {mag} turn.",
     false, ItemDef::Rarity::Epic, 2, 23, ModEffect::WatchdogClamp, 1},

    // --- NET-SEA CROSSING (tier 3)
    {/*wire=*/27, "salvage_rig", "Salvage Rig", "+BITS",
     "Earns {mag} extra Bits from a won fight.",
     false, ItemDef::Rarity::Common, 3, 24, ModEffect::PostBattleBits, 14},
    {/*wire=*/25, "ballast_cache", "Ballast Cache", "+HP",
     "Raises max Health by {mag}.",
     false, ItemDef::Rarity::Uncommon, 3, 25, ModEffect::MaxHealth, 45},
    {/*wire=*/26, "sonar_ping", "Sonar Ping", "+SPD",
     "Raises battle initiative speed by {mag}.",
     false, ItemDef::Rarity::Uncommon, 3, 26, ModEffect::Speed, 7},
    {/*wire=*/71, "lookalike_cert", "Lookalike Cert", "+DEF",
     "Close enough that nobody checks twice: raises DEF by {mag} ({magBonus} for Phishing).",
     false, ItemDef::Rarity::Uncommon, 3, 26, ModEffect::Defense, 23, 0, "phishing", 26},
    {/*wire=*/23, "hardened_shell", "Hardened Shell", "+DEF",
     "Raises DEF by {mag}.",
     false, ItemDef::Rarity::Uncommon, 3, 27, ModEffect::Defense, 25},
    {/*wire=*/41, "bilge_pump", "Bilge Pump", "-FRAG",
     "Pumps the fatigue back overboard: cuts Frag by {mag}%.",
     false, ItemDef::Rarity::Uncommon, 3, 28, ModEffect::FatigueFragCut, 35},
    {/*wire=*/51, "depth_charge_rack", "Depth-Charge Rack", "THORNS",
     "Below {mag2}% Health, reflects {mag} damage to any attacker.",
     false, ItemDef::Rarity::Rare, 3, 29, ModEffect::ConditionalThorns, 12, 42},
    {/*wire=*/72, "ransom_locker", "Ransom Locker", "+HP",
     "Raises max Health by {mag} ({magBonus} for Ransomware, whose ransom locks {lineMag} more "
     "trick move).",
     false, ItemDef::Rarity::Uncommon, 3, 29, ModEffect::MaxHealth, 44, 0, "ransomware", 28, nullptr,
     ModEffect::MoreLockedTricks, 1},
    {/*wire=*/42, "barnacle_plating", "Barnacle Plating", "THORNS",
     "Chips any attacker that hits you for {mag}.",
     false, ItemDef::Rarity::Rare, 3, 30, ModEffect::Thorns, 3},
    {/*wire=*/74, "mass_mailer", "Mailing List", "+POW/ATK",
     "Attack power rises {mag}% per equipped Attack move ({magBonus}% for Worm, which starts with "
     "{lineMag} copy on the rival).",
     false, ItemDef::Rarity::Uncommon, 3, 30, ModEffect::AttackCountPowerPct, 8, 0, "worm", 6, nullptr,
     ModEffect::OpeningCopies, 1},
    {/*wire=*/43, "harpoon_mount", "Harpoon Mount", "+POW",
     "Raises attack power by {mag}%.",
     false, ItemDef::Rarity::Uncommon, 3, 31, ModEffect::PowerPct, 18},
    {/*wire=*/73, "signed_driver", "Signed Driver", "+DEF/DEF",
     "DEF rises {mag} per equipped Defend move ({magBonus} for Trojan).",
     false, ItemDef::Rarity::Uncommon, 3, 31, ModEffect::DefendCountDefense, 11, 0, "trojan", 26},
    {/*wire=*/52, "convoy_escort", "Convoy Escort", "+DEF/DEF",
     "DEF rises {mag} per equipped Defend move.",
     false, ItemDef::Rarity::Uncommon, 3, 32, ModEffect::DefendCountDefense, 11},
    {/*wire=*/44, "distress_beacon", "Distress Beacon", "COMEBACK",
     "Below {mag}% Health, attack power rises {mag2}%.",
     false, ItemDef::Rarity::Rare, 3, 33, ModEffect::LowHealthPowerPct, 25, 30},
    {/*wire=*/63, "hull_auger", "Hull Auger", "PIERCE",
     "Goes in below the waterline: your hits ignore {mag}% of enemy defence.",
     false, ItemDef::Rarity::Rare, 3, 33, ModEffect::ArmorPiercePct, 18},
    {/*wire=*/53, "broadside_array", "Broadside Array", "+POW/ATK",
     "Attack power rises {mag}% per equipped Attack move.",
     false, ItemDef::Rarity::Uncommon, 3, 34, ModEffect::AttackCountPowerPct, 9},
    {/*wire=*/75, "entropy_seed", "Entropy Seed", "GAMBLE",
     "{mag}% chance of {mag2}% more attack power. Metamorphic: {magBonus}%, and it starts with "
     "{lineMag} moves learned.",
     false, ItemDef::Rarity::Rare, 3, 34, ModEffect::GambleBattlePowerPct, 30, 45,
     "metamorphic", 15, nullptr, ModEffect::OpeningLessons, 4},
    {/*wire=*/24, "bundle_stripper", "Bundle Stripper", "1ST-CUT",
     "First hit taken each fight is cut an extra {mag}%.",
     false, ItemDef::Rarity::Rare, 3, 35, ModEffect::FirstHitCutPct, 60},

    // --- NAPSTORRENT MOORS (tier 4)
    {/*wire=*/7, "overclock_chip", "Overclock Chip", "+SPD",
     "Raises battle initiative speed by {mag}; costs {mag2}% power.",
     false, ItemDef::Rarity::Uncommon, 4, 36, ModEffect::Speed, 5, 8},
    {/*wire=*/9, "honeytoken", "Honeytoken", "THORNS",
     "Chips any attacker that hits you for {mag}.",
     false, ItemDef::Rarity::Rare, 4, 37, ModEffect::Thorns, 4},
    {/*wire=*/54, "seedbox_array", "Seedbox Array", "+HP",
     "Always seeding, never asleep: raises max Health by {mag}.",
     false, ItemDef::Rarity::Uncommon, 4, 38, ModEffect::MaxHealth, 68},
    {/*wire=*/10, "cipher_asic", "Cipher ASIC", "+DEF",
     "Raises DEF by {mag} ({magBonus} for Ransomware).",
     false, ItemDef::Rarity::Rare, 4, 39, ModEffect::Defense, 32, 0, "ransomware", 40},
    {/*wire=*/29, "meltdown_core", "Meltdown Core", "COMEBACK",
     "Below {mag}% Health, attack power rises {mag2}%.",
     false, ItemDef::Rarity::Rare, 4, 40, ModEffect::LowHealthPowerPct, 30, 40},
    {/*wire=*/64, "rowhammer", "Rowhammer", "PIERCE",
     "Hits the neighbouring row until something flips: your hits ignore {mag}% of enemy "
     "defence.",
     false, ItemDef::Rarity::Rare, 4, 41, ModEffect::ArmorPiercePct, 24},
    {/*wire=*/30, "zero_day_exploit", "Race Condition", "GAMBLE",
     "{mag}% chance to raise attack power {mag2}% for the whole fight.",
     false, ItemDef::Rarity::Rare, 4, 42, ModEffect::GambleBattlePowerPct, 25, 60},
    {/*wire=*/8, "heat_sink", "Heat Sink", "-FRAG",
     "Cuts battle-fatigue Frag by {mag}%.",
     false, ItemDef::Rarity::Rare, 4, 43, ModEffect::FatigueFragCut, 60},
    {/*wire=*/79, "signature_churn", "Signature Churn", "+SPD",
     "Never twice the same shape: {mag} initiative ({magBonus} for Metamorphic); costs "
     "{mag2}% power.",
     false, ItemDef::Rarity::Rare, 4, 43, ModEffect::Speed, 7, 6, "metamorphic", 5},
    {/*wire=*/55, "decoy_peer", "Decoy Peer", "1ST-CUT",
     "Something else answers first: cuts the fight's first hit an extra {mag}%.",
     false, ItemDef::Rarity::Rare, 4, 44, ModEffect::FirstHitCutPct, 70},
    {/*wire=*/76, "whale_hook", "Whale Hook", "+POW/ATK",
     "{mag}% power per Attack move ({magBonus}% Phishing, whose first hook adds {lineMag} Trust "
     "and takes {lineMag2}% max Health).",
     false, ItemDef::Rarity::Rare, 4, 44, ModEffect::AttackCountPowerPct, 12, 0, "phishing", 7, nullptr,
     ModEffect::FirstHookTrust, 1, 25},
    {/*wire=*/28, "prowlware", "Prowlware", "1ST HIT",
     "Your first damaging hit multiplies by its move's power rank in your kit; weakest is "
     "1x.",
     false, ItemDef::Rarity::Rare, 4, 45, ModEffect::FirstStrikeRankMult, 0},
    {/*wire=*/77, "logic_bomb", "Time Bomb", "ON-KO",
     "It was always going to run: on your KO, blasts the enemy for {mag} ({magBonus} for "
     "Trojan).",
     false, ItemDef::Rarity::Rare, 4, 45, ModEffect::DeathBlast, 9, 0, "trojan", 60},
    // Small, because a fight runs tens of turns and this pays on every one of them.
    {/*wire=*/56, "trickle_charger", "Trickle Charger", "REGEN",
     "Tops itself back up: restores {mag} Health at the start of each of your turns.",
     false, ItemDef::Rarity::Rare, 4, 46, ModEffect::RegenPerTurn, 3},
    {/*wire=*/78, "reseed_loop", "Reseed Loop", "REGEN",
     "The swarm reseeds you: restores {mag} Health at each of your turn-starts ({magBonus} "
     "for Worm).",
     false, ItemDef::Rarity::Rare, 4, 46, ModEffect::RegenPerTurn, 3, 0, "worm", 4},
    // Cuts rather than erases: nothing else in the mitigation stack reaches rot, so the full
    // answer waits for Clean Room.
    {/*wire=*/16, "faraday_cage", "Faraday Cage", "SHIELD",
     "Cuts corruption damage-over-time by {mag}%.",
     false, ItemDef::Rarity::Epic, 4, 47, ModEffect::FaradayCut, 60},

    // --- CASTLE RAPIDSCARE and the DEEPWEB DIVE (tier 5)
    {/*wire=*/33, "backup_uplink", "Backup Uplink", "+BITS",
     "Earns {mag} extra Bits from a won fight.",
     false, ItemDef::Rarity::Rare, 5, 48, ModEffect::PostBattleBits, 20},
    {/*wire=*/11, "deadman_switch", "Deadman Switch", "ON-KO",
     "On your KO, blasts the enemy for {mag}.",
     false, ItemDef::Rarity::Epic, 5, 49, ModEffect::DeathBlast, 12},
    {/*wire=*/13, "ecc_memory", "ECC Memory", "HIT-CAP",
     "No single hit exceeds {mag}% of max Health.",
     false, ItemDef::Rarity::Epic, 5, 50, ModEffect::MaxHitCapPct, 35},
    {/*wire=*/14, "load_balancer", "Load Balancer", "SPLIT",
     "Hits over {mag}% of max Health split - {mag2}% lands next turn.",
     false, ItemDef::Rarity::Epic, 5, 51, ModEffect::LoadBalance, 30, 50},
    {/*wire=*/12, "raid_mirror", "RAID Mirror", "1-SHOT",
     "The hit that would end the fight leaves your pet standing.",
     true, ItemDef::Rarity::Epic, 5, 52, ModEffect::RaidMirror, 0},
    {/*wire=*/57, "bastion_host", "Bastion Host", "+DEF",
     "One hardened way in, and it is watching: raises DEF by {mag}.",
     false, ItemDef::Rarity::Epic, 5, 53, ModEffect::Defense, 82},
    {/*wire=*/45, "ring_zero_shim", "Ring-0 Shim", "FOOTHOLD",
     "Runs your code a ring too deep: {mag} Backdoor marks are always filled. Trojan "
     "pets only.",
     false, ItemDef::Rarity::Epic, 5, 54, ModEffect::BackdoorFoothold, 2, 0,
     nullptr, 0, /*requiresLine=*/"trojan"},
    {/*wire=*/61, "clean_room", "Clean Room", "SHIELD",
     "Nothing gets in that was not invited: cuts corruption damage-over-time by {mag}%.",
     false, ItemDef::Rarity::Epic, 5, 54, ModEffect::FaradayCut, 100},
    {/*wire=*/46, "replication_bus", "Replication Bus", "COPY+",
     "Widens the bus every copy travels: each one is worth {mag}% more. Worm pets only.",
     false, ItemDef::Rarity::Epic, 5, 55, ModEffect::ReplicaWorthPct, 100, 0,
     nullptr, 0, /*requiresLine=*/"worm"},
    {/*wire=*/58, "tarpit_array", "Tarpit Array", "THORNS",
     "Every way in is slow and sticky: chips any attacker that hits you for {mag}.",
     false, ItemDef::Rarity::Rare, 5, 55, ModEffect::Thorns, 7},
    {/*wire=*/31, "phishing_rod", "Phishing Rod", "SIPHON+",
     "A hooked rival loses {mag}% more to lures and handovers, and hands over {lineMag}% max "
     "Health per Trust.",
     false, ItemDef::Rarity::Epic, 5, 56, ModEffect::StealAmplifyPct, 75, 0,
     nullptr, 0, /*requiresLine=*/"phishing", ModEffect::HandoverMaxHealthPct, 4},
    {/*wire=*/65, "dma_breach", "DMA Breach", "PIERCE",
     "Straight to the memory, past every gate the keep has: your hits ignore {mag}% of "
     "enemy defence.",
     false, ItemDef::Rarity::Epic, 5, 56, ModEffect::ArmorPiercePct, 30},
    {/*wire=*/48, "mutation_engine", "Mutation Engine", "MUTATE+",
     "Each new KIND of effect you land pays {mag} stat points. Metamorphic only.",
     false, ItemDef::Rarity::Epic, 5, 57, ModEffect::PolymorphEffectPct, 3, 0,
     nullptr, 0, /*requiresLine=*/"metamorphic"},
    {/*wire=*/32, "extortion_ledger", "Extortion Ledger", "+DEF",
     "Raises DEF by {mag}; an unpaid ransom adds {mag2}%+ power, more the deeper it runs.",
     false, ItemDef::Rarity::Epic, 5, 58, ModEffect::ExtortionLedger, 54, 90,
     nullptr, 0, /*requiresLine=*/"ransomware"},
    {/*wire=*/59, "kernel_panic", "Kernel Panic", "COMEBACK",
     "Nothing left to protect: below {mag}% Health, attack power rises {mag2}%.",
     false, ItemDef::Rarity::Rare, 5, 59, ModEffect::LowHealthPowerPct, 35, 55},
    {/*wire=*/34, "ghost_process", "Ghost Process", "-FRAG",
     "Battle fatigue leaves no trace: cuts Frag by {mag}%.",
     false, ItemDef::Rarity::Epic, 5, 60, ModEffect::FatigueFragCut, 100},
    {/*wire=*/60, "shadow_copy", "Shadow Copy", "REGEN",
     "Keeps a copy nobody can delete: restores {mag} Health at the start of each of your "
     "turns.",
     false, ItemDef::Rarity::Epic, 5, 60, ModEffect::RegenPerTurn, 6},

    // --- THE SILK LODE (tier 6)
    {/*wire=*/80, "crib_sheet", "Crib Sheet", "LEGIBLE",
     "Your override picker stays readable, and in its own order.",
     false, ItemDef::Rarity::Epic, 6, 61, ModEffect::ScrambleWard, 1},
    {/*wire=*/81, "vault_door", "Vault Door", "+DEF",
     "Nothing negotiates with a wall: raises DEF by {mag} ({magBonus} for Ransomware).",
     false, ItemDef::Rarity::Epic, 6, 63, ModEffect::Defense, 61, 0, "ransomware", 56},
    {/*wire=*/82, "spoof_relay", "Spoof Relay", "+POW",
     "Attack power +{mag}% ({magBonus}% for Phishing, whose bubble grows back with {lineMag} more "
     "Trust).",
     false, ItemDef::Rarity::Epic, 6, 65, ModEffect::PowerPct, 26, 0, "phishing", 18, nullptr,
     ModEffect::RegrownTrust, 1},
    {/*wire=*/83, "fork_farm", "Fork Farm", "+HP",
     "Room for one more of everything: +{mag} max Health ({magBonus} for Worm).",
     false, ItemDef::Rarity::Epic, 6, 67, ModEffect::MaxHealth, 60, 0, "worm", 30},
    {/*wire=*/84, "false_flag", "False Flag", "1ST-CUT",
     "The first hit lands on somebody who was never there: cuts it {mag}% ({magBonus}% for "
     "Trojan).",
     false, ItemDef::Rarity::Epic, 6, 69, ModEffect::FirstHitCutPct, 72, 0, "trojan", 18},
    {/*wire=*/85, "recompiler", "Recompiler", "+SPD",
     "It rebuilds itself between swings: +{mag} speed ({magBonus} for Metamorphic).",
     false, ItemDef::Rarity::Epic, 6, 71, ModEffect::Speed, 9, 0, "metamorphic", 6},

    // --- ROCK THE DOCK's own (kTourneyModPool), at the depth of the Bayou it is held in
    {/*wire=*/86, "dongle_reader", "Dongle Reader", "+POW/MOD",
     "Runs on their hardware: attack power +{mag}% for each mod the other pet wears.",
     false, ItemDef::Rarity::Uncommon, 2, 12, ModEffect::RivalModPowerPct, 14},
    {/*wire=*/87, "copy_protection", "Copy Protection", "-STEAL",
     "Your stats do not leave with anyone: steals take {mag}% less from you.",
     false, ItemDef::Rarity::Uncommon, 2, 14, ModEffect::StealGuardPct, 80},
    {/*wire=*/88, "signal_jammer", "Signal Jammer", "JAM",
     "The other pet's line passive stays silent for its first {mag} turns.",
     false, ItemDef::Rarity::Rare, 2, 17, ModEffect::PassiveJam, 12},
    {/*wire=*/89, "modchip", "Modchip", "COPY MODS",
     "Reads what they came with: you fight wearing a copy of every mod the other pet has that "
     "you could use.",
     false, ItemDef::Rarity::Epic, 2, 20, ModEffect::CopyRivalMods},
};
const int kModsCount = sizeof(kMods) / sizeof(kMods[0]);

}  // namespace mal
