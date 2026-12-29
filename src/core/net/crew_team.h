// crew_team.h: the side a crew is on. Here, below the content table that uses it
// (content_crews.h), because a HELLO carries it.
#pragma once

#include <cstdint>

namespace mal {

// Blue defends and Red attacks. Told apart by word and glyph, never by colour alone.
enum class CrewTeam : uint8_t { Blue, Red };

}  // namespace mal
