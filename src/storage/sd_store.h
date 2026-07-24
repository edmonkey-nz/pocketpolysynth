#pragma once
#include <stdint.h>
#include <stddef.h>

// Low-level SD card access (CLAUDE.md §3.1, §5). sd_store::init() mounts
// the card once at boot. The RAM-cache layer (patch_store) is the only
// thing that should read/write through this — see patch_store.cpp for
// what must change once an audio engine exists (no audio engine exists
// yet in this project, so the SD+audio conflict isn't live yet).
namespace sd_store {

bool init();
bool exists(const char* path);
bool readFile(const char* path, char* buf, size_t bufSize, size_t* outLen);
bool writeFile(const char* path, const char* data, size_t len);
bool removeFile(const char* path);
bool ensureDir(const char* path);

// Lists up to maxCount filenames (basename, extension stripped) directly
// under dirPath whose name ends in `extension` (e.g. ".json").
uint8_t listFiles(const char* dirPath, const char* extension,
                   char names[][24], uint8_t maxCount);

} // namespace sd_store
