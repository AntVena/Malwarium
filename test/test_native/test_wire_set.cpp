// test_wire_set.cpp: native gates for the persisted bitset (core/model/wire_set.h).
#include "test_gates.h"

#include "core/model/wire_set.h"

void test_wire_set_holds_what_it_has_room_for() {
    WireSet<16> s;
    for (const int out : {-1, 16, 400}) {
        s.add(out);
        CHECK(!s.has(out));
    }
    CHECK(s.size() == 0);
    s.add(0);
    s.add(9);
    s.add(9);
    CHECK(s.has(0) && s.has(9) && !s.has(1) && s.size() == 2);

    WireSet<16> more;
    more.add(15);
    more.addAll(s);
    CHECK(more.size() == 3 && more.has(9) && !s.has(15));
}

// The bytes a save carries: whole, low bit first, and read back whatever width they were.
void test_wire_set_saves_whole_bytes() {
    WireSet<16> s;
    s.add(0);
    s.add(9);
    CHECK((s.saved() == std::vector<uint8_t>{0x01, 0x02}));
    WireSet<16> back;
    back.add(5);                                      // a load replaces what was there...
    back.add(12);                                     // ...even where the save was shorter
    back.load({0x01});
    CHECK(back.size() == 1 && back.has(0));
    back.load({0x80, 0x01, 0xFF});
    CHECK(back.size() == 2 && back.has(7) && back.has(8));
}
