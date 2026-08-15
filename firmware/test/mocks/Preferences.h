#ifndef MOCK_PREFERENCES_H
#define MOCK_PREFERENCES_H

#ifdef TARGET_NATIVE

#include <string>
#include <map>

class Preferences {
private:
    std::map<std::string, std::string> _store;
    std::map<std::string, uint32_t> _store_uint;
    std::map<std::string, bool> _store_bool;

public:
    bool begin(const char* name, bool readOnly = false) {
        return true;
    }

    void end() {}

    bool clear() {
        _store.clear();
        _store_uint.clear();
        _store_bool.clear();
        return true;
    }

    size_t putString(const char* key, const std::string value) {
        _store[key] = value;
        return value.length();
    }

    std::string getString(const char* key, const std::string defaultValue = "") {
        auto it = _store.find(key);
        if (it != _store.end()) {
            return it->second;
        }
        return defaultValue;
    }

    size_t putUInt(const char* key, uint32_t value) {
        _store_uint[key] = value;
        return sizeof(value);
    }

    uint32_t getUInt(const char* key, uint32_t defaultValue = 0) {
        auto it = _store_uint.find(key);
        if (it != _store_uint.end()) {
            return it->second;
        }
        return defaultValue;
    }

    size_t putUChar(const char* key, uint8_t value) {
        _store_uint[key] = value;
        return 1;
    }

    uint8_t getUChar(const char* key, uint8_t defaultValue = 0) {
        auto it = _store_uint.find(key);
        if (it != _store_uint.end()) {
            return static_cast<uint8_t>(it->second);
        }
        return defaultValue;
    }

    size_t putInt(const char* key, int32_t value) {
        _store_uint[key] = static_cast<uint32_t>(value);
        return sizeof(value);
    }

    int32_t getInt(const char* key, int32_t defaultValue = 0) {
        auto it = _store_uint.find(key);
        if (it != _store_uint.end()) {
            return static_cast<int32_t>(it->second);
        }
        return defaultValue;
    }

    size_t putBool(const char* key, bool value) {
        _store_bool[key] = value;
        return sizeof(value);
    }

    bool getBool(const char* key, bool defaultValue = false) {
        auto it = _store_bool.find(key);
        if (it != _store_bool.end()) {
            return it->second;
        }
        return defaultValue;
    }
};

#endif // TARGET_NATIVE

#endif // MOCK_PREFERENCES_H
