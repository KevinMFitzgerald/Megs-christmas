#pragma once
// Host-only NVS: keep namespaces across reconstructed managers and count writes.
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

class Preferences {
 public:
  bool begin(const char* name, bool readOnly = false) {
    prefix_ = std::string(name) + "/";
    readOnly_ = readOnly;
    return true;
  }
  void end() { prefix_.clear(); }
  bool isKey(const char* key) { return records_.count(prefix_ + key) != 0; }
  size_t getBytesLength(const char* key) {
    return isKey(key) ? records_[prefix_ + key].size() : 0;
  }
  size_t getBytes(const char* key, void* data, size_t capacity) {
    size_t n = getBytesLength(key);
    if (!n || n > capacity) return 0;
    memcpy(data, records_[prefix_ + key].data(), n);
    return n;
  }
  size_t putBytes(const char* key, const void* data, size_t n) {
    if (prefix_.empty() || readOnly_ || !data || !n) return 0;
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    records_[prefix_ + key].assign(bytes, bytes + n);
    ++writeCount_;
    return n;
  }
  size_t getString(const char* key, char* s, size_t n) {
    return getBytes(key, s, n);
  }
  size_t putString(const char* key, const char* s) {
    return putBytes(key, s, strlen(s) + 1) ? strlen(s) : 0;
  }
  static void reset() { records_.clear(); writeCount_ = 0; }
  static size_t writes() { return writeCount_; }

 private:
  std::string prefix_;
  bool readOnly_ = false;
  inline static std::map<std::string, std::vector<uint8_t>> records_;
  inline static size_t writeCount_ = 0;
};
