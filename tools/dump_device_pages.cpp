// dump_device_pages.cpp: prints the pages built into the firmware as one JSON object, for
// tools/check_device_pages.py to open in a browser.
#include <cstdio>
#include <string>

#include "core/app/device_pages.h"
#include "core/app/json_writer.h"

using namespace mal;

int main() {
    std::string out;
    JsonWriter w(out);
    w.beginObject();
    w.field("setup", setupPage("https://box.local/manifest.json").c_str());
    w.field("landing", landingPage("L33T", "PAYPUP", "/setup").c_str());
    w.endObject();
    std::puts(out.c_str());
    return 0;
}
