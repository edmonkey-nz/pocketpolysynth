#include "storage/sd_store.h"
#include "hardware/pins.h"
#include <SD.h>
#include <SPI.h>
#include <string.h>

namespace sd_store {

bool init() {
    SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
    return SD.begin(SD_CS, SPI);
}

bool exists(const char* path) {
    return SD.exists(path);
}

bool readFile(const char* path, char* buf, size_t bufSize, size_t* outLen) {
    File f = SD.open(path, FILE_READ);
    if (!f) return false;
    size_t len = f.size();
    if (len >= bufSize) len = bufSize - 1;
    size_t readLen = f.read((uint8_t*)buf, len);
    buf[readLen] = '\0';
    if (outLen) *outLen = readLen;
    f.close();
    return true;
}

bool writeFile(const char* path, const char* data, size_t len) {
    File f = SD.open(path, FILE_WRITE);
    if (!f) return false;
    size_t written = f.write((const uint8_t*)data, len);
    f.close();
    return written == len;
}

bool removeFile(const char* path) {
    return SD.remove(path);
}

bool ensureDir(const char* path) {
    if (SD.exists(path)) return true;
    return SD.mkdir(path);
}

uint8_t listFiles(const char* dirPath, const char* extension, char names[][24], uint8_t maxCount) {
    File dir = SD.open(dirPath);
    if (!dir || !dir.isDirectory()) return 0;

    uint8_t count = 0;
    size_t extLen = strlen(extension);
    File entry = dir.openNextFile();
    while (entry && count < maxCount) {
        if (!entry.isDirectory()) {
            // entry.name() may be a full path or just the basename
            // depending on core version — handle both.
            const char* fname = entry.name();
            const char* base = strrchr(fname, '/');
            base = base ? base + 1 : fname;
            size_t nameLen = strlen(base);
            if (nameLen > extLen && strcmp(base + nameLen - extLen, extension) == 0) {
                size_t copyLen = nameLen - extLen;
                if (copyLen >= 24) copyLen = 23;
                memcpy(names[count], base, copyLen);
                names[count][copyLen] = '\0';
                count++;
            }
        }
        entry.close();
        entry = dir.openNextFile();
    }
    dir.close();
    return count;
}

} // namespace sd_store
