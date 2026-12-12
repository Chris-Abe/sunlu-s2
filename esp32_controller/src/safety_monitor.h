#pragma once

#include <cstdint>
#include <cstdlib>

enum class SafetyWarning : uint8_t
{
  HeaterNotHeating = 0,
  TargetUnreachable,
  UnexpectedHeating,
  ImplausibleTemperatureChange,
  SensorOutOfRange,
  ControllerOvertemperature,
  Sn8Fault,
  Sn8LinkLost,
  Count
};

constexpr uint16_t safetyWarningMask(SafetyWarning warning)
{
  return static_cast<uint16_t>(1U << static_cast<uint8_t>(warning));
}

inline const char *safetyWarningName(SafetyWarning warning)
{
  switch (warning)
  {
  case SafetyWarning::HeaterNotHeating: return "heater-not-heating";
  case SafetyWarning::TargetUnreachable: return "target-unreachable";
  case SafetyWarning::UnexpectedHeating: return "unexpected-heating";
  case SafetyWarning::ImplausibleTemperatureChange: return "temperature-jump";
  case SafetyWarning::SensorOutOfRange: return "temperature-sensor-range";
  case SafetyWarning::ControllerOvertemperature: return "controller-overtemperature";
  case SafetyWarning::Sn8Fault: return "sn8-fault";
  case SafetyWarning::Sn8LinkLost: return "sn8-link-lost";
  case SafetyWarning::Count: break;
  }
  return "unknown";
}

inline const char *safetyWarningLabel(SafetyWarning warning)
{
  switch (warning)
  {
  case SafetyWarning::HeaterNotHeating: return "Heater is not warming the dryer";
  case SafetyWarning::TargetUnreachable: return "Target temperature appears unreachable";
  case SafetyWarning::UnexpectedHeating: return "Temperature is rising while the heater is off";
  case SafetyWarning::ImplausibleTemperatureChange: return "Implausible temperature change";
  case SafetyWarning::SensorOutOfRange: return "Temperature sensor is outside its expected range";
  case SafetyWarning::ControllerOvertemperature: return "ESP32 controller over-temperature stop";
  case SafetyWarning::Sn8Fault: return "SN8 safety fault";
  case SafetyWarning::Sn8LinkLost: return "SN8 communication lost";
  case SafetyWarning::Count: break;
  }
  return "Unknown safety warning";
}

struct SafetyMonitorInput
{
  uint32_t nowMs = 0;
  int16_t temperatureTenthsC = 0;
  uint16_t rawTemperatureAdc = 0;
  uint8_t targetC = 0;
  uint8_t heaterDuty = 0;
  bool normalDrying = false;
  bool heaterOffMonitoring = false;
  bool telemetryOnline = false;
  uint8_t sn8Fault = 0;
};

struct SafetyMonitorUpdate
{
  uint16_t activeMask = 0;
  uint16_t newEventsMask = 0;
};

// A warning-and-evidence layer only. The SN8 remains the final heater executor
// and enforces its own sensor, over-temperature and communication fail-safes.
class SafetyMonitor
{
 public:
  static constexpr uint32_t kHeaterResponseWindowMs = 5UL * 60UL * 1000UL;
  static constexpr uint32_t kUnreachableWarmupMs = 20UL * 60UL * 1000UL;
  static constexpr uint32_t kUnreachableWindowMs = 5UL * 60UL * 1000UL;
  static constexpr uint32_t kUnexpectedHeatingWindowMs = 10UL * 60UL * 1000UL;
  static constexpr uint32_t kSensorRangeDwellMs = 5000;
  static constexpr uint32_t kLinkLossDwellMs = 5000;
  static constexpr uint32_t kTemperatureJumpHoldMs = 30000;

