#pragma once
#include <stddef.h>
#include <stdint.h>

namespace session_tools {
constexpr uint32_t maxWarmupSeconds = 90 * 60;
constexpr uint32_t maxRemaining = 99 * 3600;

inline bool extend(uint32_t &remaining, unsigned minutes) {
  if (!remaining || (minutes != 15 && minutes != 30 && minutes != 60) ||
      remaining > maxRemaining - minutes * 60)
    return false;
  remaining += minutes * 60;
  return true;
}

inline bool waitForTarget(uint32_t elapsed, int temperatureTenths, int targetC) {
  return elapsed < maxWarmupSeconds && temperatureTenths < targetC * 10;
}

// All points except the tail lie on a regular sample grid. Replace the
// provisional tail until it reaches the next grid boundary.
template<typename Point, size_t N>
void append(Point (&points)[N], size_t &count, uint32_t &stride,
            uint32_t index, const Point &point) {
  static_assert(N >= 4 && N % 2 == 0, "even trace capacity required");
  if (index && (index - 1) % stride)
    --count;
  if (count == N) {
    for (size_t i = 1; i < N / 2; ++i)
      points[i] = points[2 * i];
    count = N / 2;
    stride *= 2;
  }
  points[count++] = point;
}
}
