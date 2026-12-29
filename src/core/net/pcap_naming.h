// pcap_naming.h: the filename a captured network's .pcap gets. Pure.
//
// Named after the NETWORK, so each one has one file and the better capture of it is what the card
// keeps (keepBetterCapture). The capture path only hears data frames, so the SSID comes from the
// passive scan (SsidCache, net_sniff.h) and may be missing.
#pragma once

#include <cstddef>
#include <cstdint>

namespace mal {

// Keeps [A-Za-z0-9_-], maps every other byte to '_', and stops after `maxLen` characters or
// `outCap - 1`. Null or empty writes "". Returns the characters written.
size_t sanitizeForFilename(const char* raw, char* out, size_t outCap, size_t maxLen);

// "<prefix><ssid>_<last three BSSID octets>.pcap" (e.g. "HomeWiFi_6736b6.pcap"), so two access
// points sharing an SSID get two files; the whole BSSID with no SSID. A null `prefix` is empty.
// Truncates to `outCap`.
void buildPcapFilename(char* out, size_t outCap, const char* prefix,
                        const uint8_t bssid[6], const char* ssid);

}  // namespace mal
