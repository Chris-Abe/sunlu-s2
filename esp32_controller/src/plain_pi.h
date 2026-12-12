#pragma once

#include <algorithm>

class PlainPi
{
 public:
  static constexpr float kMaximumDuty = 255.0f;

  // Called at the controller's existing one-second cadence. Ki is expressed
  // in heater duty counts per degree Celsius per second.
  float update(float errorC, float kp, float ki)
  {
    proportional_ = kp * errorC;
    if (ki == 0.0f)
      integral_ = 0.0f;

    const float duty = proportional_ + integral_;
    const float increment = ki * errorC;
    // Allow integration up to the actuator limit, and let an error in the
    // opposite direction unwind the stored correction.
    if (increment > 0.0f)
      integral_ += std::min(increment, std::max(0.0f, kMaximumDuty - duty));
    else if (increment < 0.0f)
      integral_ -= std::min(-increment, std::max(0.0f, duty));

    integral_ = clampDuty(integral_);
    return clampDuty(proportional_ + integral_);
  }

  void reset()
  {
    proportional_ = 0.0f;
    integral_ = 0.0f;
  }

  float proportional() const { return proportional_; }
  float integral() const { return integral_; }

 private:
  static float clampDuty(float duty)
  {
    if (duty < 0.0f) return 0.0f;
    if (duty > kMaximumDuty) return kMaximumDuty;
    return duty;
  }

  float proportional_ = 0.0f;
  float integral_ = 0.0f;
};
