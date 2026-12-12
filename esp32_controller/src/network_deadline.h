#pragma once
#include <cstddef>
#include <cstdint>

namespace network_deadline {
constexpr uint32_t kSseTimeoutMs = 100;
constexpr uint32_t kSseWriteStallTimeoutMs = 5000;
inline bool expired(uint32_t now, uint32_t since) {
  return static_cast<uint32_t>(now - since) >= kSseTimeoutMs;
}
inline bool writeStalled(uint32_t now, uint32_t since) {
  return static_cast<uint32_t>(now - since) >= kSseWriteStallTimeoutMs;
}

// Incremental bounded request head. No Stream/WiFiClient blocking reads.
struct RequestHead {
  static constexpr size_t kCapacity = 1536;
  char bytes[kCapacity + 1]{};
  size_t size = 0;
  uint32_t startedMs = 0;
  bool complete = false;
  bool overflow = false;

  void begin(uint32_t now) {
    size = 0;
    bytes[0] = '\0';
    startedMs = now;
    complete = overflow = false;
  }
  void append(char c) {
    if (complete || overflow) return;
    if (size == kCapacity || c == '\0') { overflow = true; return; }
    bytes[size++] = c;
    bytes[size] = '\0';
    complete = (size >= 4 && bytes[size-4] == '\r' && bytes[size-3] == '\n' &&
                bytes[size-2] == '\r' && bytes[size-1] == '\n') ||
               (size >= 2 && bytes[size-2] == '\n' && bytes[size-1] == '\n');
  }
};
} // namespace network_deadline
