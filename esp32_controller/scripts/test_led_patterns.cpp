#include <cassert>
#include <cstdint>

#include "../src/led_patterns.h"

int main()
{
  using namespace led_patterns;

  assert(pattern(kOff, 0, 300, 65, 3600, 3600) == kAllOff);
  assert(pattern(kSolid, 0, 300, 65, 3600, 3600) == kAllOn);
  assert(pattern(kOrbit, 0, 300, 65, 3600, 3600) == 0xE738u);
  assert(pattern(kOrbit, 400, 300, 65, 3600, 3600) == rotateLeft(0xE738u, 1));
  assert(pattern(kReverseOrbit, 400, 300, 65, 3600, 3600) == rotateRight(0xE738u, 1));
  assert(pattern(kComet, 0, 300, 65, 3600, 3600) == 0xFFF8u);

  assert(pattern(kHeatProgress, 0, 250, 65, 0, 0) == kAllOff);
  assert(pattern(kHeatProgress, 0, 450, 65, 0, 0) == filledSegments(8));
  assert(pattern(kHeatProgress, 0, 650, 65, 0, 0) == kAllOn);

  assert(pattern(kTimeRemaining, 0, 300, 65, 3600, 3600) == kAllOn);
  assert(pattern(kTimeRemaining, 0, 300, 65, 1800, 3600) == filledSegments(8));
  assert(pattern(kTimeRemaining, 0, 300, 65, 1, 3600) == filledSegments(1));
  assert(pattern(kTimeRemaining, 0, 300, 65, 0, 3600) == kAllOff);

  assert(pattern(kAlternatingHalves, 0, 300, 65, 0, 0) == 0xFF00u);
  assert(pattern(kAlternatingHalves, 500, 300, 65, 0, 0) == 0x00FFu);
  const uint16_t customFrames[] = {0x0001u, 0x8000u};
  assert(customPattern(customFrames, 2, 250, 0) == 0xFFFEu);
  assert(customPattern(customFrames, 2, 250, 250) == 0x7FFFu);
  assert(customPattern(nullptr, 0, 250, 0) == kAllOff);
  assert(pattern(99, 0, 300, 65, 0, 0) == kAllOff);
  assert(lcdMode(kOff) == 0);
  assert(lcdMode(kBounce) == 1);
  assert(lcdMode(kOrbit) == 2);
  assert(lcdMode(kSolid) == 2);
  assert(lcdMode(kCustom) == 2);
}
