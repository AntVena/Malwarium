// device_pages.h: the two pages built into the firmware, for a device with no SD card to
// serve the web 'Pedia from. platform/esp32/ap_server.h sends them and answers what they ask.
#pragma once

#include <string>

namespace mal {

// Where the home network, the HackerTag and the update source are typed on a phone.
// `updateUrl` is the address the device checks now, "" when it has none; null leaves the
// field out, on a board that takes no updates.
std::string setupPage(const char* updateUrl);

// Who this device is, for a browser that came for the 'Pedia where there is none. A null
// `species` is an egg; `setupPath` links to the page above, or is null without one.
std::string landingPage(const char* hackerTag, const char* species, const char* setupPath);

}  // namespace mal
