#pragma once

#include <Arduino.h>

#include "sn8_link.h"

class OtaRecovery {
 public:
  static constexpr uint32_t kMinimumBootMs = 30000;
  static constexpr uint32_t kHealthyWindowMs = 10000;
  static constexpr uint32_t kValidationDeadlineMs = 120000;

  void begin();
  void tick(uint32_t nowMs, bool wifiReady, bool webReady,
            const Sn8Telemetry &telemetry);
  bool prepareManualRollback();
  bool pendingValidation() const { return pendingValidation_; }
  String statusJson() const;
  void refreshFallback();

 private:
  bool liveHealthReady(uint32_t nowMs, bool wifiReady, bool webReady,
                       const Sn8Telemetry &telemetry) const;
  const char *runningSlot() const;
  const char *fallbackSlot() const;
  String fallbackBuild() const;

  bool rollbackAvailable_ = false;
  String fallbackBuildCache_;
  const void *runningPartition_ = nullptr;
  bool pendingValidation_ = false;
  bool validationHealthReady_ = false;
  bool validationFailed_ = false;
  uint32_t validationStartedMs_ = 0;
  uint32_t healthySinceMs_ = 0;
};
