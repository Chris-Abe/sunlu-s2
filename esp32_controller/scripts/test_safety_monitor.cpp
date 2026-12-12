#include <cassert>
#include <cstdint>
#include <iostream>

#include "../src/safety_monitor.h"

namespace
{
  bool has(const SafetyMonitorUpdate &update, SafetyWarning warning)
  {
    return update.activeMask & safetyWarningMask(warning);
  }

  SafetyMonitorInput healthy(uint32_t seconds, int16_t temperatureTenths,
                             uint8_t target = 65, uint8_t duty = 255)
  {
    SafetyMonitorInput input{};
    input.nowMs = 1000 + seconds * 1000;
    input.temperatureTenthsC = temperatureTenths;
    input.rawTemperatureAdc = 2500;
    input.targetC = target;
    input.heaterDuty = duty;
    input.normalDrying = true;
    input.telemetryOnline = true;
    return input;
  }
}

int main()
{
  {
    SafetyMonitor monitor;
    SafetyMonitorUpdate update{};
    for (uint32_t second = 0; second <= 600; ++second)
      update = monitor.update(healthy(second, 300 + static_cast<int16_t>(second / 2)));
    assert(update.activeMask == 0);
  }
  {
    SafetyMonitor monitor;
    SafetyMonitorUpdate update{};
    for (uint32_t second = 0; second <= 301; ++second)
      update = monitor.update(healthy(second, 300));
    assert(has(update, SafetyWarning::HeaterNotHeating));
  }
  {
    SafetyMonitor monitor;
    SafetyMonitorUpdate update{};
    for (uint32_t second = 0; second <= 1201; ++second)
      update = monitor.update(healthy(second, 630));
    assert(has(update, SafetyWarning::TargetUnreachable));
    assert(!has(update, SafetyWarning::HeaterNotHeating));
  }
  {
    SafetyMonitor monitor;
    SafetyMonitorUpdate update{};
    for (uint32_t second = 0; second <= 601; ++second)
    {
      auto input = healthy(second, 600 + static_cast<int16_t>(second / 30), 65, 0);
      input.normalDrying = false;
      input.heaterOffMonitoring = true;
      update = monitor.update(input);
    }
    assert(!has(update, SafetyWarning::UnexpectedHeating));
  }
  {
    SafetyMonitor monitor;
    SafetyMonitorUpdate update{};
    for (uint32_t second = 0; second <= 601; ++second)
    {
      auto input = healthy(second, 300 + static_cast<int16_t>(second / 15), 65, 0);
      input.normalDrying = false;
      input.heaterOffMonitoring = true;
      update = monitor.update(input);
    }
    assert(has(update, SafetyWarning::UnexpectedHeating));
  }
  {
    SafetyMonitor monitor;
    monitor.update(healthy(0, 300));
    const auto update = monitor.update(healthy(1, 360));
    assert(has(update, SafetyWarning::ImplausibleTemperatureChange));
  }
  {
    SafetyMonitor monitor;
    SafetyMonitorUpdate update{};
    for (uint32_t second = 0; second <= 6; ++second)
    {
      auto input = healthy(second, 300);
      input.rawTemperatureAdc = 4095;
      update = monitor.update(input);
    }
    assert(has(update, SafetyWarning::SensorOutOfRange));
  }
  {
    SafetyMonitor monitor;
    monitor.update(healthy(0, 300));
    const auto update = monitor.update(healthy(1, 780));
    assert(has(update, SafetyWarning::ControllerOvertemperature));
  }
  {
    SafetyMonitor monitor;
    monitor.update(healthy(0, 300));
    auto input = healthy(1, 300);
    input.sn8Fault = 3;
    const auto update = monitor.update(input);
    assert(has(update, SafetyWarning::Sn8Fault));
  }
  {
    SafetyMonitor monitor;
    monitor.update(healthy(0, 300));
    SafetyMonitorUpdate update{};
    for (uint32_t second = 1; second <= 7; ++second)
    {
      auto input = healthy(second, 300);
      input.telemetryOnline = false;
      update = monitor.update(input);
    }
    assert(has(update, SafetyWarning::Sn8LinkLost));
  }
  std::cout << "safety monitor tests passed\n";
  return 0;
}
