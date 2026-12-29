// pedia_state.h: the web 'Pedia's state, as JSON, from the LIVE game, for the AP server's GET
// /pedia_state.json (platform/esp32/ap_server.h). Portable, so a gate can check the shape:
// web/fixtures/pedia_state.js, which the front end falls back to with no device.
#pragma once

#include <string>

namespace mal {

class Game;

// Build the full 'Pedia JSON payload for the CURRENT state of `g`. Hand-rolled
// JSON (no library dependency): every string field is escaped, so free text
// (the HackerTag) is always safe to embed.
std::string buildPediaStateJson(const Game& g);

} // namespace mal
