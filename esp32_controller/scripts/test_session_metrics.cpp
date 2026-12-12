#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "../src/session_metrics.h"

using namespace session_metrics;
int main() {
  Accumulator a;
  a.reset(65, true);
  auto feed = [&](uint32_t t, int16_t temp, uint8_t duty = 230,
                  uint8_t target = 65, bool valid = true, bool trend = true) {
    a.observe(t, temp, t == 0 ? 40 : 25, t == 0 ? 12.0f : 10.0f,
              duty, target, valid, trend, -0.12f);
  };
  feed(0, 250);
  assert(a.result.timeToTargetSeconds == kUnavailable);
  assert(!a.result.trendReady && !a.result.holdingSeconds);
  for (uint32_t t = 1; t <= 100; ++t) feed(t, t == 100 ? 650 : 600, 255);
  feed(101, 662);
  for (uint32_t t = 102; t <= 401; ++t) feed(t, 650);
  assert(a.result.settlingSeconds == kUnavailable);
  feed(402, 650);
  assert(a.result.settlingSeconds == 102 && !a.result.holdingSeconds);
  feed(403, 650, 210);
  feed(405, 650, 230);
  assert(a.result.holdingSeconds == 3);
  assert(std::fabs(a.result.holdingDutySeconds / 3 - 220) < 0.01f);
  assert(a.result.trendReady);
  // A long run outlives the two-hour graph without losing its original peak/start.
  for (uint32_t t = 406; t < 40000; ++t) feed(t, 650);
  assert(a.result.peakTenthsC == 662 && a.result.startTenthsC == 250);
  assert(a.result.startRh == 40 && a.result.endRh == 25);
  assert(a.result.endAbsoluteHumidity - a.result.startAbsoluteHumidity == -2);
  assert(a.result.timeToTargetSeconds == 100 && a.result.settlingSeconds == 102);
  feed(40000, 630);
  assert(!a.result.trendReady);
  uint32_t holding = a.result.holdingSeconds;
  feed(40001, 650);
  feed(41000, 650);
  assert(a.result.hasGaps && a.result.holdingSeconds == holding && !a.result.trendReady);
  for (uint32_t t = 41001; t <= 41301; ++t) feed(t, 650);
  assert(a.result.trendReady);
  feed(41302, 650, 230, 65, false);
  assert(!a.result.trendReady);
  feed(41303, 650);
  assert(!a.result.trendReady);
  feed(41304, 650, 230, 60);
  feed(41305, 650);
  assert(a.result.targetChanged && !a.result.trendReady);
  // Zero seconds is a real time-to-target / settling result, not missing data.
  a.reset(65, true);
  for (uint32_t t = 0; t <= 301; ++t) feed(t, 650);
  assert(a.result.timeToTargetSeconds == 0 && a.result.settlingSeconds == 0);
  assert(a.result.holdingSeconds == 1);
  feed(302, 650, 230, 65, true, false);
  assert(!a.result.trendReady);
  // Autotune and keep-dry still get endpoints/peak, never normal-run timings.
  a.reset(65, false);
  for (uint32_t t = 0; t <= 601; ++t) feed(t, 650);
  assert(a.result.hasReading && a.result.timeToTargetSeconds == kUnavailable);
  assert(a.result.settlingSeconds == kUnavailable && !a.result.holdingSeconds);
  // Stored result remains plain data and can be restored without replaying samples.
  Result restored;
  std::memcpy(&restored, &a.result, sizeof(restored));
  assert(restored.peakTenthsC == 650 && restored.normalDrying == false);
  puts("Session metrics: PASS (warm-up, settling, weighted duty, 11-hour run, gaps, target changes, null/zero, non-drying)");
}
