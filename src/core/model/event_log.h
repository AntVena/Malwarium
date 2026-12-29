// event_log.h: the pet's recent events, as STAT's AUDIT LOG reads them.
//
// A small ring buffer of recent events. v1 is the closed 5-type vocabulary;
// the renderer maps each type to one of three glyphs (item / warn / combat).
// Rows carry pre-formatted terse text (fixed buffers: embedded-friendly, no
// std::string / heap per entry).
#pragma once

namespace mal {

// The closed v1 event vocabulary.
enum class LogEventType { ItemGained, ItemUsed, CareMistake, CombatWon, CombatLost };

struct LogEntry {
    LogEventType type;
    char text[28];
};

class EventLog {
public:
    static constexpr int kCapacity = 8;  // what one page of STAT's AUDIT LOG fits

    // Append an event; oldest falls off once full.
    void push(LogEventType type, const char* text);
    // The same, composed: room for 27 characters, and an item's name runs to 23.
    __attribute__((format(printf, 3, 4))) void pushf(LogEventType type, const char* fmt, ...);

    int size() const { return count_; }
    // Newest-first indexing: at(0) is the most recent event.
    const LogEntry& at(int i) const;

private:
    LogEntry entries_[kCapacity];
    int count_ = 0;
    int head_ = 0;  // index of the next write slot
};

} // namespace mal
