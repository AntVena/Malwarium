// save_store_web.h: browser ISaveStore. The save blob lives in localStorage, and
// one that is missing or unreadable falls back to the baked demo seed.
//
// The storage boundary is the only thing the web target changes about persistence:
// the engine serializes the same versioned blob it writes to NVS on the device
// (core/model/save.h), and this puts the bytes somewhere a browser keeps them. A
// returning visitor resumes their own pet; a first-time one gets the seeded start
// state from generated/demo_save.h (built by tools/gen_demo_save.cpp).
//
// Bytes are held as hex rather than raw: localStorage stores DOMStrings, so a blob
// with embedded NULs and non-UTF-8 bytes cannot go in verbatim. Hex doubles the
// length: a ~1.5KB save becomes ~3KB of string, against a multi-megabyte quota,
// and costs nothing to get right, which base64 does not.
#pragma once

#include <emscripten.h>

#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "generated/demo_save.h"
#include "core/device/platform.h"
#include "core/model/save.h"

namespace mal {

// The localStorage key. Namespaced so a page on the same origin serving anything
// else cannot collide with it.
inline constexpr const char* kWebSaveKey = "malwarium.save.v1";

// Naming localStorage at all throws where the browser blocks site data, so every touch of it
// is guarded: the demo then plays on the seed and forgets it on a reload.
EM_JS(char*, malWebSaveRead, (const char* key), {
    try {
        const s = localStorage.getItem(UTF8ToString(key));
        return s === null ? 0 : stringToNewUTF8(s);
    } catch (e) {
        return 0;
    }
});

EM_JS(void, malWebSaveWrite, (const char* key, const char* hex), {
    try {
        localStorage.setItem(UTF8ToString(key), UTF8ToString(hex));
    } catch (e) {
        console.warn('malwarium: save failed', e);
    }
});

EM_JS(void, malWebSaveClear, (const char* key), {
    try { localStorage.removeItem(UTF8ToString(key)); } catch (e) {}
});

class WebSaveStore : public ISaveStore {
public:
    // The visitor's own save, or the baked seed when they have none the engine can read. The
    // engine answers an unreadable save with a fresh egg, which on this page is half an hour
    // of nothing to do, so a save too old or too broken is passed over here. The seed is a
    // save like any other: both start states travel the same path into the engine.
    std::vector<uint8_t> load() override {
        if (char* hex = malWebSaveRead(kWebSaveKey)) {
            std::vector<uint8_t> own = fromHex(hex);
            std::free(hex);
            SaveData readable;
            if (deserializeSave(own, readable)) return own;
        }
        return {kDemoSaveBlob, kDemoSaveBlob + kDemoSaveBlobLen};
    }

    bool save(const std::vector<uint8_t>& data) override {
        malWebSaveWrite(kWebSaveKey, toHex(data).c_str());
        return true;
    }

    // Drops the visitor's progress so the next load() falls back to the seed again:
    // what the shell's START OVER control calls before reloading the page.
    void clear() override { malWebSaveClear(kWebSaveKey); }

private:
    static std::string toHex(const std::vector<uint8_t>& d) {
        static const char* kDigits = "0123456789abcdef";
        std::string s;
        s.reserve(d.size() * 2);
        for (uint8_t b : d) { s += kDigits[b >> 4]; s += kDigits[b & 0x0f]; }
        return s;
    }

    // Returns empty on anything malformed, which reads as no save.
    static std::vector<uint8_t> fromHex(const char* s) {
        const size_t n = std::strlen(s);
        std::vector<uint8_t> out;
        if (n == 0 || n % 2 != 0) return out;
        out.reserve(n / 2);
        for (size_t i = 0; i < n; i += 2) {
            const int hi = hexVal(s[i]), lo = hexVal(s[i + 1]);
            if (hi < 0 || lo < 0) { out.clear(); return out; }
            out.push_back(static_cast<uint8_t>((hi << 4) | lo));
        }
        return out;
    }

    static int hexVal(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }
};

} // namespace mal
