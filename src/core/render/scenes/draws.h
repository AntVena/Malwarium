// draws.h: one declaration per authored place, for the catalogue.
//
// ADDING A PLACE: a row on SceneId (render/scene_id.h), a declaration here, a row in the table
// (render/scenes.cpp, length-checked against SceneId::Count), and the file that draws it:
// art-direction tables from which a reader could name the place, then primitive calls back to
// front. The machinery is core/render/scene.h, and the house style is pirate_bayou.cpp.
#pragma once

#include "core/render/scene.h"

namespace mal {

class Framebuffer;

void drawCitrusCircuitScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawPirateBayouScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawNetSeaCrossingScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawNapstorrentMoorsScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawCastleRapidscareScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawSilkLodeScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawDeepWebDiveScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawDarkWebCrawlScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawGridHorizonScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawNeonSubnetScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawPaywallRidgeScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawNullPointeScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawZeroDayShrineScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawMainframeRowScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawTheLineScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawCrtBenchScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawGroundStationScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawTraceCityScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawCipherHutScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawSpecimenHallScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawLanPartyScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawKelpDriftScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawBaitShallowsScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawCirrusDeckScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawStrataBurrowScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawServerYardScene(Framebuffer& fb, int beat, const SceneGround& g);
void drawRansomLotScene(Framebuffer& fb, int beat, const SceneGround& g);

}  // namespace mal
