// update_source.h: what URL an update check fetches. A stored override if there is one, else the
// compiled-in UPDATE_MANIFEST_URL (config.h).
//
// WHY AN OVERRIDE. The default only changes by the very mechanism it points at, so a device whose
// publish host moved could never be told. The setup page (ap_server.h) is where an operator types
// one, and clear() falls back. In NVS and not the save, so a Factory Reset cannot strand a device.
//
// NO SOURCE AT ALL is legitimate, with an empty default and nothing stored: url() is false, which
// beats fetching a placeholder and reporting a network error.
#pragma once

#include <cstddef>
#include <cstring>

#include "config.h"
#include "core/net/update_source.h"

#if UPDATE_ENABLED
#  include <Preferences.h>
#endif

namespace mal {

class UpdateSource {
public:
    // Fill `out` with the URL to fetch. False (and an empty `out`) when neither an
    // override nor a compiled default exists: the caller must not fetch.
    bool url(char* out, size_t cap) const {
        if (!out || cap == 0) return false;
        out[0] = '\0';
#if UPDATE_ENABLED
        if (loadOverride(out, cap) && out[0] != '\0') return true;
        out[0] = '\0';
        if (std::strlen(UPDATE_MANIFEST_URL) == 0 ||
            std::strlen(UPDATE_MANIFEST_URL) >= cap)
            return false;
        std::strcpy(out, UPDATE_MANIFEST_URL);
        return true;
#else
        return false;
#endif
    }

    // Whether a stored override is what url() would return. The UI's business, so
    // a device pointed somewhere unusual can say so rather than looking stock.
    bool overridden() const {
#if UPDATE_ENABLED
        char buf[kUpdateUrlCap];
        return loadOverride(buf, sizeof(buf)) && buf[0] != '\0';
#else
        return false;
#endif
    }

    // Point this device at a different publish host. Rejects what updateUrlProblem
    // (core/net/update_source.h) does, rather than writing it: a bad override
    // would otherwise silently shadow a working default until someone cleared it.
    bool store(const char* url) {
#if UPDATE_ENABLED
        if (updateUrlProblem(url)) return false;
        Preferences p;
        if (!p.begin(NVS_UPDATE_NAMESPACE, /*readOnly=*/false, NVS_SAVE_PARTITION))
            return false;
        const bool ok = p.putString(NVS_UPDATE_URL_KEY, url) > 0;
        p.end();
        return ok;
#else
        (void)url;
        return false;
#endif
    }

    // Drop the override and fall back to the compiled default.
    void clear() {
#if UPDATE_ENABLED
        Preferences p;
        if (!p.begin(NVS_UPDATE_NAMESPACE, /*readOnly=*/false, NVS_SAVE_PARTITION))
            return;
        p.remove(NVS_UPDATE_URL_KEY);
        p.end();
#endif
    }

private:
#if UPDATE_ENABLED
    bool loadOverride(char* out, size_t cap) const {
        // Zero first: a missing key leaves the caller's buffer untouched, so an
        // absent override would otherwise read as whatever the stack held.
        out[0] = '\0';
        Preferences p;
        if (!p.begin(NVS_UPDATE_NAMESPACE, /*readOnly=*/true, NVS_SAVE_PARTITION))
            return false;
        const size_t n = p.getString(NVS_UPDATE_URL_KEY, out, cap);
        p.end();
        return n > 0;
    }
#endif
};

}  // namespace mal
