// check_manifest.cpp: read a manifest with the SAME parser the device uses.
//
//   ./check_manifest <manifest.json> [artifact-dir]
//
// A published manifest that the device rejects is indistinguishable, from the
// operator's side, from a dead network, so the generator that writes one
// (`make manifest`) is checked against core/net/update_manifest.h rather than
// against a human reading JSON. Exits non-zero on anything the device would
// refuse, which is what makes it usable as a publish gate.
//
// Given an artifact directory it also re-derives each row's size on disk, because
// the other half of a broken publish is a manifest that parses perfectly and
// describes a file that has since been rebuilt. (The SHA-256 is not re-derived
// here: the generator computes it from the same file in the same run, and adding
// a second implementation of it to disagree with is how that check rots.)
//
// Each row's code has to be its version packed the way the firmware packs its own
// (include/version.h): a mismatch offers an update the device already has, or hides one.
//
// The web bundle is also walked with the reader the device unpacks it with
// (core/net/tar_reader.h): every entry has to be one it would write, and VERSION has to
// come last, since a card whose unpack died part-way must not claim the new bundle.
#include <cstdio>
#include <cstring>
#include <string>

#include "core/net/tar_reader.h"
#include "core/net/update_manifest.h"
#include "version.h"

using namespace mal;

static const char* parseName(ManifestParse r) {
    switch (r) {
        case ManifestParse::Ok: return "ok";
        case ManifestParse::Malformed: return "MALFORMED: the device would reject this";
        case ManifestParse::NoArtifacts: return "empty: nothing is published";
        case ManifestParse::TooMany: return "ok (more rows than the device can hold)";
    }
    return "?";
}

// Why the device could not take the bundle at `tar`, or null.
static const char* bundleFault(FILE* tar) {
    uint8_t block[kTarBlock];
    TarEntry e;
    bool stamped = false;
    while (std::fread(block, 1, sizeof(block), tar) == sizeof(block) &&
           parseTarHeader(block, sizeof(block), &e)) {
        if (e.kind == TarEntryKind::End) return stamped ? nullptr : "VERSION is not the last entry";
        if (e.kind == TarEntryKind::Invalid) return "an entry the device refuses";
        if (e.kind == TarEntryKind::Skip) return "an entry the device skips";
        stamped = std::strcmp(e.name, "VERSION") == 0;
        std::fseek(tar, static_cast<long>(tarDataSpan(e.size)), SEEK_CUR);
    }
    return "cut short";
}

static bool codeMatchesVersion(const UpdateArtifact& a) {
    unsigned major, minor, patch;
    char more;
    return std::sscanf(a.version, "%u.%u.%u%c", &major, &minor, &patch, &more) == 3 &&
           a.code == packVersion(major, minor, patch);
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: check_manifest <manifest.json> [artifact-dir]\n");
        return 2;
    }
    FILE* f = std::fopen(argv[1], "rb");
    if (!f) {
        std::fprintf(stderr, "check_manifest: cannot open %s\n", argv[1]);
        return 2;
    }
    std::string body;
    char buf[1024];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) body.append(buf, n);
    std::fclose(f);

    UpdateManifest m;
    const ManifestParse r = m.parse(body.data(), body.size());
    std::printf("%s: %s (%d rows, %zu bytes)\n", argv[1], parseName(r), m.count(),
                body.size());
    if (r == ManifestParse::Malformed || r == ManifestParse::NoArtifacts) return 1;

    bool ok = true;
    for (int i = 0; i < m.count(); ++i) {
        const UpdateArtifact* a = m.artifact(i);
        std::printf("  %-10s %-8s code=%-6u %9u B  %s\n", a->id, a->version, a->code,
                    a->size, a->url);
        if (!codeMatchesVersion(*a)) {
            std::printf("      WRONG CODE for that version\n");
            ok = false;
        }

        if (argc < 3) continue;
        // The file the row claims to describe, by the URL's last component.
        const char* slash = std::strrchr(a->url, '/');
        const std::string path = std::string(argv[2]) + "/" + (slash ? slash + 1 : a->url);
        FILE* af = std::fopen(path.c_str(), "rb");
        if (!af) {
            std::printf("      MISSING: %s\n", path.c_str());
            ok = false;
            continue;
        }
        std::fseek(af, 0, SEEK_END);
        const long size = std::ftell(af);
        std::rewind(af);
        const char* fault = std::strcmp(a->id, "web") == 0 ? bundleFault(af) : nullptr;
        std::fclose(af);
        if (fault) {
            std::printf("      BAD BUNDLE: %s\n", fault);
            ok = false;
        }
        if (static_cast<long>(a->size) != size) {
            std::printf("      SIZE MISMATCH: manifest says %u, file is %ld\n", a->size,
                        size);
            ok = false;
        }
    }

    // Neither of the two rows the device looks up is required to exist (a publish
    // may legitimately carry only one), but saying which are present beats letting
    // a typo'd id look like nothing was published.
    std::printf("  firmware row: %s\n", m.byId("firmware") ? "present" : "absent");
    std::printf("  web row:      %s\n", m.byId("web") ? "present" : "absent");
    return ok ? 0 : 1;
}
