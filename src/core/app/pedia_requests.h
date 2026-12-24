// pedia_requests.h: what a browser on the device's own network asked for, and the text it
// gets back. platform/esp32/ap_server.h owns the sockets, the card and the radio.
#pragma once

#include <string>
#include <vector>

#include "core/device/net_status.h"

namespace mal {

// The bundle's entry page, which "/" and the address the QR advertises both mean.
constexpr const char* kPediaIndex = "index.html";

// The file a request path names, relative to the bundle's folder. Empty when it names
// nothing the bundle may serve: a path that climbs out of the folder would reach the
// captures and ledgers beside it.
std::string bundleFile(const char* uri);

// By extension, for the types the bundle ships.
const char* bundleMimeType(const std::string& file);

struct HeardNetwork {
    std::string ssid;
    int rssi = 0;
    bool open = false;
};

// The setup page's network list. While a sweep is running it says so and is asked again.
// `heard` is one row per access point, strongest first, and a name is listed once however
// many of them carry it.
std::string scanningNetworksJson();
std::string heardNetworksJson(const std::vector<HeardNetwork>& heard);

// The string at `key` in a one-level JSON body, or empty. Reads no escapes, so it is only
// for a value whose own rules allow none (the HackerTag).
std::string jsonStringField(const std::string& body, const char* key);

// Why this network can't be the home network, in the words the page shows, or nullptr when
// it can. An empty passphrase is an open network's.
constexpr size_t kSsidMax = 32;
constexpr size_t kPassphraseMin = 8;   // WPA2's own bounds
constexpr size_t kPassphraseMax = 63;
const char* homeNetworkProblem(const char* ssid, const char* pass);

std::string htmlEscape(const char* text);

// Whether a phone that just joined should be sent to the setup page: there is no home
// network stored, or the last try at the stored one failed.
constexpr bool setupWanted(bool provisioned, NetState lastJoin) {
    return !provisioned || lastJoin == NetState::Failed;
}

}  // namespace mal
