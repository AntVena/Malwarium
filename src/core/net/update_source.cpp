#include "core/net/update_source.h"

#include <cstdio>
#include <cstring>

namespace mal {

const char* updateUrlProblem(const char* url) {
    const size_t scheme = std::strncmp(url, "http://", 7) == 0    ? 7
                          : std::strncmp(url, "https://", 8) == 0 ? 8
                                                                  : 0;
    if (scheme == 0 || url[scheme] == '\0' || url[scheme] == '/')
        return "needs a full http:// or https:// address";
    if (url[std::strcspn(url, " \t\r\n")]) return "an address has no spaces in it";
    if (std::strlen(url) >= kUpdateUrlCap) return "that address is too long to store";
    return nullptr;
}

void updateHost(const char* manifestUrl, char* out, size_t cap) {
    const char* s = manifestUrl ? manifestUrl : "";
    const char* sep = std::strstr(s, "//");
    const char* host = sep ? sep + 2 : s;
    if (!*host) { std::snprintf(out, cap, "NOT SET"); return; }
    size_t n = 0;
    while (host[n] && host[n] != '/' && n < cap - 1) ++n;
    std::memcpy(out, host, n);
    out[n] = '\0';
    if (host[n] && host[n] != '/' && n >= 3) std::strcpy(out + n - 3, "...");
}

bool updateFlasherUrl(const char* manifestUrl, char* out, size_t cap) {
    if (!out || cap == 0) return false;
    out[0] = '\0';
    const char* s = manifestUrl ? manifestUrl : "";
    const size_t len = std::strlen(s);
    if (len == 0) return false;

    // Replace the manifest's own filename with the flasher's directory. The last
    // '/' AFTER the scheme separator is what divides the two: searching from the
    // host start rather than from the beginning is what stops "https://host" (no
    // path at all) from being cut at the "//".
    const char* sep = std::strstr(s, "//");
    const size_t hostStart = sep ? static_cast<size_t>(sep - s) + 2 : 0;
    size_t keep = 0;                       // bytes of `s` to copy, slash included
    for (size_t i = len; i > hostStart; --i)
        if (s[i - 1] == '/') { keep = i; break; }

    static const char kLeaf[] = "flash/";
    // A bare host keeps all of itself and earns the separating slash it lacks.
    const size_t need = (keep ? keep : len) + (keep ? 0 : 1) + sizeof(kLeaf);
    if (need > cap) return false;

    if (keep) {
        std::memcpy(out, s, keep);
        std::strcpy(out + keep, kLeaf);
    } else {
        std::memcpy(out, s, len);
        out[len] = '/';
        std::strcpy(out + len + 1, kLeaf);
    }
    return true;
}

}  // namespace mal
