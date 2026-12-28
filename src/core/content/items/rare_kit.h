// The rare kit: the Rare and Epic items that are not pantry staples or cooked dishes. How a family
// is laid out is ITEM_CONTENT_STANDARD.md.
#pragma once

#include "core/content/areas/endless_zone.h"   // kDarkWebZone
#include "core/content/items/pools.h"
#include "core/content/defs.h"

namespace mal::item_table {

using IE = ItemEffect;

inline constexpr ItemDef kRareKitItems[] = {
    //
    // RARE ITEMS --------------------------
    //
    // A DEATH-SAVE, armed for an hour. Read once, as the pet would be overwhelmed
    // (Combat::checkOutcome), it hands back half of MAX Health from wherever the pet ended up, so a
    // blow that buried it deeper than that is past restoring. Spent either way. The RAID Mirror mod
    // is the other thing: it negates a hit.
    {"backup_drive", "Backup Drive", ItemDef::Type::Buff,
     ItemDef::Rarity::Rare,
     "For the days you need a friend in your corner.",
     ItemDef::Context::Anytime, {{IE::Kind::ArmCombatShieldBuff, 60}}},
    
     {"sealed_cache_rare", "Rare Cache", ItemDef::Type::Quest,
     ItemDef::Rarity::Rare,
     "A hit worth getting excited about.",
     ItemDef::Context::Anytime, /*effects=*/{}, /*combatHeal=*/0, /*preEncounterXp=*/0,
     /*bits=*/0, /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::OpenContainer,
     /*category=*/ItemDef::Category::Derive,
     /*dropWeight=*/0, /*cache=*/{/*bits=*/30, /*draws=*/1, /*drawChancePct=*/100,
                kCachePoolRare, poolN(kCachePoolRare), /*findWeight=*/15}},

    // The Backdoor Bell's deeper cousin (items/kit.h).
    {"kernel_bell", "Kernel Bell", ItemDef::Type::Tool,
     ItemDef::Rarity::Rare, "Pops you straight down to the core.",
     ItemDef::Context::Anytime, {{IE::Kind::SetStartDepth, 64}, {IE::Kind::StartDepthPayPct, 100}}},

    // Every win goes this many depths, so a strong pet reaches a real fight sooner. A fresh one
    // replaces what is armed; they do not stack.
    {"deep_learning_module", "Deep-Learning Module", ItemDef::Type::Tool,
     ItemDef::Rarity::Rare, "It's seen enough dives to know which bits to skip.",
     ItemDef::Context::Anytime, {{IE::Kind::ArmDepthMultiplier, 2}, {IE::Kind::DepthStepPayPct, 50}}},

    // The Crawl's own: see the Proxy Spool (items/kit.h).
    {"darknet_spool", "Darknet Spool", ItemDef::Type::Tool,
     ItemDef::Rarity::Rare, "The end of this thread is nowhere anyone admits to.",
     ItemDef::Context::Anytime,
     {{IE::Kind::SetStartDepth, 64, kDarkWebZone}, {IE::Kind::StartDepthPayPct, 100, kDarkWebZone}}},
    {"dual_thread_harness", "Dual-Thread Harness", ItemDef::Type::Tool,
     ItemDef::Rarity::Rare, "Clips your pet to two threads and lets it pick the faster.",
     ItemDef::Context::Anytime,
     {{IE::Kind::ArmDepthMultiplier, 2, kDarkWebZone}, {IE::Kind::DepthStepPayPct, 50, kDarkWebZone}}},
    //
    // EPIC ITEMS --------------------------
    //
     // Food, filed with the food: it fills the pet up every time, and once in a life it also
     // forgets a care mistake.
    {"yubi_cookie", "Yubi-Cookie", ItemDef::Type::Food,
     ItemDef::Rarity::Epic, "It's impossible to hold a grudge when the secret ingredient is love.",
     ItemDef::Context::Anytime,
     {{IE::Kind::RemoveCareMistakeOnce, 1}, {IE::Kind::Hunger, 20},
      {IE::Kind::Happy, 40}}},
    
     // Blocks the NEXT care mistake. Once in a lifetime.
    {"restore_point", "Restore Point", ItemDef::Type::Buff,
     ItemDef::Rarity::Epic, "For the day you wish you could undo yesterday.",
     ItemDef::Context::Anytime, {{IE::Kind::ClearMistakeShieldOnce, 1}}},
    
    // Also the one MOD source a walk finds that is not a boss: `modChancePct` rolls one from every
    // tier, held by its own equip level until the pet is deep enough.
    {"sealed_cache_epic", "Epic Cache", ItemDef::Type::Quest,
     ItemDef::Rarity::Epic,
     "Warm and full and ready to go.",
     ItemDef::Context::Anytime, /*effects=*/{}, /*combatHeal=*/0, /*preEncounterXp=*/0,
     /*bits=*/0, /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::OpenContainer,
     /*category=*/ItemDef::Category::Derive,
     /*dropWeight=*/0, /*cache=*/{/*bits=*/55, /*draws=*/2, /*drawChancePct=*/100,
                kCachePoolEpic, poolN(kCachePoolEpic), /*findWeight=*/5,
                /*modChancePct=*/50}},

    // The standing reward for an ACHIEVEMENT (content_achievements.cpp). findWeight 0: earned and
    // never found, and richer than Epic, since a ladder takes longer to finish.
    {"commend_cache", "Commendation Cache", ItemDef::Type::Quest,
     ItemDef::Rarity::Epic,
     "A thank-you for sticking with it. You earned this.",
     ItemDef::Context::Anytime, /*effects=*/{}, /*combatHeal=*/0, /*preEncounterXp=*/0,
     /*bits=*/0, /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::OpenContainer,
     /*category=*/ItemDef::Category::Derive,
     /*dropWeight=*/0, /*cache=*/{/*bits=*/90, /*draws=*/2, /*drawChancePct=*/100,
                kCachePoolCommend, poolN(kCachePoolCommend), /*findWeight=*/0,
                /*modChancePct=*/60}},

    // The PALETTE CHIPS. Holding one unlocks its colour set in CFG for good (content_themes.h), and
    // it is INERT in the bag (itemGate): applying a theme is not done to the pet. Never sold, and
    // only a commendation drops them.
    // Epic for the two that are somebody else's hardware, Rare for the four that filter the tube
    // you own.
    {"sunset_rom", "Sunset ROM", ItemDef::Type::Quest,
     ItemDef::Rarity::Epic,
     "Neon skies and chrome burned in for good.",
     ItemDef::Context::Anytime, /*effects=*/{}, /*combatHeal=*/0, /*preEncounterXp=*/0,
     /*bits=*/0, /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::Consume,
     /*category=*/ItemDef::Category::Keys},

    {"pocket_lcd", "Pocket LCD", ItemDef::Type::Quest,
     ItemDef::Rarity::Epic,
     "Four shades of green and a whole childhood.",
     ItemDef::Context::Anytime, /*effects=*/{}, /*combatHeal=*/0, /*preEncounterXp=*/0,
     /*bits=*/0, /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::Consume,
     /*category=*/ItemDef::Category::Keys},

    {"phosphor_tube", "Phosphor Tube", ItemDef::Type::Quest,
     ItemDef::Rarity::Rare,
     "Green glow on black glass and a quiet hum.",
     ItemDef::Context::Anytime, /*effects=*/{}, /*combatHeal=*/0, /*preEncounterXp=*/0,
     /*bits=*/0, /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::Consume,
     /*category=*/ItemDef::Category::Keys},

    {"amber_tube", "Amber Tube", ItemDef::Type::Quest,
     ItemDef::Rarity::Rare,
     "Warm orange glow on black glass. Easy on tired eyes.",
     ItemDef::Context::Anytime, /*effects=*/{}, /*combatHeal=*/0, /*preEncounterXp=*/0,
     /*bits=*/0, /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::Consume,
     /*category=*/ItemDef::Category::Keys},

    {"daylight_filter", "Daylight Filter", ItemDef::Type::Quest,
     ItemDef::Rarity::Rare,
     "Crisp and clear even out in the midday sun.",
     ItemDef::Context::Anytime, /*effects=*/{}, /*combatHeal=*/0, /*preEncounterXp=*/0,
     /*bits=*/0, /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::Consume,
     /*category=*/ItemDef::Category::Keys},

    {"redshift_lens", "Redshift Lens", ItemDef::Type::Quest,
     ItemDef::Rarity::Rare,
     "Warms the colours as the sun goes down so your eyes can rest.",
     ItemDef::Context::Anytime, /*effects=*/{}, /*combatHeal=*/0, /*preEncounterXp=*/0,
     /*bits=*/0, /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::Consume,
     /*category=*/ItemDef::Category::Keys},

    // The walk's warp keys: used DURING it, from the B picker, and inert in ITEMS (itemGate).
    {"access_token", "Access Token", ItemDef::Type::Quest,
     ItemDef::Rarity::Uncommon,
     "Proves you're allowed in. No questions asked.",
     ItemDef::Context::Anytime, /*effects=*/{}, /*combatHeal=*/0, /*preEncounterXp=*/0,
     /*bits=*/0, /*walkWarp=*/ItemDef::WalkWarp::Shop, /*use=*/ItemDef::Use::Consume,
     /*category=*/ItemDef::Category::Keys},
    
    // The rest is the point of this one, and how deep it cleans is its Frag effect
    // (resolveSafeRestEvent).
    {"safe_mode_key", "Safe-Mode Key", ItemDef::Type::Quest,
     ItemDef::Rarity::Uncommon,
     "Boots you somewhere quiet with only the essentials running.",
     ItemDef::Context::Anytime,
     /*effects=*/{{ItemEffect::Kind::Frag, -20}}, /*combatHeal=*/0, /*preEncounterXp=*/0,
     /*bits=*/0, /*walkWarp=*/ItemDef::WalkWarp::SafeRest, /*use=*/ItemDef::Use::Consume,
     /*category=*/ItemDef::Category::Keys},
    
    // Two levers on the stat TABLE, so both are TOOLs (ItemDef::Type). Neither works at level 0, or
    // on an off-level point an Epic dish granted (core/model/pet_upgrades.h).
    // A Rollback sheds one earned point and its level, to be ground and rolled again.
    {"rollback", "Rollback", ItemDef::Type::Tool,
     ItemDef::Rarity::Rare,
     "Undo the last thing you were sure about.",
     ItemDef::Context::Anytime, /*effects=*/{}, /*combatHeal=*/0, /*preEncounterXp=*/0,
     /*bits=*/0, /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::Rollback},

    // A Repartition moves an earned point onto a stat the operator names. Nothing is re-ground, so
    // it sits a tier above.
    {"repartition", "Repartition", ItemDef::Type::Tool,
     ItemDef::Rarity::Epic,
     "Same space. Just divided up the way you wanted it.",
     ItemDef::Context::Anytime, /*effects=*/{}, /*combatHeal=*/0, /*preEncounterXp=*/0,
     /*bits=*/0, /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::Repartition},
    
    // --- The USB family ------------------------------------------------------------
    // Every one steers the pet's NEXT evolution through the same port. Only the Ambig and the
    // Hypervisor are sold (Moor-to-Moor, Napstorrent Moors); the rest drop in the Darkweb Crawl
    // and nowhere else (areas/darkweb_crawl/area.cpp).
    // This one guarantees a Process pet its Trojan divert, in place of the kTrojanDivertPct roll.
    {"ambig_usb", "Ambig-USB", ItemDef::Type::Tool,
     ItemDef::Rarity::Epic,
     "Found it in the car park. Surely it's fine to plug in.",
     ItemDef::Context::Anytime, {{IE::Kind::ForceTrojanDivert, 1}},
     /*combatHeal=*/0, /*preEncounterXp=*/0, /*bits=*/1024},

    // The BAD successor at the next branch, whatever the care record. Scarcer than its tier
    // (dropWeight): a run's ending is what the care loop is FOR.
    {"bad_usb", "Bad-USB", ItemDef::Type::Tool,
     ItemDef::Rarity::Epic,
     "Looks like an ordinary stick but it types faster than you do.",
     ItemDef::Context::Anytime, {{IE::Kind::ForceEvolveBranchBad, 1}},
     /*combatHeal=*/0, /*preEncounterXp=*/0, /*bits=*/0,
     /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::Consume,
     /*category=*/ItemDef::Category::Derive, /*dropWeight=*/1},

    // The inverse, and the half that rescues a badly raised pet. The two share one slot.
    {"signed_usb", "Signed-USB", ItemDef::Type::Tool,
     ItemDef::Rarity::Epic,
     "Comes with a manufacturer's seal and a clean conscience.",
     ItemDef::Context::Anytime, {{IE::Kind::ForceEvolveBranchGood, 1}},
     /*combatHeal=*/0, /*preEncounterXp=*/0, /*bits=*/0,
     /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::Consume,
     /*category=*/ItemDef::Category::Derive, /*dropWeight=*/1},

    // Process only: this stage takes {soak} times as long and pays {soak} times the XP. It holds
    // the port shut (item_defs.h's isUsbEffect) until its boundary.
    {"sandbox_usb", "Sandbox-USB", ItemDef::Type::Tool,
     ItemDef::Rarity::Rare,
     "Lets it play somewhere safe for a while before it grows up.",
     ItemDef::Context::Anytime, {{IE::Kind::ArmEvolveSoak, 2}},
     /*combatHeal=*/0, /*preEncounterXp=*/0, /*bits=*/0,
     /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::Consume,
     /*category=*/ItemDef::Category::Derive, /*dropWeight=*/3},

    // The Sandbox's Epic upgrade, and it works on a Script too, where the clock costs DOUBLE the
    // multiplier: that boundary is the one the raise was aimed at. Its price is four Sandbox-USBs
    // and Bits, so it is reached through the Crawl.
    // It is this deep because arming it costs a STAGE: kStagePowerScalePct, a move slot and the
    // Script half of the roster, for as long as it holds.
    {"hypervisor_usb", "Hypervisor-USB", ItemDef::Type::Tool,
     ItemDef::Rarity::Epic,
     "Runs a whole world inside the one it's plugged into.",
     ItemDef::Context::Anytime, {{IE::Kind::ArmEvolveSoakLate, 8}},
     /*combatHeal=*/0, /*preEncounterXp=*/0, /*bits=*/2048},

    // The pet stops evolving, to be kept at a stage for the rack. Never consumed, since no boundary
    // arrives: an Eject-USB or the ARCH rack takes it out.
    {"halt_usb", "Halt-USB", ItemDef::Type::Tool,
     ItemDef::Rarity::Rare,
     "Freezes the moment right where it is.",
     ItemDef::Context::Anytime, {{IE::Kind::ArmEvolveHold, 0}},
     /*combatHeal=*/0, /*preEncounterXp=*/0, /*bits=*/0,
     /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::Consume,
     /*category=*/ItemDef::Category::Derive, /*dropWeight=*/6},

    // The family's undo, and the one thing that goes in over a soak or a hold. Commoner than what
    // it undoes (dropWeight), or the port would be a trap.
    {"eject_usb", "Eject-USB", ItemDef::Type::Tool,
     ItemDef::Rarity::Rare,
     "Pull it out safely and life goes back to normal.",
     ItemDef::Context::Anytime, {{IE::Kind::ClearUsbPort, 0}},
     /*combatHeal=*/0, /*preEncounterXp=*/0, /*bits=*/0,
     /*walkWarp=*/ItemDef::WalkWarp::None, /*use=*/ItemDef::Use::Consume,
     /*category=*/ItemDef::Category::Derive, /*dropWeight=*/8},

    // To THIS PET's best depth (Pet::bestDepth), never the device's.
    {"zeroday_bell", "Checkpoint Bell", ItemDef::Type::Tool,
     ItemDef::Rarity::Epic,
     "Saved at your finest moment and ready to load.",
     ItemDef::Context::Anytime, {{IE::Kind::SetStartDepthToBest, 0}, {IE::Kind::StartDepthPayPct, 100}}},

    // The Deep-Learning Module's upgrade.
    {"deep_learning_core", "Deep-Learning Core", ItemDef::Type::Tool,
     ItemDef::Rarity::Epic, "Trained on more dives than you'll ever take.",
     ItemDef::Context::Anytime, {{IE::Kind::ArmDepthMultiplier, 4}, {IE::Kind::DepthStepPayPct, 100}}},

    {"bookmark_spool", "Bookmark Spool", ItemDef::Type::Tool,
     ItemDef::Rarity::Epic, "Tied off at the furthest place you ever reached.",
     ItemDef::Context::Anytime,
     {{IE::Kind::SetStartDepthToBest, 0, kDarkWebZone}, {IE::Kind::StartDepthPayPct, 100, kDarkWebZone}}},
    {"hyper_thread_harness", "Hyper-Thread Harness", ItemDef::Type::Tool,
     ItemDef::Rarity::Epic, "Four threads, one pet, no idea how it steers.",
     ItemDef::Context::Anytime,
     {{IE::Kind::ArmDepthMultiplier, 4, kDarkWebZone}, {IE::Kind::DepthStepPayPct, 100, kDarkWebZone}}},
};
inline constexpr int kRareKitItemsCount = sizeof(kRareKitItems) / sizeof(kRareKitItems[0]);

}  // namespace mal::item_table