  SafetyMonitorUpdate update(const SafetyMonitorInput &input)
  {
    const uint16_t previousMask = activeMask_;

    if (input.telemetryOnline)
    {
      hadOnlineTelemetry_ = true;
      offlineSinceMs_ = 0;
      setActive(SafetyWarning::Sn8LinkLost, false);
    }
    else if (hadOnlineTelemetry_)
    {
      if (!offlineSinceMs_)
        offlineSinceMs_ = input.nowMs;
      setActive(SafetyWarning::Sn8LinkLost,
                elapsed(input.nowMs, offlineSinceMs_) >= kLinkLossDwellMs);
    }

    setActive(SafetyWarning::Sn8Fault, input.sn8Fault != 0);
    setActive(SafetyWarning::ControllerOvertemperature,
              input.telemetryOnline && input.temperatureTenthsC >= 780);

    if (!input.telemetryOnline)
    {
      resetThermalWindows();
      setActive(SafetyWarning::SensorOutOfRange, false);
      sensorRangeSinceMs_ = 0;
      lastTemperatureValid_ = false;
      return result(previousMask);
    }

    updateTemperatureJump(input);
    updateSensorRange(input);
    updateHeaterResponse(input);
    updateUnreachableTarget(input);
    updateUnexpectedHeating(input);
    return result(previousMask);
  }

  uint16_t activeMask() const { return activeMask_; }

 private:
  static uint32_t elapsed(uint32_t now, uint32_t then) { return now - then; }

  void setActive(SafetyWarning warning, bool active)
  {
    const uint16_t mask = safetyWarningMask(warning);
    if (active) activeMask_ |= mask;
    else activeMask_ &= static_cast<uint16_t>(~mask);
  }

  SafetyMonitorUpdate result(uint16_t previousMask) const
  {
    SafetyMonitorUpdate update;
    update.activeMask = activeMask_;
    update.newEventsMask = static_cast<uint16_t>(activeMask_ & ~previousMask);
    return update;
  }

  void updateTemperatureJump(const SafetyMonitorInput &input)
  {
    if (lastTemperatureValid_ && elapsed(input.nowMs, lastTemperatureMs_) <= 5000 &&
        std::abs(static_cast<int>(input.temperatureTenthsC) -
                 static_cast<int>(lastTemperatureTenthsC_)) >= 50)
      temperatureJumpUntilMs_ = input.nowMs + kTemperatureJumpHoldMs;
    const bool held = temperatureJumpUntilMs_ &&
                      static_cast<int32_t>(temperatureJumpUntilMs_ - input.nowMs) > 0;
    setActive(SafetyWarning::ImplausibleTemperatureChange, held);
    lastTemperatureTenthsC_ = input.temperatureTenthsC;
    lastTemperatureMs_ = input.nowMs;
    lastTemperatureValid_ = true;
  }

  void updateSensorRange(const SafetyMonitorInput &input)
  {
    const bool invalid = input.rawTemperatureAdc < 1200 || input.rawTemperatureAdc > 3900;
    if (!invalid)
    {
      sensorRangeSinceMs_ = 0;
      setActive(SafetyWarning::SensorOutOfRange, false);
      return;
    }
    if (!sensorRangeSinceMs_)
      sensorRangeSinceMs_ = input.nowMs;
    setActive(SafetyWarning::SensorOutOfRange,
              elapsed(input.nowMs, sensorRangeSinceMs_) >= kSensorRangeDwellMs);
  }

  void updateHeaterResponse(const SafetyMonitorInput &input)
  {
    const int errorTenths = static_cast<int>(input.targetC) * 10 - input.temperatureTenthsC;
    const bool expected = input.normalDrying && input.heaterDuty >= 200 && errorTenths >= 50;
    if (!expected)
    {
      heaterResponseSinceMs_ = 0;
      setActive(SafetyWarning::HeaterNotHeating, false);
      return;
    }
    if (!heaterResponseSinceMs_)
    {
      heaterResponseSinceMs_ = input.nowMs;
      heaterResponseStartTenthsC_ = input.temperatureTenthsC;
      return;
    }
    if (elapsed(input.nowMs, heaterResponseSinceMs_) < kHeaterResponseWindowMs)
      return;
    const bool notHeating = input.temperatureTenthsC - heaterResponseStartTenthsC_ < 10;
    setActive(SafetyWarning::HeaterNotHeating, notHeating);
    heaterResponseSinceMs_ = input.nowMs;
    heaterResponseStartTenthsC_ = input.temperatureTenthsC;
  }

