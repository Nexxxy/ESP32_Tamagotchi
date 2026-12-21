// Storage module (namespace storage): small binary values (blobs) that survive a restart, in a namespace of the flash storage (NVS).
// The one place that talks to the IDF for this (besides src/hal/system for the NVS init and src/hal/wlan for its own namespace); the
// game's save data lives here, namespace "game": key "save" (the running life, tama::console::SaveData) and key "level" (the level
// chosen last in the difficulty menu, for the next life: one byte, see gameplay::chosenLevel()).
//
// Every call makes sure the NVS is ready (sys::nvsReady()); without a working NVS read and write fail with Result::Error.
// The PC simulator version (src/hal/pc/storage_pc.cpp) keeps the blobs in memory and, with the option --save <file>, in that file.
#pragma once

#include <cstddef>

namespace storage {

enum class Result {
    Ok,        // done
    NotFound,  // there is no such value
    TooBig,    // read: the stored value does not fit the buffer
    Error      // the storage does not work
};

// Reads the blob <key> of <ns> into <buf> (at most <capacity> bytes). len = the size of the stored value (0 unless Ok).
Result read(const char* ns, const char* key, void* buf, size_t capacity, size_t& len);

// Writes the blob <key> of <ns> (replaces an old one). Ok or Error.
Result write(const char* ns, const char* key, const void* data, size_t len);

// Deletes the blob <key> of <ns>. Ok also when there was none (NotFound is not returned); Error when the storage does not work.
Result erase(const char* ns, const char* key);

}  // namespace storage
