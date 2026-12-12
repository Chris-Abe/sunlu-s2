#pragma once

#include <cmath>

struct ImcPiResult {
  bool valid;
  float kp;
  float ki;
  float kd;
  float physicalProcessGain;
  float lambdaSeconds;
};

inline float clampPidValue(float value, float low, float high) {
  return value < low ? low : value > high ? high : value;
}

inline ImcPiResult calculateConservativeImcPi(float normalizedProcessGain,
                                              float inputSpan,
                                              float outputSpan,
                                              float deadTimeSeconds,
                                              float tauSeconds) {
  if (!std::isfinite(normalizedProcessGain) || !std::isfinite(inputSpan) ||
      !std::isfinite(outputSpan) || !std::isfinite(deadTimeSeconds) ||
      !std::isfinite(tauSeconds) || normalizedProcessGain <= 0.0f ||
      inputSpan <= 0.0f || outputSpan <= 0.0f || deadTimeSeconds <= 0.0f ||
      tauSeconds <= 0.0f) {
    return {false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
  }

  // sTune reports gain in normalized input/output spans. Convert that to the
  // physical plant gain used by the PI loop: degrees C per output-duty count.
  const float physicalGain = normalizedProcessGain * inputSpan / outputSpan;
  if (!std::isfinite(physicalGain) || physicalGain <= 0.0f)
    return {false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

  // Responsive IMC/SIMC-inspired PI tuning with a minimum response time
  // based on the measured dead time.
  const float lambda =
      std::fmax(tauSeconds / 4.0f, std::fmax(3.0f * deadTimeSeconds, 60.0f));
  const float controllerGain = tauSeconds / (physicalGain * (lambda + deadTimeSeconds));
  const float integralTime = std::fmax(tauSeconds / 3.0f, 60.0f);
  const float integralGain = controllerGain / integralTime;
  return {
      true,
      clampPidValue(controllerGain, 0.1f, 100.0f),
      clampPidValue(integralGain, 0.0001f, 5.0f),
      0.0f,
      physicalGain,
      lambda,
  };
}

inline float thermalAutotuneStepDutyEstimate(float targetC) {
  // Use a lower, fixed heater step during identification.
  return clampPidValue((targetC - 25.0f) * 5.0f, 50.0f, 220.0f);
}
