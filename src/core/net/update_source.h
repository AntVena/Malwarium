// update_source.h: what the address this device checks for updates says about its host.
#pragma once

#include <cstddef>

namespace mal {

// The host part of a manifest address ("https://box.local:8000/dist/manifest.json" gives
// "box.local:8000"), ending in "..." when `out` is too short for it. An empty address
// reads "NOT SET", so a screen never shows a blank the reader has to interpret.
// `out` is always NUL-terminated.
void updateHost(const char* manifestUrl, char* out, size_t cap);

// Where the USB flasher lives, derived from the manifest address this device
// already checks: the publish host serves both, so `.../manifest.json` becomes
// `.../flash/` and nobody has to configure the same host twice. A device pointed
// at a fork, or at a laptop, gets that host's flasher for free.
//
// False (and an empty `out`) when there is no source to derive from, or the
// result wouldn't fit: a device with nowhere to look has no page to offer, and
// the UPDATES screen already says so.
bool updateFlasherUrl(const char* manifestUrl, char* out, size_t cap);

}  // namespace mal
