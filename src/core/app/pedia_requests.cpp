#include "core/app/pedia_requests.h"

#include <cstring>

#include "core/app/json_writer.h"
#include "core/net/tar_reader.h"

namespace mal {

std::string bundleFile(const char* uri) {
    std::string path(uri, std::strcspn(uri, "?"));
    if (!path.empty() && path[0] == '/') path.erase(0, 1);
    if (path.empty() || path == "pedia" || path == "pedia/") return kPediaIndex;
    return tarPathSafe(path.c_str()) ? path : std::string();
}

const char* bundleMimeType(const std::string& file) {
    struct Type { const char* ext; const char* mime; };
    static constexpr Type kTypes[] = {
        {".html", "text/html"},        {".css", "text/css"},
        {".js", "application/javascript"}, {".json", "application/json"},
        {".png", "image/png"},         {".ttf", "font/ttf"},
        {".woff2", "font/woff2"},
    };
    const size_t dot = file.rfind('.');
    if (dot != std::string::npos)
        for (const Type& t : kTypes)
            if (file.compare(dot, std::string::npos, t.ext) == 0) return t.mime;
    return "application/octet-stream";
}

namespace {
std::string networksJson(bool scanning, const std::vector<HeardNetwork>& heard) {
    std::string out;
    JsonWriter w(out);
    w.beginObject();
    w.fieldBool("scanning", scanning);
    w.key("networks");
    w.beginArray();
    for (const HeardNetwork& n : heard) {
        w.beginObject();
        w.field("ssid", n.ssid.c_str());
        w.fieldNum("rssi", n.rssi);
        w.fieldBool("open", n.open);
        w.endObject();
    }
    w.endArray();
    w.endObject();
    return out;
}
}  // namespace

std::string scanningNetworksJson() { return networksJson(true, {}); }
std::string heardNetworksJson(const std::vector<HeardNetwork>& heard) {
    return networksJson(false, heard);
}

std::string jsonStringField(const std::string& body, const char* key) {
    const std::string needle = std::string("\"") + key + "\"";
    const size_t k = body.find(needle);
    if (k == std::string::npos) return "";
    const size_t colon = body.find(':', k + needle.size());
    if (colon == std::string::npos) return "";
    const size_t open = body.find('"', colon + 1);
    if (open == std::string::npos) return "";
    const size_t close = body.find('"', open + 1);
    if (close == std::string::npos) return "";
    return body.substr(open + 1, close - open - 1);
}

std::string htmlEscape(const char* text) {
    std::string out;
    for (const char* p = text; *p; ++p) {
        switch (*p) {
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '&': out += "&amp;"; break;
            case '\'': out += "&#39;"; break;
            case '"': out += "&quot;"; break;
            default: out += *p; break;
        }
    }
    return out;
}

}  // namespace mal
