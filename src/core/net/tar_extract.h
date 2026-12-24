// tar_extract.h: unpack a tar file on the card into a folder.
//
// The header rules, and which names are refused, are tar_reader.h's. An entry that fails
// them stops the whole extraction rather than being quietly renamed or passed over.
#pragma once

namespace mal {

// True when every entry was written whole and the archive ended where a tar ends. On false
// some files may already have been replaced, so the caller must not call the bundle updated.
bool extractTar(const char* tarPath, const char* root);

}  // namespace mal
