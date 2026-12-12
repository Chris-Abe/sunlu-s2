#pragma once

#include <stdint.h>

namespace led_patterns
{
constexpr uint8_t kOff = 0;
constexpr uint8_t kBounce = 1;
constexpr uint8_t kOrbit = 2;
constexpr uint8_t kReverseOrbit = 3;
constexpr uint8_t kComet = 4;
constexpr uint8_t kHeatProgress = 5;
constexpr uint8_t kTimeRemaining = 6;
constexpr uint8_t kAlternatingHalves = 7;
constexpr uint8_t kSolid = 8;
constexpr uint8_t kCustom = 9;
constexpr uint8_t kMaximumMode = kCustom;
constexpr uint8_t kSegmentCount = 16;

constexpr uint16_t kAllOff = 0xFFFFu;
constexpr uint16_t kAllOn = 0x0000u;

inline uint16_t rotateLeft(uint16_t value, uint8_t shift)
{
  shift &= 0x0Fu;
  return shift == 0 ? value
                    : static_cast<uint16_t>((value << shift) | (value >> (16 - shift)));
}

inline uint16_t rotateRight(uint16_t value, uint8_t shift)
{
  shift &= 0x0Fu;
  return shift == 0 ? value
                    : static_cast<uint16_t>((value >> shift) | (value << (16 - shift)));
}

inline uint16_t filledSegments(uint8_t count)
{
  if (count == 0) return kAllOff;
  if (count >= kSegmentCount) return kAllOn;
  return static_cast<uint16_t>(~((1u << count) - 1u));
}

inline uint8_t scaledSegments(uint32_t value, uint32_t maximum, bool roundUp = false)
{
  if (maximum == 0) return kSegmentCount;
  if (value >= maximum) return kSegmentCount;
  const uint32_t numerator = value * kSegmentCount + (roundUp && value ? maximum - 1u : maximum / 2u);
  const uint32_t scaled = numerator / maximum;
  return static_cast<uint8_t>(scaled > kSegmentCount ? kSegmentCount : scaled);
}

inline uint16_t pattern(uint8_t mode, uint32_t nowMs, int16_t temperatureTenthsC,
                        uint8_t targetC, uint32_t remainingSeconds,
                        uint32_t totalSeconds)
{
  static constexpr uint16_t bounce[16] = {
      0xFE7F, 0xFDBF, 0xFBDF, 0xF7EF, 0xEFF7, 0xDFFB, 0xBFFD, 0x7FFE,
      0xBFFD, 0xDFFB, 0xEFF7, 0xF7EF, 0xFBDF, 0xFDBF, 0xFE7F, 0xFFFF};

  switch (mode)
  {
  case kOff:
    return kAllOff;
  case kBounce:
    return bounce[(nowMs / 350u) & 0x0Fu];
  case kOrbit:
    return rotateLeft(0xE738u, (nowMs / 400u) & 0x0Fu);
  case kReverseOrbit:
    return rotateRight(0xE738u, (nowMs / 400u) & 0x0Fu);
  case kComet:
    return static_cast<uint16_t>(~rotateLeft(0x0007u, (nowMs / 180u) & 0x0Fu));
  case kHeatProgress:
  {
    constexpr int16_t baselineTenthsC = 250;
    const int16_t targetTenthsC = static_cast<int16_t>(targetC) * 10;
    if (targetTenthsC <= baselineTenthsC) return kAllOn;
    const int16_t progress = temperatureTenthsC <= baselineTenthsC
                                 ? 0
                                 : temperatureTenthsC >= targetTenthsC
                                       ? targetTenthsC - baselineTenthsC
                                       : temperatureTenthsC - baselineTenthsC;
    return filledSegments(scaledSegments(static_cast<uint32_t>(progress),
                                         static_cast<uint32_t>(targetTenthsC - baselineTenthsC)));
  }
  case kTimeRemaining:
    return filledSegments(scaledSegments(remainingSeconds, totalSeconds, true));
  case kAlternatingHalves:
    return (nowMs / 500u) & 1u ? 0x00FFu : 0xFF00u;
  case kSolid:
    return kAllOn;
  default:
    return kAllOff;
  }
}

// Custom frames use the intuitive representation exposed by the API and Web
// editor: one bit means lit. The SN8/74HC595 output word is active-low.
inline uint16_t customPattern(const uint16_t *frames, uint8_t frameCount,
                              uint16_t frameDurationMs, uint32_t nowMs)
{
  if (!frames || frameCount == 0 || frameDurationMs == 0) return kAllOff;
  const uint8_t index = static_cast<uint8_t>((nowMs / frameDurationMs) % frameCount);
  return static_cast<uint16_t>(~frames[index]);
}

inline uint8_t lcdMode(uint8_t mode)
{
  return mode <= kOrbit ? mode : kOrbit;
}
} // namespace led_patterns
