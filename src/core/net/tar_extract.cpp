#include "core/net/tar_extract.h"

#include <sys/stat.h>

#include <cstdio>

#include "core/net/tar_reader.h"

namespace mal {

namespace {

// mkdir every directory component of `path` except the last. FAT has no "create parents"
// call, and an archive is free to list a file before the directory it lives in.
void makeParents(char* path) {
    for (char* p = path + 1; *p; ++p) {
        if (*p != '/') continue;
        *p = '\0';
        mkdir(path, 0777);
        *p = '/';
    }
}

bool skipBytes(FILE* f, uint32_t n) {
    return n == 0 || std::fseek(f, static_cast<long>(n), SEEK_CUR) == 0;
}

// Copy an entry's data out to `path`, leaving `tar` at the next header.
bool writeEntry(FILE* tar, const TarEntry& e, const char* path) {
    FILE* out = std::fopen(path, "wb");
    if (!out) return false;
    uint8_t block[kTarBlock];
    bool ok = true;
    for (uint32_t left = e.size; ok && left > 0;) {
        const size_t want = left < sizeof(block) ? left : sizeof(block);
        ok = std::fread(block, 1, want, tar) == want &&
             std::fwrite(block, 1, want, out) == want;
        left -= static_cast<uint32_t>(want);
    }
    // A full card can refuse the last of the data here rather than in fwrite.
    if (std::fclose(out) != 0) ok = false;
    return ok && skipBytes(tar, tarDataSpan(e.size) - e.size);
}

bool extractEntry(FILE* tar, const TarEntry& e, const char* root) {
    char path[192];
    const int n = std::snprintf(path, sizeof(path), "%s/%s", root, e.name);
    if (n < 0 || static_cast<size_t>(n) >= sizeof(path)) return false;
    makeParents(path);
    if (e.kind == TarEntryKind::File) return writeEntry(tar, e, path);
    mkdir(path, 0777);
    return true;
}

bool extractAll(FILE* tar, const char* root) {
    uint8_t block[kTarBlock];
    TarEntry e;
    while (std::fread(block, 1, kTarBlock, tar) == kTarBlock &&
           parseTarHeader(block, sizeof(block), &e)) {
        switch (e.kind) {
            case TarEntryKind::End: return true;
            case TarEntryKind::Invalid: return false;
            case TarEntryKind::Skip:
                if (!skipBytes(tar, tarDataSpan(e.size))) return false;
                break;
            case TarEntryKind::File:
            case TarEntryKind::Directory:
                if (!extractEntry(tar, e, root)) return false;
                break;
        }
    }
    return false;   // cut short: a whole archive ends with an End block
}

}  // namespace

bool extractTar(const char* tarPath, const char* root) {
    FILE* tar = std::fopen(tarPath, "rb");
    if (!tar) return false;
    mkdir(root, 0777);
    const bool ok = extractAll(tar, root);
    std::fclose(tar);
    return ok;
}

}  // namespace mal
