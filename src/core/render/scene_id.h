// scene_id.h: the name of a place, so a row can hold one without the code that draws it
// (render/scenes.h). An enum, since a scene is CODE and a name that does not resolve should be a
// compile error. An area or a prize can own one.
//
// `None` is a real answer: the screen keeps its `paper` field.
#pragma once

#include <cstdint>

namespace mal {

enum class SceneId : uint8_t {
    None = 0,
    // The explore ladder, in ladder order. Named by AreaDef::scene.
    CitrusCircuit,
    PirateBayou,
    NetSeaCrossing,
    NapstorrentMoors,
    CastleRapidscare,
    SilkLode,
    // The endless zones, each named by its own row (EndlessZoneDef::scene).
    DeepWebDive,
    DarkWebCrawl,
    // Prize backdrops, which no area names: the half of the roster that is the reason
    // an id cannot hang off AreaDef.
    GridHorizon,
    NeonSubnet,
    PaywallRidge,
    NullPointe,
    ZeroDayShrine,
    MainframeRow,
    // ...and the four an ACHIEVEMENT pays out, each one the room its own family of rows
    // is about: the kitchen the recipes are cooked in, the bench the rig is built on,
    // the mast the spectrum is mapped from, the city the steps add up to.
    TheLine,
    CrtBench,
    GroundStation,
    TraceCity,
    // ...and the three that followed them, on ladders that had paid only Bits and a
    // cache: the hut the board's ciphers are cracked in, the hall the bestiary is kept
    // in, the party the other operators are met at.
    CipherHut,
    SpecimenHall,
    LanParty,
    // Where a CREATURE is at home, derived from its line and how it gets around
    // (content/content_homes.h). What the habitat stands its pet on, and what a fight
    // with no place of its own falls back to.
    KelpDrift,
    BaitShallows,
    CirrusDeck,
    StrataBurrow,
    ServerYard,
    RansomLot,
    Count
};

}  // namespace mal
