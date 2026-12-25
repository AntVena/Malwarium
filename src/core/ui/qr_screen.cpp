#include "core/ui/qr_screen.h"

#include <cstdio>

#include "core/net/update_source.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/qrcodegen.h"
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

namespace {

constexpr int kQrTop = 28;
constexpr int kQrRoom = 124;   // the square the code and its light border fit in

// A code is dark on light in every theme, since a scanner need not read one the other way
// round: the paper is the light one in the sets drawn dark on light, the ink in the rest.
struct QrInks {
    Pal field, module;
};
QrInks qrInks() {
    const bool darkInk = luminance(palColor(Pal::INK)) < luminance(palColor(Pal::PAPER));
    return darkInk ? QrInks{Pal::PAPER, Pal::INK} : QrInks{Pal::INK, Pal::PAPER};
}

// Encode `text` and draw it as a real QR code (Nayuki qrcodegen, MIT), as large as the room
// allows. False only if it would not encode, which no caller's address is long enough for.
bool drawQrCode(Framebuffer& fb, const char* text) {
    // Stack buffers, sized for the longest payload any caller can hand over: a stored
    // update source is capped at 160 characters and the flasher address is derived from
    // one, which is what sets the ceiling (~2x408B).
    constexpr int kMaxVer = 10;
    uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(kMaxVer)];
    uint8_t tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(kMaxVer)];
    if (!qrcodegen_encodeText(text, tmp, qr, qrcodegen_Ecc_MEDIUM,
                              qrcodegen_VERSION_MIN, kMaxVer,
                              qrcodegen_Mask_AUTO, /*boostEcl=*/true))
        return false;
    constexpr int kQuiet = 4;                         // the light border the standard asks for
    const int n = qrcodegen_getSize(qr);              // modules per side
    const int total = n + 2 * kQuiet;
    const int scale = kQrRoom / total > 1 ? kQrRoom / total : 1;
    const int dim = total * scale;
    const int ox = (kActiveW - dim) / 2;
    const QrInks inks = qrInks();
    fb.fillRect(ox, kQrTop, dim, dim, palColor(inks.field));
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            if (qrcodegen_getModule(qr, x, y))
                fb.fillRect(ox + (x + kQuiet) * scale, kQrTop + (y + kQuiet) * scale,
                            scale, scale, palColor(inks.module));
    return true;
}

// One code and what the person holding the scanner needs told, under a header that names it.
struct QrPage {
    const char* title;
    const char* payload;
    const char* does;     // what scanning it does
    const char* note;     // what the scanner can't say
    Pal noteInk = Pal::INK_DIM;
};
void drawQrPage(Framebuffer& fb, const QrPage& page, const char* hint) {
    drawHeaderBand(fb, page.title);
    if (drawQrCode(fb, page.payload)) {
        drawTextCentered(fb, kQrTop + kQrRoom + 6, page.does, palColor(Pal::INK));
        drawTextCentered(fb, kQrTop + kQrRoom + 18, page.note, palColor(page.noteInk));
    } else {
        drawTextCentered(fb, kQrTop + 60, "QR ENCODE FAILED", palColor(Pal::WARN));
    }
    drawButtonHintCentered(fb, kQrTop + kQrRoom + 32, hint, palColor(Pal::INK));
}

// The 'Pedia's steps in the order they happen. The join SSID matches config.h AP_SSID
// (default "Malwarium"), an open AP, hence T:nopass. Setup sits in the middle because it is
// the second thing that happens on a fresh device and the phone is already on the AP by then.
constexpr QrPage kJoin = {"QR: JOIN WI-FI", "WIFI:S:Malwarium;T:nopass;;",
                          "SCAN TO JOIN 'MALWARIUM'", "OPEN WI-FI (NO PASSWORD)"};
constexpr QrPage kSetUp = {"QR: SET UP WI-FI", "http://192.168.4.1/setup",
                           "SCAN TO SET UP INTERNET", "TYPE YOUR WI-FI PASSWORD"};
constexpr QrPage kPedia = {"QR: OPEN PEDIA", "http://192.168.4.1/pedia",
                           "SCAN TO OPEN PEDIA", "192.168.4.1/PEDIA"};

}  // namespace

int pediaQrPages(HomeNetwork home) { return home == HomeNetwork::Saved ? 2 : 3; }

void drawPediaQr(Framebuffer& fb, int page, HomeNetwork home) {
    const QrPage& step = page == 0                                   ? kJoin
                         : page == 1 && home == HomeNetwork::Unsaved ? kSetUp
                                                                     : kPedia;
    char hint[40];
    std::snprintf(hint, sizeof(hint), "%d/%d  A NEXT  C EXIT", page + 1, pediaQrPages(home));
    drawQrPage(fb, step, hint);
}

void drawUpdateQr(Framebuffer& fb, const char* manifestUrl) {
    char url[192];
    if (!updateFlasherUrl(manifestUrl, url, sizeof(url))) {
        // Reachable only defensively (the row that opens this screen is dead
        // without a source), but a blank panel would be the worst way to say so.
        drawHeaderBand(fb, "QR: FLASH BY USB");
        drawText(fb, kMargin, 40, "NO UPDATE SOURCE SET:", palColor(Pal::WARN));
        drawText(fb, kMargin, 52, "THIS DEVICE KNOWS NO", palColor(Pal::WARN));
        drawText(fb, kMargin, 64, "HOST TO POINT YOU AT.", palColor(Pal::WARN));
        drawHintBand(fb, "C BACK");
        return;
    }
    // The two things a scanned page cannot tell someone standing here with the device in one
    // hand: which browser it needs, and what to do to the device before the cable goes in.
    // The phone that scans this is not the machine that flashes.
    drawQrPage(fb, {"QR: FLASH BY USB", url, "OPEN IN CHROME ON A PC",
                    "HOLD A WHILE PLUGGING IN", Pal::INK}, "C EXIT");
}

}  // namespace mal
