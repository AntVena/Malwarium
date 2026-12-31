// version.h: what this build calls itself (kFirmwareVersion), and the number an update must beat
// (kFirmwareVersionCode).
//
// WHICH NUMBER A RELEASE MOVES. The one place the rule is written; the bump tooling
// (tools/versions.py) and the web bundle (web/VERSION) defer to it.
//
//   MAJOR: a release of the device itself, by a deliberate call.
//   MINOR: the player can DO something new: a screen, mode, activity or system. Or the SAVE
//          FORMAT changed (kSaveVersion), the one change a rollback cannot undo.
//   PATCH: everything else: new content in a system that exists, balance, wording, fixes.
//
// `tools/versions.py bump both` moves this and the web bundle's together, and
// `tools/serve_updates.sh --bump fix` bumps and publishes. The publish tools read it here, since an
// image built with other numbers would be published under a version it doesn't report.
#pragma once

#include <cstdint>

#define FW_VERSION_MAJOR 0
#define FW_VERSION_MINOR 118
#define FW_VERSION_PATCH 243

// The outer macro expands its argument to a number before the inner one stringises it.
#define MAL_VERSION_STR_(x) #x
#define MAL_VERSION_STR(x) MAL_VERSION_STR_(x)

namespace mal {

constexpr const char* kFirmwareVersion = "v" MAL_VERSION_STR(FW_VERSION_MAJOR)
                                         "." MAL_VERSION_STR(FW_VERSION_MINOR)
                                         "." MAL_VERSION_STR(FW_VERSION_PATCH);

static_assert(FW_VERSION_MINOR >= 0 && FW_VERSION_MINOR < 1000,
              "FW_VERSION_MINOR must fit three digits (0..999)");
static_assert(FW_VERSION_PATCH >= 0 && FW_VERSION_PATCH < 1000,
              "FW_VERSION_PATCH must fit three digits (0..999); bump MINOR instead");

// The packing every version code uses: this firmware's, a manifest's and the web bundle's. The
// publish repeats it in tools/versions.py, and tools/check_manifest.cpp holds the two together.
constexpr uint32_t packVersion(uint32_t major, uint32_t minor, uint32_t patch) {
    return major * 1000000u + minor * 1000u + patch;
}

constexpr uint32_t kFirmwareVersionCode =
    packVersion(FW_VERSION_MAJOR, FW_VERSION_MINOR, FW_VERSION_PATCH);

}  // namespace mal

#undef MAL_VERSION_STR
#undef MAL_VERSION_STR_
