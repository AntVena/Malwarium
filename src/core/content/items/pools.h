// pools.h: the pools the item table's caches draw from, and the walk's own loot event (kLootPool).
// The common tiers hand over consumables, and the higher ones add the scarce utility items. An item
// that isn't shop-stocked, starting kit or a walk find has to appear in one of these (a gate
// asserts it).
//
// A bare `{"id"}` draws at the item's own ItemDef::dropWeight, and that falls back to its rarity. A
// weight here is the exception, for a pool that wants it at another frequency.
#pragma once

#include "core/content/defs.h"

namespace mal::item_table {

inline constexpr LootEntry kCachePoolCommon[]   = {{"dyno_nuggets"}, {"tortilla_chip"},
                                                   {"null_noodles"}, {"decrypt_key"},
                                                   // The common half of the pantry.
                                                   {"spam"}, {"breadcrumbs"}, {"c_salt"},
                                                   {"grepsed_oil"}, {"cronstarch"},
                                                   {"boolean_cubes"}, {"vanilla_extract"},
                                                   {"polltatoes"}, {"regeggs"}, {"data_leek"},
                                                   {"spoiled_macrol"},
                                                   {"universal_cereal_box"},
                                                   {"self_signed_flour"}, {"shellots"},
                                                   {"linkguine"}, {"jailapeno"},
                                                   {"churned_butter"},
                                                   {"bytesteak_tomatoes"}, {"gherkins"},
                                                   {"cruds"}, {"bootmeal"},
                                                   {"garlic_escapes"}, {"grepefruit"},
                                                   {"red_herring"},
                                                   // The third shelf's common half.
                                                   {"parsenips"}, {"romaine"}, {"bitroot"},
                                                   {"swiss_chard"}, {"string_beans"},
                                                   {"snap_peas"}, {"squash"},
                                                   {"raidicchio"}, {"awkra"},
                                                   {"kaliflower"}, {"archichoke"},
                                                   {"flatpak_choi"}, {"capsicum"},
                                                   {"peppermint"}, {"nixtamal"},
                                                   {"pingapple"}, {"plaintain"},
                                                   {"cloudberries"}, {"lintils"},
                                                   {"perl_barley"}, {"basicmati_rice"},
                                                   {"vpenne"}, {"unmonitored_oats"},
                                                   {"yamls"}, {"chia_seeds"},
                                                   {"cinnamon"}, {"mixins"}, {"nibbles"},
                                                   {"humbugs"}, {"burp_sweets"},
                                                   {"peer_drops"}};
inline constexpr LootEntry kCachePoolUncommon[] = {{"dyno_nuggets"}, {"r007_b33r"},
                                                   {"sinkhole_trap"}, {"pwnzu_sauce"},
                                                   {"osi_dip"},
                                                   {"decryptogram"},
                                                   // The uncommon half of the pantry.
                                                   {"java"}, {"kernel_oil"},
                                                   {"syntactic_sugar"}, {"applets"},
                                                   {"root_veg"}, {"fresh_macrol"},
                                                   {"desalinated_c_salt"}, {"papaya"},
                                                   {"mozillarella"}, {"imaple_syrup"},
                                                   {"double_precision_cream"}, {"cocoa"},
                                                   {"rubber_ducks"},
                                                   // The third shelf's uncommon half.
                                                   {"epoch_dates"}, {"dotfigs"},
                                                   {"apiricot"}, {"raspberry_pis"},
                                                   {"table_grapes"},
                                                   {"minified_beef"},
                                                   {"saasage"}, {"packed_sardines"},
                                                   {"natto"},
                                                   {"macadamia"}, {"cache_ews"},
                                                   {"squid_ink"}, {"leaf_node_tea"}};
inline constexpr LootEntry kCachePoolRare[]     = {{"backup_drive"}, {"sinkhole_trap"},
                                                   {"rollback"}, {"decryptogram"},
                                                   // THE SCARCE SHELF: the six staples the EPIC
                                                   // dishes want, one apiece. An Epic dish is only
                                                   // as makeable as its scarcest ingredient, so
                                                   // this pool and a thinned walk drop are the
                                                   // throttle on how many permanent upgrades a
                                                   // player can cook.
                                                   {"honeypot_yogurt"}, {"lambda_chops"},
                                                   {"file_mignon"}, {"paramesan"},
                                                   {"silicon_wafers"},
                                                   {"marshalled_mallows"}};
inline constexpr LootEntry kCachePoolEpic[]     = {{"rollback"}, {"repartition"}, {"yubi_cookie"},
                                                   {"backup_drive"}, {"restore_point"}};
// What one PALETTE CHIP draws at: the six are about as likely as the consumables beside them, and a
// device that has them all is back to those.
inline constexpr int kChipDrawWeight = 6;

// What an achievement pays out, which is earned by a whole ladder and so hands over the scarce
// per-lifetime shields, and not what a found cache already gives.
//
// The PALETTE CHIPS each unlock a colour set for good (content_themes.h). drawLoot weighs one whose
// set is already unlocked at 0, so at kChipDrawWeight they are a bit under half the pool while any
// remain and none of it after.
inline constexpr LootEntry kCachePoolCommend[]  = {{"restore_point"}, {"yubi_cookie"},
                                                   {"ambig_usb"}, {"rollback"},
                                                   {"repartition"},
                                                   {"sunset_rom", kChipDrawWeight},
                                                   {"phosphor_tube", kChipDrawWeight},
                                                   {"amber_tube", kChipDrawWeight},
                                                   {"daylight_filter", kChipDrawWeight},
                                                   {"pocket_lcd", kChipDrawWeight},
                                                   {"redshift_lens", kChipDrawWeight}};
template <int N>
constexpr int poolN(const LootEntry (&)[N]) { return N; }
// What a staple draws at in kLootPool, in place of its own dropWeight: at full weight the pantry
// would crowd the scarce utility items out of the walk, their surest source.
inline constexpr int kStapleWalkWeight = 8;
// ...and what the six SCARCE staples draw at (kCachePoolRare), a quarter of an ordinary one: an
// Epic dish stays cookable without a cache, just slowly. This decides how fast a player can hand a
// pet a permanent upgrade.
inline constexpr int kRareStapleWalkWeight = 2;

// The walk loot-cache event's own pool (Game::grantLootReward + the Wi-Fi sleeping-
// guardian / open-cache sub-outcomes), and the legacy `sealed_cache`'s draw. The depth
// gear is on no pool here: each endless zone drops its own (EndlessZoneDef::gearLoot).
inline constexpr LootEntry kLootPool[] = {{"dyno_nuggets"}, {"tortilla_chip"},
    {"pwnzu_sauce"}, {"backup_drive"}, {"rollback"}, {"repartition"}, {"osi_dip"},
    {"decryptogram"},
    // The pantry, thinned to kStapleWalkWeight apiece: see the note on that constant.
    {"spam", kStapleWalkWeight}, {"breadcrumbs", kStapleWalkWeight},
    {"c_salt", kStapleWalkWeight}, {"grepsed_oil", kStapleWalkWeight},
    {"cronstarch", kStapleWalkWeight}, {"boolean_cubes", kStapleWalkWeight},
    {"vanilla_extract", kStapleWalkWeight}, {"polltatoes", kStapleWalkWeight},
    {"regeggs", kStapleWalkWeight}, {"data_leek", kStapleWalkWeight},
    {"spoiled_macrol", kStapleWalkWeight},
    {"universal_cereal_box", kStapleWalkWeight}, {"java", kStapleWalkWeight},
    {"kernel_oil", kStapleWalkWeight}, {"syntactic_sugar", kStapleWalkWeight},
    {"applets", kStapleWalkWeight}, {"root_veg", kStapleWalkWeight},
    {"fresh_macrol", kStapleWalkWeight},
    {"desalinated_c_salt", kStapleWalkWeight},
    {"self_signed_flour", kStapleWalkWeight}, {"shellots", kStapleWalkWeight},
    {"linkguine", kStapleWalkWeight}, {"jailapeno", kStapleWalkWeight},
    {"churned_butter", kStapleWalkWeight},
    {"bytesteak_tomatoes", kStapleWalkWeight}, {"gherkins", kStapleWalkWeight},
    {"cruds", kStapleWalkWeight}, {"bootmeal", kStapleWalkWeight},
    {"garlic_escapes", kStapleWalkWeight}, {"grepefruit", kStapleWalkWeight},
    {"red_herring", kStapleWalkWeight}, {"papaya", kStapleWalkWeight},
    {"mozillarella", kStapleWalkWeight}, {"imaple_syrup", kStapleWalkWeight},
    {"double_precision_cream", kStapleWalkWeight}, {"cocoa", kStapleWalkWeight},
    {"rubber_ducks", kStapleWalkWeight},
    {"honeypot_yogurt", kRareStapleWalkWeight},
    {"parsenips", kStapleWalkWeight}, {"romaine", kStapleWalkWeight},
    {"bitroot", kStapleWalkWeight}, {"swiss_chard", kStapleWalkWeight},
    {"string_beans", kStapleWalkWeight}, {"snap_peas", kStapleWalkWeight},
    {"squash", kStapleWalkWeight}, {"raidicchio", kStapleWalkWeight},
    {"awkra", kStapleWalkWeight}, {"kaliflower", kStapleWalkWeight},
    {"archichoke", kStapleWalkWeight}, {"flatpak_choi", kStapleWalkWeight},
    {"capsicum", kStapleWalkWeight}, {"peppermint", kStapleWalkWeight},
    {"nixtamal", kStapleWalkWeight}, {"pingapple", kStapleWalkWeight},
    {"plaintain", kStapleWalkWeight}, {"cloudberries", kStapleWalkWeight},
    {"lintils", kStapleWalkWeight}, {"perl_barley", kStapleWalkWeight},
    {"basicmati_rice", kStapleWalkWeight}, {"vpenne", kStapleWalkWeight},
    {"unmonitored_oats", kStapleWalkWeight}, {"yamls", kStapleWalkWeight},
    {"chia_seeds", kStapleWalkWeight}, {"cinnamon", kStapleWalkWeight},
    {"mixins", kStapleWalkWeight}, {"nibbles", kStapleWalkWeight},
    {"humbugs", kStapleWalkWeight}, {"burp_sweets", kStapleWalkWeight},
    {"peer_drops", kStapleWalkWeight}, {"epoch_dates", kStapleWalkWeight},
    {"dotfigs", kStapleWalkWeight}, {"apiricot", kStapleWalkWeight},
    {"raspberry_pis", kStapleWalkWeight}, {"table_grapes", kStapleWalkWeight},
    {"lambda_chops", kRareStapleWalkWeight}, {"file_mignon", kRareStapleWalkWeight},
    {"minified_beef", kStapleWalkWeight}, {"saasage", kStapleWalkWeight},
    {"packed_sardines", kStapleWalkWeight}, {"natto", kStapleWalkWeight},
    {"paramesan", kRareStapleWalkWeight}, {"macadamia", kStapleWalkWeight},
    {"cache_ews", kStapleWalkWeight}, {"squid_ink", kStapleWalkWeight},
    {"leaf_node_tea", kStapleWalkWeight}, {"silicon_wafers", kRareStapleWalkWeight},
    {"marshalled_mallows", kRareStapleWalkWeight}};
inline constexpr int kLootPoolCount = poolN(kLootPool);

// What a won arcade run finds for the pet's bowl: food that lifts Happiness, snacks to eat as they
// are and the sweet half of the pantry to cook with. Every row must lift it (a gate asserts it).
inline constexpr LootEntry kArcadeTreatPool[] = {
    {"tortilla_chip"}, {"osi_dip"}, {"pwnzu_sauce"}, {"r007_b33r"},
    {"universal_cereal_box"}, {"syntactic_sugar"}, {"papaya"}, {"imaple_syrup"}, {"cocoa"},
    {"cloudberries"}, {"raspberry_pis"}, {"dotfigs"}, {"apiricot"}, {"table_grapes"},
    {"epoch_dates"}, {"mixins"}, {"nibbles"}, {"humbugs"}, {"burp_sweets"}, {"peer_drops"},
    {"leaf_node_tea"}, {"peppermint"}, {"pingapple"}, {"marshalled_mallows"}};
inline constexpr int kArcadeTreatPoolCount = poolN(kArcadeTreatPool);

}  // namespace mal::item_table

namespace mal {
using item_table::kArcadeTreatPool;
using item_table::kArcadeTreatPoolCount;
using item_table::kLootPool;
using item_table::kLootPoolCount;
}  // namespace mal
