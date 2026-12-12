#include <cassert>
#include <cmath>
#include <limits>

#include "../src/pid_autotune_math.h"

namespace {
bool near(float actual, float expected, float tolerance = 0.01f) {
  return std::fabs(actual - expected) <= tolerance;
}
}

int main() {
  const ImcPiResult nominal = calculateConservativeImcPi(1.0f, 60.0f, 255.0f, 30.0f, 600.0f);
  assert(nominal.valid);
  assert(near(nominal.physicalProcessGain, 60.0f / 255.0f));
  assert(near(nominal.lambdaSeconds, 150.0f));
  assert(near(nominal.kp, 14.1667f));
  assert(near(nominal.ki, 0.070833f));
  assert(nominal.kd == 0.0f);

  const ImcPiResult clamped = calculateConservativeImcPi(0.001f, 60.0f, 255.0f, 1.0f, 10.0f);
  assert(clamped.valid);
  assert(clamped.kp == 100.0f);
  assert(clamped.ki == 5.0f);
  assert(clamped.kd == 0.0f);

  assert(near(thermalAutotuneStepDutyEstimate(50.0f), 125.0f));
  assert(near(thermalAutotuneStepDutyEstimate(65.0f), 200.0f));

  assert(!calculateConservativeImcPi(0.0f, 60.0f, 255.0f, 30.0f, 600.0f).valid);
  assert(!calculateConservativeImcPi(1.0f, 0.0f, 255.0f, 30.0f, 600.0f).valid);
  assert(!calculateConservativeImcPi(1.0f, 60.0f, 255.0f, 0.0f, 600.0f).valid);
  assert(!calculateConservativeImcPi(1.0f, 60.0f, 255.0f, 30.0f, 0.0f).valid);
  assert(!calculateConservativeImcPi(std::numeric_limits<float>::quiet_NaN(),
                                    60.0f, 255.0f, 30.0f, 600.0f).valid);
}
