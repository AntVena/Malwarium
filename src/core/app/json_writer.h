// json_writer.h: writes the JSON the device serves to a browser (pedia_state.cpp,
// pedia_requests.cpp).
#pragma once

#include <cstdio>
#include <string>
#include <vector>

namespace mal {

// Append `s` as a JSON string literal. Some of what is written came off the air or a
// keyboard, so every string goes through here.
inline void appendJsonString(std::string& out, const char* s) {
    out += '"';
    if (s) {
        for (const unsigned char* p = reinterpret_cast<const unsigned char*>(s); *p; ++p) {
            const unsigned char c = *p;
            switch (c) {
                case '"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:
                    if (c < 0x20) {
                        char buf[8];
                        std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                        out += buf;
                    } else {
                        out += static_cast<char>(c);
                    }
            }
        }
    }
    out += '"';
}

// Writes one JSON document and places every comma itself, so no section counts its
// own elements. `key` opens a member and the next value completes it.
class JsonWriter {
public:
    explicit JsonWriter(std::string& out) : out_(out) {}

    void beginObject() { value(); out_ += '{'; first_.push_back(true); }
    void endObject() { out_ += '}'; first_.pop_back(); }
    void beginArray() { value(); out_ += '['; first_.push_back(true); }
    void endArray() { out_ += ']'; first_.pop_back(); }

    void key(const char* k) { separate(); appendJsonString(out_, k); out_ += ':'; keyed_ = true; }
    void str(const char* v) { value(); appendJsonString(out_, v); }
    void num(long v) { value(); out_ += std::to_string(v); }
    void boolean(bool v) { value(); out_ += v ? "true" : "false"; }
    void null() { value(); out_ += "null"; }

    void field(const char* k, const char* v) { key(k); str(v); }
    void fieldNum(const char* k, long v) { key(k); num(v); }
    void fieldBool(const char* k, bool v) { key(k); boolean(v); }

private:
    void separate() {
        if (first_.empty()) return;
        if (!first_.back()) out_ += ',';
        first_.back() = false;
    }
    void value() {
        if (keyed_) { keyed_ = false; return; }
        separate();
    }

    std::string& out_;
    std::vector<bool> first_;
    bool keyed_ = false;
};

}  // namespace mal
