#include "src/hal/storage.h"

#include <nvs.h>
#include <Log/Log.h>

#include "src/hal/system.h"

namespace storage {

Result read(const char* ns, const char* key, void* buf, size_t capacity, size_t& len) {
    len = 0;
    if (!sys::nvsReady()) return Result::Error;
    nvs_handle_t h;
    esp_err_t err = nvs_open(ns, NVS_READONLY, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND) return Result::NotFound;  // the namespace does not exist yet
    if (err != ESP_OK) {
        Log::warn << "storage: open " << ns << " failed (" << esp_err_to_name(err) << ")" << Log::endd;
        return Result::Error;
    }
    size_t size = 0;
    err = nvs_get_blob(h, key, nullptr, &size);  // the size first
    Result result = Result::Ok;
    if (err == ESP_OK) {
        if (size > capacity) {
            result = Result::TooBig;
        } else {
            err = nvs_get_blob(h, key, buf, &size);
        }
    }
    nvs_close(h);
    if (result != Result::Ok) return result;
    if (err == ESP_ERR_NVS_NOT_FOUND) return Result::NotFound;
    if (err != ESP_OK) {
        Log::warn << "storage: read " << ns << "/" << key << " failed (" << esp_err_to_name(err) << ")" << Log::endd;
        return Result::Error;
    }
    len = size;
    return Result::Ok;
}

Result write(const char* ns, const char* key, const void* data, size_t len) {
    if (!sys::nvsReady()) return Result::Error;
    nvs_handle_t h;
    esp_err_t err = nvs_open(ns, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        Log::warn << "storage: open " << ns << " failed (" << esp_err_to_name(err) << ")" << Log::endd;
        return Result::Error;
    }
    err = nvs_set_blob(h, key, data, len);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    if (err != ESP_OK) {
        Log::warn << "storage: write " << ns << "/" << key << " failed (" << esp_err_to_name(err) << ")" << Log::endd;
        return Result::Error;
    }
    return Result::Ok;
}

Result erase(const char* ns, const char* key) {
    if (!sys::nvsReady()) return Result::Error;
    nvs_handle_t h;
    esp_err_t err = nvs_open(ns, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        Log::warn << "storage: open " << ns << " failed (" << esp_err_to_name(err) << ")" << Log::endd;
        return Result::Error;
    }
    err = nvs_erase_key(h, key);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        err = ESP_OK;  // nothing there: the same as erased
    } else if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    if (err != ESP_OK) {
        Log::warn << "storage: erase " << ns << "/" << key << " failed (" << esp_err_to_name(err) << ")" << Log::endd;
        return Result::Error;
    }
    return Result::Ok;
}

}  // namespace storage
