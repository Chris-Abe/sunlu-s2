#include "ota_recovery.h"

#include <esp_app_format.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_system.h>

namespace {
const esp_partition_t *asPartition(const void *partition) {
  return static_cast<const esp_partition_t *>(partition);
}

const char *slotName(const esp_partition_t *partition) {
  if (!partition) return "unknown";
  if (partition->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_0) return "ota_0";
  if (partition->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_1) return "ota_1";
  return partition->label;
}
}

void OtaRecovery::begin() {
  const esp_partition_t *running = esp_ota_get_running_partition();
  runningPartition_ = running;
  validationStartedMs_ = millis();

  esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
  pendingValidation_ = running &&
      esp_ota_get_state_partition(running, &state) == ESP_OK &&
      state == ESP_OTA_IMG_PENDING_VERIFY;

  refreshFallback();
  Serial.printf("OTA recovery: running %s, state %d%s\n", runningSlot(),
                static_cast<int>(state),
                pendingValidation_ ? ", validation armed" : "");
}

bool OtaRecovery::liveHealthReady(uint32_t nowMs, bool wifiReady,
                                  bool webReady,
                                  const Sn8Telemetry &telemetry) const {
  return wifiReady && webReady && telemetry.online &&
         telemetry.transactions >= 50 &&
         nowMs - telemetry.receivedAtMs <= 500;
}

void OtaRecovery::tick(uint32_t nowMs, bool wifiReady, bool webReady,
                       const Sn8Telemetry &telemetry) {
  if (!pendingValidation_) return;

  validationHealthReady_ = liveHealthReady(nowMs, wifiReady, webReady, telemetry);
  if (validationHealthReady_) {
    if (!healthySinceMs_) healthySinceMs_ = nowMs;
  } else {
    healthySinceMs_ = 0;
  }

  const bool minimumBootComplete = nowMs - validationStartedMs_ >= kMinimumBootMs;
  const bool healthyLongEnough = healthySinceMs_ &&
      nowMs - healthySinceMs_ >= kHealthyWindowMs;
  if (minimumBootComplete && healthyLongEnough) {
    if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
      pendingValidation_ = false;
      refreshFallback();
      Serial.println("OTA recovery: image confirmed healthy");
      return;
    }
  }

  if (nowMs - validationStartedMs_ < kValidationDeadlineMs) return;
  validationFailed_ = true;
  Serial.println("OTA recovery: health deadline missed; rolling back");
  if (esp_ota_check_rollback_is_possible()) {
    esp_ota_mark_app_invalid_rollback_and_reboot();
    return;
  }

  // A first USB installation may have no previous OTA image. Avoid turning a
  // recoverable device into an unbootable one when there is nowhere to return.
  Serial.println("OTA recovery: no fallback image; retaining current image");
  if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK)
    pendingValidation_ = false;
}

bool OtaRecovery::prepareManualRollback() {
  if (pendingValidation_ || !esp_ota_check_rollback_is_possible()) return false;
  const esp_partition_t *fallback =
      esp_ota_get_next_update_partition(asPartition(runningPartition_));
  if (!fallback || fallback == asPartition(runningPartition_)) return false;
  return esp_ota_set_boot_partition(fallback) == ESP_OK;
}

const char *OtaRecovery::runningSlot() const {
  return slotName(asPartition(runningPartition_));
}

const char *OtaRecovery::fallbackSlot() const {
  return slotName(esp_ota_get_next_update_partition(asPartition(runningPartition_)));
}

String OtaRecovery::fallbackBuild() const {
  const esp_partition_t *fallback =
      esp_ota_get_next_update_partition(asPartition(runningPartition_));
  esp_app_desc_t description{};
  if (!fallback || esp_ota_get_partition_description(fallback, &description) != ESP_OK)
    return String();
  String result(description.version);
  if (strlen(description.date)) {
    result += F(" · ");
    result += description.date;
    result += ' ';
    result += description.time;
  }
  return result;
}

void OtaRecovery::refreshFallback() {
  // This validates the fallback image in flash; never repeat it for every
  // HTTP/SSE/MQTT status snapshot. Manual rollback still validates afresh.
  rollbackAvailable_ = esp_ota_check_rollback_is_possible();
  fallbackBuildCache_ = fallbackBuild();
}

String OtaRecovery::statusJson() const {
  const bool rollbackAvailable = !pendingValidation_ && rollbackAvailable_;
  uint32_t remainingSeconds = 0;
  if (pendingValidation_) {
    const uint32_t elapsed = millis() - validationStartedMs_;
    remainingSeconds = elapsed >= kValidationDeadlineMs
        ? 0 : (kValidationDeadlineMs - elapsed + 999) / 1000;
  }
  const String &candidate = fallbackBuildCache_;

  String json;
  json.reserve(260);
  json += F("{\"state\":\"");
  json += pendingValidation_ ? "validating" : validationFailed_ ? "failed" : "valid";
  json += F("\",\"automatic_rollback_armed\":");
  json += pendingValidation_ ? "true" : "false";
  json += F(",\"health_ready\":");
  json += validationHealthReady_ ? "true" : "false";
  json += F(",\"validation_deadline_s\":");
  json += remainingSeconds;
  json += F(",\"running_slot\":\"");
  json += runningSlot();
  json += F("\",\"rollback_available\":");
  json += rollbackAvailable ? "true" : "false";
  json += F(",\"fallback_slot\":\"");
  json += fallbackSlot();
  json += F("\",\"fallback_build\":\"");
  json += candidate;
  json += F("\"}");
  return json;
}
