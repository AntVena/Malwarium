// qr_screen.h: the pages that hand an address to something that can open it. This device has no
// browser, so the setup portal, the 'Pedia and the USB flasher each reach a phone or a
// computer as a scannable code.
#pragma once

#include <cstdint>

namespace mal {

class Framebuffer;

// L3 USB-flasher QR, reached from the UPDATES screen's last row. Encodes the
// address updateFlasherUrl derives from `manifestUrl` and says the two things a
// scanner can't: that the page needs Chrome on a computer, and that A is held
// down while the cable goes in. C exits.
void drawUpdateQr(Framebuffer& fb, const char* manifestUrl);

// Whether a home network is stored, which is what drops the setup page below.
enum class HomeNetwork : uint8_t { Unsaved, Saved };

// L3 'Pedia QR: real, scannable QR pages the player cycles with A, in step order.
// Page 0 = join the local AP (WIFI: payload), then the home-network setup page
// while none is stored, then the 'Pedia URL. Reached by turning the AP on
// (PEDIA AP → ON). The AP address is fixed (192.168.4.1), so every code is static.
void drawPediaQr(Framebuffer& fb, int page, HomeNetwork home);

// How many QR pages the carousel offers, so the input handler and the renderer
// agree on what A wraps at. The setup step drops out once a network is stored.
int pediaQrPages(HomeNetwork home);

} // namespace mal
