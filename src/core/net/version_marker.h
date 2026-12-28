// version_marker.h: the stamp that says which web 'Pedia is on the card. Firmware has its number
// compiled in, and files on a card do not, so an install writes this beside them and an update
// check reads it back (artifactIsNewer). The device tier does the reading and writing
// (web_bundle.h).
//
//     code=402
//     version=0.4.2
//
// Only `code` is compared. `version` is for the prompt to show. A `#` line is a comment, and an
// unknown key is ignored, so more can be added later.
//
// A marker that is missing or damaged reads as code 0, so the check offers to install again. That
// costs a download at worst, where a damaged manifest could install the wrong thing and is refused
// (update_manifest.h).
#pragma once

#include <cstddef>
#include <cstdint>

namespace mal {

// As UpdateArtifact has it, which is where it is copied from.
struct VersionMarker {
    uint32_t code = 0;
    char version[16] = {0};
};

// The terminator included.
constexpr size_t kVersionMarkerCap = 64;

// `text` need not be terminated. False when it holds no `code`, and `out` is then the empty marker.
bool parseVersionMarker(const char* text, size_t len, VersionMarker* out);

// The length, or 0 and an empty string when it does not fit: a cut-off stamp reads as another
// version.
size_t formatVersionMarker(const VersionMarker& m, char* out, size_t cap);

}  // namespace mal
