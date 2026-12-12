#include "../src/plain_pi.h"

#include <cassert>
#include <cmath>
#include <iostream>

int main()
{
  PlainPi pi;
  for (int i = 0; i < 1800; ++i)
    assert(pi.update(40.0f, 18.226f, 0.0563f) == 255.0f);
  assert(pi.integral() == 0.0f);
  assert(pi.update(4.0f, 18.226f, 0.0563f) < 75.0f);

  for (int i = 0; i < 6000; ++i)
    pi.update(1.0f, 0.0f, 0.0563f);
  assert(pi.integral() == 255.0f);
  assert(pi.update(-5.0f, 18.226f, 0.0563f) < 165.0f);
  assert(pi.integral() < 255.0f);
  assert(pi.update(-20.0f, 18.226f, 0.0563f) == 0.0f);
  pi.reset();
  assert(pi.integral() == 0.0f && pi.proportional() == 0.0f);
  for (int i = 0; i < 300; ++i)
    assert(pi.update(-20.0f, 18.226f, 0.0563f) == 0.0f);
  assert(pi.integral() == 0.0f);
  assert(pi.update(5.0f, 4.0f, 1.0f) == 25.0f);
  assert(pi.update(5.0f, 4.0f, 0.0f) == 20.0f);
  assert(pi.integral() == 0.0f);

  // The PI loop can recover from a sustained change in heat loss without
  // a preloaded duty. This is a synthetic first-order plant, not dryer data.
  for (float loss : {180.0f, 230.0f})
  {
    float measured = 20.0f;
    pi.reset();
    for (int i = 0; i < 18000; ++i)
    {
      const float duty = pi.update(65.0f - measured, 18.226f, 0.0563f);
      measured += (20.0f + 45.0f * duty / loss - measured) / 360.0f;
    }
    assert(std::fabs(measured - 65.0f) < 0.1f);
    assert(std::fabs(pi.integral() - loss) < 0.1f);
  }

  std::cout << "Plain PI tests passed (cold saturation, unwinding, reset, P-only, and synthetic heat loss)\n";
}
