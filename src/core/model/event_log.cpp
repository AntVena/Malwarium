#include "core/model/event_log.h"

#include <cstdarg>
#include <cstdio>

namespace mal {

void EventLog::push(LogEventType type, const char* text) {
    LogEntry& e = entries_[head_];
    e.type = type;
    std::snprintf(e.text, sizeof(e.text), "%s", text ? text : "");
    head_ = (head_ + 1) % kCapacity;
    if (count_ < kCapacity) ++count_;
}

void EventLog::pushf(LogEventType type, const char* fmt, ...) {
    char line[sizeof(LogEntry::text)];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    push(type, line);
}

const LogEntry& EventLog::at(int i) const {
    // i=0 is newest: walk back from the most recent write.
    int idx = (head_ - 1 - i % kCapacity + 2 * kCapacity) % kCapacity;
    return entries_[idx];
}

} // namespace mal
