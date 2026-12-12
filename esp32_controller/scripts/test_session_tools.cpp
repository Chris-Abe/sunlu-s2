#include "../src/session_tools.h"
#include <cassert>
#include <cstdio>
int main() {
  using namespace session_tools;
  uint32_t points[720]{}, stride = 1;
  size_t count = 0;
  for (uint32_t i = 0; i <= 99 * 360; ++i) {
    append(points, count, stride, i, i);
    assert(count <= 720 && points[0] == 0 && points[count-1] == i);
    for (size_t j = 0; j + 1 < count; ++j)
      assert(points[j] == j * stride && points[j] < points[j+1]);
  }
  assert(waitForTarget(5399, 599, 60));
  assert(!waitForTarget(5400, 599, 60));
  assert(!waitForTarget(5, 600, 60));
  uint32_t seconds = 0;
  assert(!extend(seconds, 15));
  seconds = 1;
  assert(!extend(seconds, 20));
  assert(extend(seconds, 15) && extend(seconds, 30) && extend(seconds, 60));
  assert(seconds == 6301);
  seconds = maxRemaining - 900;
  assert(extend(seconds, 15) && !extend(seconds, 15) && seconds == maxRemaining);
  puts("PASS: 99-hour adaptive trace, target wait and timer limits");
}
