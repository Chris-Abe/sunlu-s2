#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace drying_metrics
{
constexpr uint32_t kTrendWindowSeconds = 15U * 60U;
constexpr uint32_t kMinimumTrendSpanSeconds = 5U * 60U;
constexpr uint32_t kMaximumHistoryGapSeconds = 20U;
constexpr size_t kMinimumTrendSamples = 12;
constexpr float kSmartDryStableTrendGm3PerHour = 0.20f;
constexpr float kStateTrendEnterGm3PerHour = 0.50f;
constexpr float kStateTrendExitGm3PerHour = 0.35f;

inline int8_t moistureTrendDirection(float trendGm3PerHour, int8_t previousDirection)
{
  if (!std::isfinite(trendGm3PerHour))
    return 0;
  if (previousDirection > 0 && trendGm3PerHour > kStateTrendExitGm3PerHour)
    return 1;
  if (previousDirection < 0 && trendGm3PerHour < -kStateTrendExitGm3PerHour)
    return -1;
  if (trendGm3PerHour > kStateTrendEnterGm3PerHour)
    return 1;
  if (trendGm3PerHour < -kStateTrendEnterGm3PerHour)
    return -1;
  return 0;
}

template <typename Sample>
bool settledWindowStart(const Sample *samples, size_t count,
                        int16_t targetTenthsC, int16_t bandTenthsC,
                        uint32_t requiredSeconds, uint32_t maximumGapSeconds,
                        uint8_t validFlag, size_t &first)
{
  first = count;
  if (!samples || count < 2)
    return false;

  size_t start = count - 1;
  const auto validAndInBand = [&](size_t index) {
    return (samples[index].flags & validFlag) &&
           std::abs(samples[index].temperatureTenthsC - targetTenthsC) <= bandTenthsC;
  };
  if (!validAndInBand(start))
    return false;

  while (start > 0)
  {
    const uint32_t currentSeconds = samples[start].elapsedSeconds;
    const uint32_t previousSeconds = samples[start - 1].elapsedSeconds;
    if (!validAndInBand(start - 1) || currentSeconds <= previousSeconds ||
        currentSeconds - previousSeconds > maximumGapSeconds)
      break;
    --start;
  }
  first = start;
  return samples[count - 1].elapsedSeconds - samples[start].elapsedSeconds >= requiredSeconds;
}

inline bool smartDryEligible(bool enabled, bool temperatureSettled,
                             bool trendReady, float trendGm3PerHour,
                             uint32_t elapsedSeconds, uint8_t minimumHours)
{
  return enabled && temperatureSettled && trendReady &&
         elapsedSeconds >= static_cast<uint32_t>(minimumHours) * 3600U &&
         std::isfinite(trendGm3PerHour) &&
         std::fabs(trendGm3PerHour) <= kSmartDryStableTrendGm3PerHour;
}

inline float absoluteHumidityGm3(float temperatureC, float relativeHumidityPercent)
{
  if (!std::isfinite(temperatureC) || !std::isfinite(relativeHumidityPercent) ||
      relativeHumidityPercent <= 0.0f || relativeHumidityPercent > 100.0f ||
      temperatureC < -40.0f || temperatureC > 100.0f)
    return 0.0f;
  const float saturationHpa =
      6.112f * std::exp((17.67f * temperatureC) / (temperatureC + 243.5f));
  return 2.1674f * relativeHumidityPercent * saturationHpa /
         (273.15f + temperatureC);
}

inline float dewPointC(float temperatureC, float relativeHumidityPercent)
{
  if (!std::isfinite(temperatureC) || !std::isfinite(relativeHumidityPercent) ||
      relativeHumidityPercent <= 0.0f || relativeHumidityPercent > 100.0f ||
      temperatureC < -40.0f || temperatureC > 100.0f)
    return temperatureC;
  constexpr float a = 17.62f;
  constexpr float b = 243.12f;
  const float gamma = std::log(relativeHumidityPercent / 100.0f) +
                      (a * temperatureC) / (b + temperatureC);
  return b * gamma / (a - gamma);
}

template <typename Sample>
bool moistureTrendGm3PerHour(const Sample *samples, size_t count, float &trend)
{
  trend = 0.0f;
  if (!samples || count < kMinimumTrendSamples)
    return false;

  const uint32_t latestSeconds = samples[count - 1].elapsedSeconds;
  size_t first = 0;
  while (first + 1 < count &&
         latestSeconds - samples[first].elapsedSeconds > kTrendWindowSeconds)
    ++first;
  const size_t used = count - first;
  if (used < kMinimumTrendSamples ||
      latestSeconds - samples[first].elapsedSeconds < kMinimumTrendSpanSeconds)
    return false;

  const double originSeconds = samples[first].elapsedSeconds;
  double sumX = 0.0;
  double sumY = 0.0;
  double sumXX = 0.0;
  double sumXY = 0.0;
  for (size_t i = first; i < count; ++i)
  {
    const double xHours =
        (static_cast<double>(samples[i].elapsedSeconds) - originSeconds) / 3600.0;
    const double y = samples[i].absoluteHumidityHundredths / 100.0;
    sumX += xHours;
    sumY += y;
    sumXX += xHours * xHours;
    sumXY += xHours * y;
  }
  const double denominator = used * sumXX - sumX * sumX;
  if (std::fabs(denominator) < 1e-12)
    return false;
  trend = static_cast<float>((used * sumXY - sumX * sumY) / denominator);
  return std::isfinite(trend);
}
}
