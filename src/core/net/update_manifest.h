// update_manifest.h: the published list of downloadable artifacts, parsed. Pure.
//
// A LIST, since the web bundle goes stale apart from the firmware: each row has its own version,
// and is matched by `id` and never by position, so a new kind of artifact shifts nothing on an
// older device.
//
// WHAT THE HASH IS. It catches a corrupted or truncated DOWNLOAD. There is NO code signing, so it
// does not stop a hostile network: whoever can rewrite an artifact can rewrite the manifest. An
// accepted trade.
//
// Strict on purpose: a captive portal answers with a login page, and anything of the wrong shape is
// rejected whole.
#pragma once

#include <cstddef>
#include <cstdint>

#include "core/device/update_status.h"
#include "core/is_index.h"
#include "core/net/update_source.h"   // kUpdateUrlCap

namespace mal {

// One downloadable thing. Fixed-size fields: this is parsed on a device where a
// heap allocation per manifest row buys nothing.
struct UpdateArtifact {
    char id[16] = {0};        // "firmware" | "web": what the row IS
    char version[16] = {0};   // display string ("0.4.2"), shown in the prompt
    uint32_t code = 0;        // packed monotonic int; THIS is what gets compared
    char url[kUpdateUrlCap] = {0};   // absolute, so moving hosts is a manifest edit
    uint32_t size = 0;        // bytes, so the device can refuse before it starts
    uint8_t sha256[32] = {0}; // integrity of the download (see the banner)
};

enum class ManifestParse : uint8_t {
    Ok,
    Malformed,    // not JSON, or not the shape we publish (portal page, truncation)
    NoArtifacts,  // valid JSON, empty list: nothing is published yet
    TooMany,      // more rows than kMaxArtifacts; the ones that fit are usable
};

class UpdateManifest {
public:
    // Four is two more than we publish. A device that meets a manifest from a
    // later firmware keeps the rows it understands rather than failing the check.
    static constexpr int kMaxArtifacts = 4;

    // Parse `len` bytes at `json` (need not be NUL-terminated). Any row missing a
    // field, carrying a malformed SHA-256, or claiming a zero size is REJECTED:
    // without signing the hash is the only integrity check there is, so a row that
    // can't be verified is not installable and must never reach the caller.
    // Leaves the previous contents cleared regardless of outcome.
    ManifestParse parse(const char* json, size_t len);

    int count() const { return count_; }
    const UpdateArtifact* artifact(int i) const {
        return isIndex(i, count_) ? &items_[i] : nullptr;
    }
    // Look a row up by what it is. The only way callers should reach an artifact.
    const UpdateArtifact* byId(const char* id) const;

private:
    UpdateArtifact items_[kMaxArtifacts];
    int count_ = 0;
};

// Whether `a` is worth offering, given what's installed. One comparison point, so
// the firmware check and the web-bundle check can't drift apart, and so "newer"
// always means strictly newer (re-offering an equal build is how an update prompt
// becomes noise the operator learns to dismiss).
bool artifactIsNewer(const UpdateArtifact& a, uint32_t installedCode);

// What a check has to say about a list it read: which artifacts are newer than the ones
// installed. A web code of 0 is a bundle with no marker, which is offered a re-install.
UpdateStatus updatesOffered(const UpdateManifest& man, uint32_t firmwareCode, uint32_t webCode);

}  // namespace mal
