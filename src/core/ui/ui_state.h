// ui_state.h: where the player is and which mode they chose. These are here and not beside their
// renderers because `Game` stores them: game.h would otherwise include nine screens for a handful
// of enums. What only a screen and its caller pass belongs with the screen.
#pragma once

#include <cstdint>
#include <vector>

#include "core/model/feeding.h"     // FeedVitals
#include "core/model/maint_run.h"   // MaintKind

namespace mal {

// The submenu a carousel slot opens. carousel.h maps a cursor to one.
enum class SubmenuId { Stat, Items, Games, Expl, Maint, Mods, Arch, Cfg };

// EXPL opens on a picker of these, so every activity stays two presses away however long the ladder
// grows. None is the picker ITSELF.
enum class ExplCat : uint8_t { None, Story, Endless, Arena, Chapters };
// None is a state and not a row, hence the offset.
constexpr int kExplCatRows = 4;
inline ExplCat explCatAt(int row) { return static_cast<ExplCat>(row + 1); }
inline int explCatRow(ExplCat c) { return static_cast<int>(c) - 1; }
// ARENA and CHAPTERS act on B, having one thing behind each.
inline bool explCatHasRows(ExplCat c) {
    return c == ExplCat::Story || c == ExplCat::Endless;
}

// MODS' three pages, and the hub C returns to from any. Practise opens straight into its L3.
enum class LoadoutTab { Hub, Mods, Moves, Practise };

// What a slot's picker lists (ownedMoveList, train_screen.h): what fits it now, or every one of its
// kind.
enum class MoveListScope : uint8_t { Fitting, AllOwned };

// The Hacker face's slots. Which can be opened is Game::hackerSlotAccessible's: MERGE has to be
// bought first.
enum class HackerSlotId { Crew, Profile, Shop, Vault, Merge, Scan, Link, Peers };

enum class UiMode { IconsLabel, IconsOnly, TextOnly };

// How long a screen may sit untouched before the menu collapses to the habitat. One that is read,
// played or decided on holds; one waiting on a network lingers; BySlot leaves it to the entered
// slot.
enum class MenuIdle : uint8_t { Collapses, Lingers, Holds, BySlot };

// The screens behind CFG. ResetHatch acts at once and has none; FactoryReset is only reached by
// the hold of B on System Info.
enum class CfgScreen { SysInfo, HackerTag, Titles,
                       Device, UiMode, CareAlerts, Brightness, Sound, Volume, Theme, Background, Tips, Travel, FormatSd,
                       Radio, Audit, Link, HomeNet, PediaAp, PediaQr,
                       Update, UpdateQr, ResetHatch, FactoryReset };

// The ITEMS tab. The base cycle is by TYPE, and the type-picker upgrade opens the finer CATEGORY
// one (nextItemFilter, item_rows.h).
enum class ItemFilter { All, Food, Buffs, Quest, Keys, Tools, Ingredients };

// LockoutFirst floats what resolves a Lockout to the top, for ITEMS opened from that modal.
enum class ItemOrder { ByGroup, LockoutFirst };


// What a record offers. Selling is the SELL group's, since what it pays depends on the pet being
// raised too.
enum class ArchAction { Store, Deploy, Release };

// What a sold Daemon pays (game_arch_sale.cpp): Bits, or a patch on the ACTIVE pet. Reimage rolls
// an active twin back to its Script with a clean error log; Hotfix clears its care errors.
enum class SaleOffer : uint8_t { Bits, Reimage, Hotfix };
constexpr int kSaleOfferCount = 3;

// ARCH opens on a picker of these, by CREATURE LINE, because one flat list outgrew walking. NewEgg
// and Sell are rows on it, being what people come here to do.
struct ArchGroup {
    enum class Kind : uint8_t { NewEgg, Active, Line, Sell, Records };
    Kind kind = Kind::Active;
    // Into kCreatureLines, for Kind::Line. -1 elsewhere.
    int lineIndex = -1;

    bool operator==(const ArchGroup& o) const {
        return kind == o.kind && lineIndex == o.lineIndex;
    }
};

}  // namespace mal
