#pragma once
#include <stdint.h>
#include "session_tools.h"

namespace runs {
enum Event : uint8_t { Start, Reached, Target, Extended, Pause, Resume, Timer, Stable, Stop, Fault, Recovered, Warning };
struct Marker { uint32_t second; int16_t value; Event event; };
struct Timeline {
  uint32_t sequence = 0;
  uint8_t count = 0;
  Marker points[32]{};
  void add(uint32_t second, Event event, int value = 0) {
    if (count == 32) {
      for (unsigned i=1; i<31; ++i) points[i]=points[i+1];
      --count;
    }
    points[count++] = {second, static_cast<int16_t>(value), event};
  }
};
struct Checkpoint {
  uint32_t remaining, active;
  uint8_t target, profile, hours, valid;
  bool usable() const {
    return valid == 1 && target >= 35 && target <= 70 && profile < 8 &&
      hours <= 99 && remaining <= session_tools::maxRemaining &&
      (hours ? remaining > 0 : remaining == 0);
  }
};
struct Record {
  uint64_t dutySeconds = 0;
  uint32_t drying = 0, fan = 0, completed = 0, byProfile[8]{};
  uint32_t warmSeconds = 0, warmCount = 0;
  Checkpoint run{};
  uint32_t checksum = 0;
};
inline bool expired(uint32_t now, uint32_t scheduled) {
  return scheduled && now >= scheduled && now - scheduled >= 60;
}
}
