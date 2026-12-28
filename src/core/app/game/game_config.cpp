// game_config.cpp: the device settings CFG changes, and the rules over them (part of the
// Game unit split, core/app/game.h). CfgMenu drives them.
#include "core/content/areas/area_defs.h"       // area(): a cleared area pays out its place
#include "core/content/content_backgrounds.h"   // the places an operator owns and picks between
#include "core/content/content_homes.h"         // sceneForCreature: a raised creature brings its own
#include "core/content/content_themes.h"        // the colour sets offered, and what unlocks each
#include "core/app/game.h"

#include <cstdio>
#include <cstring>

#include "tunables.h"
#include "core/render/palette.h"   // setPalTheme: the one place the theme index moves

namespace mal {

void Game::executeFactoryReset(FactoryScope scope) {
    // The wipe runs first, so the egg resetToHatch lays is counted as raised: a wiped device still
    // knows its own pet.
    if (scope == FactoryScope::WipeEverything) wipeDeviceProgress();
    resetToHatch();
}

void Game::setUiMode(UiMode m) {
    if (settings_.setUiMode(m)) settingChanged();
}

void Game::cycleUiMode() {
    setUiMode(static_cast<UiMode>((static_cast<int>(settings_.uiMode) + 1) % 3));
}

void Game::setCareAlerts(bool on) {
    if (settings_.setCareAlerts(on)) settingChanged();
}

const char* Game::themeName() const { return kPalThemeNames[settings_.theme]; }

// The kThemes row that offers palette `index`: the two are ordered separately (content_themes.h).
static int themeRowOf(int index) {
    for (int i = 0; i < kThemeCount; ++i)
        if (palThemeByName(kThemes[i].palette) == index) return i;
    return 0;   // unreached: every palette has its row
}

int Game::themeRow() const { return themeRowOf(settings_.theme); }

bool Game::themeRowUnlocked(int row) const {
    const ThemeDef& t = kThemes[row];
    if (t.source == ThemeSource::Start) return true;
    // Held at some point, not held NOW: selling the chip cannot take the set back.
    return t.earnedById && player_.op.shelves.itemCollected(t.earnedById);
}

uint32_t Game::themesUnlockedMask() const {
    uint32_t m = 0;
    for (int i = 0; i < kThemeCount; ++i)
        if (themeRowUnlocked(i)) m |= 1u << i;
    return m;
}

bool Game::setThemePick(int index) {
    if (!themeRowUnlocked(themeRowOf(index))) return false;
    setPalTheme(index);            // even when unchanged: a load applies through here
    if (index == settings_.theme) return true;
    settings_.theme = index;
    settingChanged();
    return true;
}

void Game::setBrightness(int level) {
    if (settings_.setBrightness(level)) settingChanged();
}

void Game::equipTitle(int sector) {
    player_.op.world.equippedTitle = sector;
    markSaveDirty();
}

// The one safe write of the tag, from the web 'Pedia's rename and the CFG editor alike:
// the editor's own charset, validated up front so a bad value never mutates the live tag.
bool Game::setHackerTag(const char* s) {
    const size_t len = std::strlen(s);
    if (len == 0 || len > static_cast<size_t>(kHackerTagMax)) return false;
    for (size_t i = 0; i < len; ++i) {
        const char c = s[i];
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) return false;
    }
    std::memcpy(player_.op.hackerTag, s, len + 1);
    markSaveDirty();
    return true;
}

bool Game::backgroundOwned(SceneId s) const {
    const BackgroundDef* b = backgroundFor(s);
    if (!b) return false;
    switch (b->source) {
        case BackgroundSource::Start:
            return true;
        case BackgroundSource::Raise:
            // Asked of the roster rather than recorded, so moving a line's home gives its new place
            // to everyone who already raised that line.
            for (const CreatureDef* c : player_.op.shelves.raisedCreatures)
                if (sceneForCreature(*c) == s) return true;
            return false;
        case BackgroundSource::Clear:
            for (int a = 0; a < kAreaCount; ++a)
                if (area(a).scene == s) return player_.op.world.sectorCleared[a];
            return false;
        case BackgroundSource::Bracket:
            return player_.op.tallies.tourneyWins >= b->rung;
        case BackgroundSource::Achieve:
            return b->earnedById && hasAchievement(b->earnedById);
    }
    return false;
}

bool Game::setBackgroundPick(SceneId s) {
    // Refused rather than clamped: landing on a neighbour would be the screen deciding where the
    // operator lives.
    if (s != SceneId::None && !backgroundOwned(s)) return false;
    player_.op.backgroundPick = s;
    settingChanged();
    return true;
}

void Game::announceBackground(SceneId s) {
    // Nothing stores "just earned": each caller asks who owns it before and after the grant.
    const BackgroundDef* b = backgroundFor(s);
    if (!b) return;
    char line[28];
    std::snprintf(line, sizeof(line), "BG: %s", b->name);
    log_.push(LogEventType::ItemGained, line);
    dirty_ = true;
}

}  // namespace mal