  void updateUnreachableTarget(const SafetyMonitorInput &input)
  {
    const int errorTenths = static_cast<int>(input.targetC) * 10 - input.temperatureTenthsC;
    const bool constrained = input.normalDrying && input.heaterDuty >= 245 && errorTenths >= 15;
    if (!constrained)
    {
      unreachableSinceMs_ = unreachableCheckpointMs_ = 0;
      setActive(SafetyWarning::TargetUnreachable, false);
      return;
    }
    if (!unreachableSinceMs_)
    {
      unreachableSinceMs_ = unreachableCheckpointMs_ = input.nowMs;
      unreachableCheckpointTenthsC_ = input.temperatureTenthsC;
      return;
    }
    if (elapsed(input.nowMs, unreachableCheckpointMs_) < kUnreachableWindowMs)
      return;
    const bool plateau = input.temperatureTenthsC - unreachableCheckpointTenthsC_ < 3;
    if (elapsed(input.nowMs, unreachableSinceMs_) >= kUnreachableWarmupMs)
      setActive(SafetyWarning::TargetUnreachable, plateau);
    unreachableCheckpointMs_ = input.nowMs;
    unreachableCheckpointTenthsC_ = input.temperatureTenthsC;
  }

  void updateUnexpectedHeating(const SafetyMonitorInput &input)
  {
    const bool heaterOff = input.heaterOffMonitoring && input.heaterDuty == 0;
    if (!heaterOff)
    {
      heaterOffSinceMs_ = 0;
      setActive(SafetyWarning::UnexpectedHeating, false);
      return;
    }
    if (!heaterOffSinceMs_)
    {
      heaterOffSinceMs_ = input.nowMs;
      heaterOffStartTenthsC_ = input.temperatureTenthsC;
      return;
    }
    if (elapsed(input.nowMs, heaterOffSinceMs_) < kUnexpectedHeatingWindowMs)
      return;
    setActive(SafetyWarning::UnexpectedHeating,
              input.temperatureTenthsC - heaterOffStartTenthsC_ >= 30);
    heaterOffSinceMs_ = input.nowMs;
    heaterOffStartTenthsC_ = input.temperatureTenthsC;
  }

  void resetThermalWindows()
  {
    heaterResponseSinceMs_ = 0;
    unreachableSinceMs_ = unreachableCheckpointMs_ = 0;
    heaterOffSinceMs_ = 0;
    setActive(SafetyWarning::HeaterNotHeating, false);
    setActive(SafetyWarning::TargetUnreachable, false);
    setActive(SafetyWarning::UnexpectedHeating, false);
    setActive(SafetyWarning::ImplausibleTemperatureChange, false);
  }

  uint16_t activeMask_ = 0;
  bool hadOnlineTelemetry_ = false;
  uint32_t offlineSinceMs_ = 0;
  uint32_t sensorRangeSinceMs_ = 0;
  bool lastTemperatureValid_ = false;
  int16_t lastTemperatureTenthsC_ = 0;
  uint32_t lastTemperatureMs_ = 0;
  uint32_t temperatureJumpUntilMs_ = 0;
  uint32_t heaterResponseSinceMs_ = 0;
  int16_t heaterResponseStartTenthsC_ = 0;
  uint32_t unreachableSinceMs_ = 0;
  uint32_t unreachableCheckpointMs_ = 0;
  int16_t unreachableCheckpointTenthsC_ = 0;
  uint32_t heaterOffSinceMs_ = 0;
  int16_t heaterOffStartTenthsC_ = 0;
};
