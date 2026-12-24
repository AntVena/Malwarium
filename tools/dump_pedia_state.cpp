// dump_pedia_state.cpp: prints the live-state JSON the device serves the web 'Pedia, for a
// save with a pet and something of every kind to show, so tools/check_pedia_page.py runs the
// page on what the engine really sends rather than on a sample somebody typed.
#include <cstdio>
#include <cstring>
#include <string>

#include "core/app/game.h"
#include "core/app/pedia_state.h"

using namespace mal;

int main() {
    Game g(StartMode::Hatched, "paypup");
    g.inventory().add("spam", 2);
    g.inventory().add("backdoor_bell", 1);
    for (RecordStatus how : {RecordStatus::Retired, RecordStatus::Corrupted}) {
        SaveRecord past;
        std::strcpy(past.id, "malbear");
        past.status = static_cast<uint8_t>(how);
        past.generation = 1;
        g.liveOperator().arch.records.push_back(past);
    }
    std::puts(buildPediaStateJson(g).c_str());
    return 0;
}
