// PC simulator version of the storage module: the blobs are kept in memory; with the option --save <file> (pchost::saveFile()) they are
// also written to that file (text lines "namespace/key=<hex bytes>", the whole file anew after every change) and read from it at the
// first access, so that a new start of the simulator finds the save data of the last one. Without the option nothing is persistent.
#include "src/hal/storage.h"

#include <cstdint>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include <Log/Log.h>

#include "src/platform/pchost.h"

namespace storage {

namespace {

using Blob = std::vector<uint8_t>;

std::map<std::string, Blob> g_blobs;
bool g_loaded = false;

std::string nameOf(const char* ns, const char* key) { return std::string(ns) + "/" + key; }

int hexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

// Reads the file once (a missing file is an empty storage; a broken line is skipped).
void loadFile() {
    if (g_loaded) return;
    g_loaded = true;
    const std::string path = pchost::saveFile();
    if (path.empty()) return;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string hex = line.substr(eq + 1);
        Blob blob;
        bool ok = hex.size() % 2 == 0;
        for (size_t i = 0; ok && i < hex.size(); i += 2) {
            const int hi = hexValue(hex[i]);
            const int lo = hexValue(hex[i + 1]);
            if (hi < 0 || lo < 0) ok = false;
            else blob.push_back(static_cast<uint8_t>(hi * 16 + lo));
        }
        if (ok) g_blobs[line.substr(0, eq)] = blob;
    }
}

// Writes everything to the file (nothing without the option).
bool storeFile() {
    const std::string path = pchost::saveFile();
    if (path.empty()) return true;
    const size_t slash = path.find_last_of("/\\");
    if (slash != std::string::npos && slash > 0) pchost::makeDirs(path.substr(0, slash));
    std::ofstream out(path, std::ios::trunc);
    static const char kDigits[] = "0123456789abcdef";
    for (const auto& entry : g_blobs) {
        out << entry.first << '=';
        for (uint8_t b : entry.second) out << kDigits[b >> 4] << kDigits[b & 15];
        out << '\n';
    }
    return static_cast<bool>(out);
}

}  // namespace

Result read(const char* ns, const char* key, void* buf, size_t capacity, size_t& len) {
    len = 0;
    loadFile();
    const auto it = g_blobs.find(nameOf(ns, key));
    if (it == g_blobs.end()) return Result::NotFound;
    if (it->second.size() > capacity) return Result::TooBig;
    for (size_t i = 0; i < it->second.size(); ++i) static_cast<uint8_t*>(buf)[i] = it->second[i];
    len = it->second.size();
    return Result::Ok;
}

Result write(const char* ns, const char* key, const void* data, size_t len) {
    loadFile();
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    g_blobs[nameOf(ns, key)] = Blob(bytes, bytes + len);
    if (!storeFile()) {
        Log::warn << "storage: cannot write " << pchost::saveFile().c_str() << Log::endd;
        return Result::Error;
    }
    return Result::Ok;
}

Result erase(const char* ns, const char* key) {
    loadFile();
    if (g_blobs.erase(nameOf(ns, key)) == 0) return Result::Ok;
    if (!storeFile()) {
        Log::warn << "storage: cannot write " << pchost::saveFile().c_str() << Log::endd;
        return Result::Error;
    }
    return Result::Ok;
}

}  // namespace storage
