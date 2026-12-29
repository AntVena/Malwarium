// tar_reader.h: one entry's header out of an uncompressed tar, from a 512-byte block. Pure: writing
// the files is tar_extract.h's. Tar, since it is the one container a device unpacks with no
// decompressor.
//
// THE PATH CHECK IS THE PART THAT MATTERS. An archive names its own destinations, so an entry
// called "../../boot/whatever" could write anywhere. A name that could escape the root is rejected,
// and never sanitised: a name we had to rewrite is not one we understood.
#pragma once

#include <cstddef>
#include <cstdint>

namespace mal {

// Every tar structure is a multiple of this, headers and data padding alike.
constexpr size_t kTarBlock = 512;

enum class TarEntryKind : uint8_t {
    End,       // the all-zero block that terminates the archive
    File,      // regular file; `size` bytes of data follow, padded to kTarBlock
    Directory, // create it; no data follows
    Skip,      // something this reader doesn't handle: jump `size` and continue
    Invalid,   // not a tar header, or a name that tries to escape the root
};

struct TarEntry {
    TarEntryKind kind = TarEntryKind::Invalid;
    char name[100] = {0};
    uint32_t size = 0;
};

// Interpret one kTarBlock-sized header at `block`. `len` must be at least
// kTarBlock; anything shorter is Invalid (a truncated archive, not a short entry).
bool parseTarHeader(const uint8_t* block, size_t len, TarEntry* out);

// Whether `name` may be joined to an extraction root and written: no absolute path, no ".."
// component, no empty name, and no backslash, which a check looking only for '/' would let past.
// parseTarHeader enforces it; exposed so a caller can re-check a path it assembled.
bool tarPathSafe(const char* name);

// Bytes to advance past an entry's data: its size rounded up to a whole block.
constexpr uint32_t tarDataSpan(uint32_t size) {
    return (size + static_cast<uint32_t>(kTarBlock) - 1) /
           static_cast<uint32_t>(kTarBlock) * static_cast<uint32_t>(kTarBlock);
}

}  // namespace mal
