#pragma once

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <atomic>
#include <time.h>
#include "provider_ca.h"
#include "provider_json.h"

inline bool networkPaused() {
  return false;
}

namespace provider {

inline uint32_t epoch() {
  const time_t t = time(nullptr);
  return t < static_cast<time_t>(kFirstEpoch) ? 0 : static_cast<uint32_t>(t);
}

// At most one connection, including the TLS handshake, is resident at once.
inline std::atomic_flag& requestLock() {
  static std::atomic_flag busy = ATOMIC_FLAG_INIT;
  return busy;
}

class Reader {
 public:
  Reader(WiFiClient& client, uint32_t timeoutMs) :
      client_(client), start_(millis()), timeout_(timeoutMs) {}

  int read() {
    if (pos_ < end_) return bytes_[pos_++];
    while (remaining_ && millis() - start_ < timeout_ && !networkPaused()) {
      if (client_.available() > 0) {
        const size_t size = remaining_ < sizeof(bytes_) ? remaining_ : sizeof(bytes_);
        int n = client_.read(bytes_, size);
        if (n > 0) {
          remaining_ -= n;
          pos_ = 1;
          end_ = n;
          return bytes_[0];
        }
      } else if (!client_.connected()) {
        break;
      }
      delay(5);
    }
    return -1;
  }

 private:
  WiFiClient& client_;
  uint32_t start_, timeout_;
  uint8_t bytes_[256];
  size_t remaining_ = 12288;
  size_t pos_ = 0, end_ = 0;
};

inline bool exchange(WiFiClient& client, const Endpoint& target, const char* path,
                     const char* token, JsonDocument& out) {
  if (networkPaused()) return false;
  client.setTimeout(token ? 2 : 4);
  if (!client.printf("GET %s HTTP/1.0\r\nHost: %s:%u\r\nAccept: application/json\r\n",
                     path, target.host, target.port)) return false;
  if (token && (!client.print("Authorization: Bearer ") ||
                client.print(token) != strlen(token) || !client.print("\r\n")))
    return false;
  if (!client.print("Connection: close\r\n\r\n")) return false;
  Reader reader(client, token ? 2000 : 4000);
  return response(reader, out, !token);
}

inline bool getJson(const Endpoint& target, const char* path, const char* token,
                    JsonDocument& out) {
  if ((token && !validToken(token)) || !validHost(target.host) ||
      !epoch() || networkPaused()) return false;
  const uint32_t start = millis();
  while (requestLock().test_and_set()) {
    if (millis() - start > 10000 || networkPaused()) return false;
    delay(20);
  }
  struct Release { ~Release() { requestLock().clear(); } } release;
  if (networkPaused() || WiFi.status() != WL_CONNECTED) return false;

  if (target.tls) {
    // Handshakes need sizeable contiguous allocations in addition to the task
    // stack. If RAM is under pressure, fall back to cache and retry later.
    if (ESP.getFreeHeap() < 50000 || ESP.getMaxAllocHeap() < 17000) return false;
    WiFiClientSecure client;
    client.setCACert(kProviderRoots);
    client.setHandshakeTimeout(5);
    return client.connect(target.host, target.port, 4000) &&
           exchange(client, target, path, token, out);
  }

  // Only an explicitly configured local HA endpoint can use plaintext.
  // Connect to the exact resolved address checked here, never a second lookup.
  IPAddress address;
  if (!token || !WiFi.hostByName(target.host, address) ||
      !privateLan(address[0], address[1]) || networkPaused()) return false;
  WiFiClient client;
  return client.connect(address, target.port, 1500) &&
         exchange(client, target, path, token, out);
}

}  // namespace provider
