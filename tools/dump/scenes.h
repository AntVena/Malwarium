// scenes.h: the screens a dump can land on, one function each, by the file that holds them.
// Every one starts from the idle habitat its presets left (presets.h) and ends on the
// frame to draw. tools/dump_frame.cpp owns the table of words that pick between them.
#pragma once
#include "session.h"

namespace mal::dump {

// menu_scenes.cpp: the Pet face's menus.
void feedScene(Session& session);
void rollbackScene(Session& session);
void repartitionScene(Session& session);
void statScene(Session& session);
void cacheScene(Session& session);
void itemsScene(Session& session);
void maintScene(Session& session);
void archScene(Session& session);
void modsScene(Session& session);
void loadoutScene(Session& session);
void trainScene(Session& session);
void bottomScene(Session& session);
void carouselScene(Session& session);

// cfg_scenes.cpp: the settings tree.
void cfgScene(Session& session);

// hacker_scenes.cpp: the Hacker face and its slots.
void hackerScene(Session& session);

// game_scenes.cpp: the ARCADE, the DECRYPTOGRAM and the five egg games.
void arcadeScene(Session& session);
void cryptogramScene(Session& session);
void decryptionScene(Session& session);
void clutchScene(Session& session);
void isolationScene(Session& session);
void chromaScene(Session& session);

// life_scenes.cpp: the pet's own milestones.
void csfScene(Session& session);
void hatchRevealScene(Session& session);
void evolveScene(Session& session);

// fight_scenes.cpp: the combat screen, entered without a walk.
void simBattleScene(Session& session);
void combatScene(Session& session);
void versusScene(Session& session);

// expl_scenes.cpp: EXPL's own screens, before anything is armed.
void deepWebScene(Session& session);
void farmScene(Session& session);
void divePrepScene(Session& session);
void explScene(Session& session);
void storyScene(Session& session);
void dockScene(Session& session);

// walk_scenes.cpp: an armed walk, and what it runs into.
void exploreScene(Session& session);
void exploreCtlScene(Session& session);
void warpScene(Session& session);
void encounterScene(Session& session);
void wildCombatScene(Session& session);
void wifiScene(Session& session);
void shiboleetScene(Session& session);
void rankScene(Session& session);
void shopScene(Session& session);
void modShopScene(Session& session);
void outroScene(Session& session);
void postEncounterScene(Session& session);

} // namespace mal::dump
