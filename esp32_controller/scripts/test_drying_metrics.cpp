#include <cassert>
#include <cmath>
#include <cstdint>

#include "../src/drying_metrics.h"

namespace
{
struct Sample
{
  uint32_t elapsedSeconds;
  uint16_t absoluteHumidityHundredths;
  int16_t temperatureTenthsC;
  uint8_t flags;
};

bool near(float actual, float expected, float tolerance)
{
  return std::fabs(actual - expected) <= tolerance;
}
}

int main()
{
  assert(near(drying_metrics::absoluteHumidityGm3(30.0f, 35.0f), 10.62f, 0.03f));
  assert(near(drying_metrics::dewPointC(30.0f, 35.0f), 12.86f, 0.05f));
  assert(drying_metrics::absoluteHumidityGm3(30.0f, 0.0f) == 0.0f);

  Sample rising[61]{};
  for (size_t i = 0; i < 61; ++i)
  {
    rising[i].elapsedSeconds = static_cast<uint32_t>(i * 10);
    rising[i].absoluteHumidityHundredths =
        static_cast<uint16_t>(1000 + i * 2); // 1.2 g/m3 over ten minutes.
  }
  float trend = 0.0f;
  assert(drying_metrics::moistureTrendGm3PerHour(rising, 61, trend));
  assert(near(trend, 7.2f, 0.02f));

  assert(!drying_metrics::moistureTrendGm3PerHour(rising, 12, trend));

  Sample stable[91]{};
  for (size_t i = 0; i < 91; ++i)
  {
    stable[i].elapsedSeconds = static_cast<uint32_t>(i * 10);
    stable[i].absoluteHumidityHundredths =
        static_cast<uint16_t>(1500 + (i % 2));
  }
  assert(drying_metrics::moistureTrendGm3PerHour(stable, 91, trend));
  assert(std::fabs(trend) < 0.02f);

  assert(drying_metrics::smartDryEligible(true, true, true, 0.15f, 7200, 2));
  assert(!drying_metrics::smartDryEligible(true, true, true, 0.21f, 7200, 2));
  assert(!drying_metrics::smartDryEligible(true, true, true, 0.10f, 7199, 2));
  assert(!drying_metrics::smartDryEligible(false, true, true, 0.0f, 7200, 2));
  assert(drying_metrics::moistureTrendDirection(0.51f, 0) == 1);
  assert(drying_metrics::moistureTrendDirection(0.49f, 0) == 0);
  assert(drying_metrics::moistureTrendDirection(0.36f, 1) == 1);
  assert(drying_metrics::moistureTrendDirection(0.34f, 1) == 0);
  assert(drying_metrics::moistureTrendDirection(-0.51f, 0) == -1);
  assert(drying_metrics::moistureTrendDirection(-0.36f, -1) == -1);
  assert(drying_metrics::moistureTrendDirection(-0.34f, -1) == 0);

  constexpr uint8_t valid = 0x02;
  Sample jittered[29]{};
  uint32_t seconds = 0;
  for (size_t i = 0; i < 29; ++i)
  {
    jittered[i].elapsedSeconds = seconds;
    jittered[i].temperatureTenthsC = 650 + static_cast<int16_t>(i % 3) - 1;
    jittered[i].flags = valid;
    seconds += i % 2 ? 11 : 10;
  }
  size_t first = 99;
  assert(!drying_metrics::settledWindowStart(
      jittered, 29, 650, 8, 300, 20, valid, first));

  Sample crossed[30]{};
  for (size_t i = 0; i < 29; ++i) crossed[i] = jittered[i];
  crossed[29] = {305, 1500, 650, valid};
  assert(drying_metrics::settledWindowStart(
      crossed, 30, 650, 8, 300, 20, valid, first));
  assert(first == 0);

  crossed[10].temperatureTenthsC = 641;
  assert(!drying_metrics::settledWindowStart(
      crossed, 30, 650, 8, 300, 20, valid, first));
  crossed[10].temperatureTenthsC = 650;
  crossed[10].flags = 0;
  assert(!drying_metrics::settledWindowStart(
      crossed, 30, 650, 8, 300, 20, valid, first));
  crossed[10].flags = valid;
  crossed[10].elapsedSeconds = crossed[9].elapsedSeconds + 21;
  for (size_t i = 11; i < 30; ++i)
    crossed[i].elapsedSeconds = crossed[i - 1].elapsedSeconds + 10;
  assert(!drying_metrics::settledWindowStart(
      crossed, 30, 650, 8, 300, 20, valid, first));
}
