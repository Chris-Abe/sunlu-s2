#pragma once

#include <cmath>
#include <cstdint>

namespace session_metrics {
constexpr uint32_t kUnavailable = UINT32_MAX;
constexpr uint32_t kSettlingSeconds = 300;
constexpr uint32_t kMaximumGapSeconds = 5;

// Plain data, persisted separately from the unchanged legacy history/settings.
struct Result {
  uint32_t timeToTargetSeconds = kUnavailable;
  uint32_t settlingSeconds = kUnavailable;
  uint32_t holdingSeconds = 0;
  float holdingDutySeconds = 0;
  float startAbsoluteHumidity = 0;
  float endAbsoluteHumidity = 0;
  float finalTrend = 0;
  int16_t peakTenthsC = 0;
  int16_t startTenthsC = 0;
  int16_t endTenthsC = 0;
  uint8_t startRh = 0;
  uint8_t endRh = 0;
  uint8_t initialTargetC = 0;
  uint8_t normalDrying = 0;
  uint8_t hasReading = 0;
  uint8_t targetChanged = 0;
  uint8_t trendReady = 0;
  uint8_t hasGaps = 0;
};

class Accumulator {
 public:
  Result result{};
  void reset(uint8_t target, bool normal) {
    *this = Accumulator{};
    result.initialTargetC = target;
    result.normalDrying = normal;
  }

  void observe(uint32_t seconds, int16_t temperature, uint8_t rh,
               float absoluteHumidity, uint8_t duty, uint8_t target,
               bool valid, bool trendReady, float trend) {
    if (target != result.initialTargetC) result.targetChanged = true;
    result.trendReady = false; // Never retain an old trend after losing readiness.
    if (!valid || !std::isfinite(absoluteHumidity)) {
      result.hasGaps = true;
      stableSince_ = kUnavailable;
      previousSettled_ = false;
      return;
    }
    const bool first = !result.hasReading;
    const uint32_t dt = first ? 0 : seconds - previousSeconds_;
    if (dt > kMaximumGapSeconds) {
      result.hasGaps = true;
      stableSince_ = kUnavailable;
      previousSettled_ = false;
    }
    if (first) {
      result.startTenthsC = temperature;
      result.startRh = rh;
      result.startAbsoluteHumidity = absoluteHumidity;
      result.peakTenthsC = temperature;
    }
    result.hasReading = true;
    if (temperature > result.peakTenthsC) result.peakTenthsC = temperature;
    result.endTenthsC = temperature;
    result.endRh = rh;
    result.endAbsoluteHumidity = absoluteHumidity;
    const bool comparable = result.normalDrying && !result.targetChanged;
    if (comparable && temperature >= target * 10 && result.timeToTargetSeconds == kUnavailable)
      result.timeToTargetSeconds = seconds;
    const bool inBand = comparable && std::abs(temperature - target * 10) <= 8;
    if (!inBand) stableSince_ = kUnavailable;
    else if (stableSince_ == kUnavailable) stableSince_ = seconds;
    const bool settled = inBand && seconds - stableSince_ >= kSettlingSeconds;
    if (settled && result.settlingSeconds == kUnavailable)
      result.settlingSeconds = stableSince_;
    // Time-weighted duty, only between two confirmed settled observations.
    if (settled && previousSettled_ && dt <= kMaximumGapSeconds) {
      result.holdingSeconds += dt;
      result.holdingDutySeconds += (previousDuty_ + duty) * 0.5f * dt;
    }
    result.trendReady = comparable && settled && trendReady && std::isfinite(trend);
    if (result.trendReady) result.finalTrend = trend;
    previousSeconds_ = seconds;
    previousDuty_ = duty;
    previousSettled_ = settled;
  }

 private:
  uint32_t stableSince_ = kUnavailable;
  uint32_t previousSeconds_ = 0;
  uint8_t previousDuty_ = 0;
  bool previousSettled_ = false;
};
} // namespace session_metrics
