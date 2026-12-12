#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <sTune.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "plain_pi.h"
#include "run_state.h"
#include "safety_monitor.h"
#include "session_metrics.h"
#include "sn8_link.h"

constexpr size_t kProfileCount = 8;
constexpr size_t kHistorySamples = 720;
constexpr size_t kSessionSummaryCount = 12;
constexpr size_t kSafetyEventCount = 32;
constexpr size_t kCustomLedFrameCount = 12;
constexpr char kFirmwareVersion[] = "1.2.0";
constexpr uint16_t kControllerSettingsSchema = 6;

enum class ControllerMode : uint8_t { Standby, Drying, KeepDry, Delayed, Autotune, Fault, Paused };

struct FilamentProfile {
  char name[16];
  uint8_t targetC;
  uint8_t durationHours;
  uint8_t ledMode;
  uint8_t smartDryEnabled;
  uint8_t smartDryMinimumHours;
  uint8_t smartDryStableMinutes;
  uint8_t keepDryAfterCompletion;
  uint8_t fanCooldownMode;
  uint8_t fanCooldownMinutes;
  uint8_t fanCooldownTemperatureC;
  uint8_t fanCooldownMaxMinutes;
};

struct HistorySample {
  uint32_t elapsedSeconds;
  int16_t temperatureTenthsC;
  uint16_t rawTemperatureAdc;
  uint16_t rawHumidityAdc;
  uint16_t absoluteHumidityHundredths;
  int16_t dewPointTenthsC;
  int16_t moistureTrendHundredthsPerHour;
  uint8_t humidityRh;
  uint8_t heaterDuty;
  uint8_t dryingState;
  uint8_t flags;
};

struct SessionSummary {
  uint32_t startedEpoch;
  uint32_t durationSeconds;
  int16_t startTemperatureTenthsC;
  int16_t endTemperatureTenthsC;
  uint8_t startHumidityRh;
  uint8_t endHumidityRh;
  uint8_t targetC;
  uint8_t result;
};

static_assert(sizeof(SessionSummary) == 16, "Keep legacy NVS history readable");

struct SessionInsights {
  SessionSummary summary{};
  session_metrics::Result metrics{};
  char profileName[16]{};
};

struct StoredSessionInsights {
  uint32_t magic;
  uint16_t version;
  uint16_t count;
  SessionInsights entries[kSessionSummaryCount];
  uint32_t checksum;
};

struct SafetyEvent {
  uint32_t sequence;
  uint32_t epoch;
  uint32_t uptimeSeconds;
  int16_t temperatureTenthsC;
  uint8_t targetC;
  uint8_t heaterDuty;
  uint8_t mode;
  uint8_t warning;
  uint8_t sn8Fault;
  uint8_t reserved;
};

struct PidSettings {
  float kp;
  float ki;
  float kd;
};

struct ControllerSettings {
  uint32_t magic;
  uint16_t version;
  uint8_t activeProfile;
  uint8_t fahrenheit;
  uint8_t keepDryEnabled;
  uint8_t keepDryRh;
  uint8_t keepDryTemperatureC;
  uint8_t keepDryHysteresisRh;
  uint8_t fanCooldownMode;
  uint8_t fanCooldownMinutes;
  uint8_t fanCooldownTemperatureC;
  uint8_t fanCooldownMaxMinutes;
  uint32_t scheduledStartEpoch;
  PidSettings pid;
  FilamentProfile profiles[kProfileCount];
  uint32_t checksum;
};

class DryerController {
 public:
  using TextChunkSink = bool (*)(void *context, const String &chunk);
  DryerController();
  void begin();
  // Called only by the network loop; storage I/O runs outside runtimeMutex.
  void processPersistence(SemaphoreHandle_t runtimeMutex);
  void onTelemetry(const Sn8Telemetry &telemetry);
  void tick(uint32_t nowMs, uint32_t epochSeconds);
  bool start(bool waitForTarget = false);
  bool hasRecovery() const { return recovery_.valid; }
  bool pauseDrying();
  bool resumeDrying();
  bool recoverDrying();
  bool discardRecovery();
  void checkpoint(SemaphoreHandle_t mutex);
  bool extendTimer(unsigned minutes);
  void stop(uint8_t result = 1);
  bool startAutotune(uint8_t targetC);
  void abortAutotune();
  bool acceptAutotuneProposal();
  bool rejectAutotuneProposal();
  bool clearFaultRequested();
  void clearFaultRequestHandled() { clearFaultRequested_ = false; }
  bool takeBeepRequest(uint8_t &pulses);

  bool setActiveProfile(uint8_t index);
  bool updateProfile(uint8_t index, const String &name, uint8_t targetC,
                     uint8_t durationHours, uint8_t ledMode);
  bool updateProfileBehavior(uint8_t index, bool smartDryEnabled,
                             uint8_t minimumHours, uint8_t stableMinutes,
                             bool keepDryAfterCompletion, uint8_t cooldownMode,
                             uint8_t cooldownMinutes, uint8_t cooldownTemperatureC,
                             uint8_t cooldownMaxMinutes);
  bool setTarget(uint8_t targetC);
  bool setDuration(uint8_t hours);
  bool setLedMode(uint8_t mode);
  bool previewLedMode(uint8_t mode);
  bool setCustomLedAnimation(const uint16_t *frames, uint8_t frameCount,
                             uint16_t frameDurationMs);
  bool previewCustomLedAnimation(const uint16_t *frames, uint8_t frameCount,
                                 uint16_t frameDurationMs);
  bool setSchedule(uint32_t epochSeconds, int profile = -1);
  void setKeepDry(bool enabled, uint8_t rh, uint8_t temperatureC);
  void setKeepDryLimits(uint8_t rh, uint8_t temperatureC);
  bool setSmartDry(bool enabled, uint8_t minimumHours, uint8_t stableMinutes);
  bool setFanCooldown(uint8_t mode, uint8_t minutes, uint8_t temperatureC,
                      uint8_t maxMinutes);
  bool setPid(float kp, float ki, float kd);
  bool setCalibration(float temperatureOffsetC, float humidityOffsetRh);

  Sn8Outputs outputs() const;
  Sn8UiModel uiModel() const;
  String statusJson(const Sn8Telemetry &telemetry, int32_t wifiRssi,
                    uint32_t espUptimeSeconds, const char *resetReason) const;
  String configJson(const String &apiToken) const;
  String historyJson() const;
  bool streamHistoryJson(TextChunkSink sink, void *context) const;
  String safetyEventsJson() const;
  String latestSampleJson() const;
  bool storedSessionJson(uint32_t id, String &json, const StoredSessionInsights *snapshot = nullptr) const;
  bool streamStoredSessionJson(uint32_t id, TextChunkSink sink, void *context,
                               const StoredSessionInsights *snapshot = nullptr) const;
  StoredSessionInsights sessionInsightsSnapshot() const { return sessionInsights_; }
  bool sessionCsv(uint32_t id, String &csv) const;
  bool streamSessionCsv(uint32_t id, TextChunkSink sink, void *context) const;
  size_t sampleCount() const { return sampleCount_; }

  const ControllerSettings &settings() const { return settings_; }
  ControllerMode mode() const { return mode_; }
  int16_t temperatureTenthsC() const { return temperatureTenthsC_; }
  int16_t displayedTemperatureTenthsC() const { return displayedTemperatureTenthsC_; }
  uint8_t humidityRh() const { return humidityRh_; }
  float absoluteHumidityGm3() const;
  float dewPointC() const;
  bool moistureTrendGm3PerHour(float &trend) const;
  const char *dryingState() const;
  uint8_t heaterDuty() const { return heaterDuty_; }
  uint8_t targetC() const { return targetC_; }
  uint32_t remainingSeconds() const { return remainingSeconds_; }
  uint32_t sessionStartedEpoch() const { return sessionStartedEpoch_; }
  uint32_t completionSequence() const { return completionSequence_; }
  uint16_t safetyActiveMask() const { return safetyMonitor_.activeMask(); }
  uint32_t safetyEventSequence() const { return safetyEventSequence_; }
  const char *completionReason() const { return completionReasonName(completionReason_); }
  bool running() const { return mode_ == ControllerMode::Paused || mode_ == ControllerMode::Drying || mode_ == ControllerMode::KeepDry || mode_ == ControllerMode::Autotune; }

  static int16_t temperatureFromRaw(uint16_t raw);
  static uint8_t humidityFromRaw(uint16_t raw, int16_t temperatureTenthsC);

 private:
  runs::Timeline timeline_{};
  runs::Record lifetime_{};
  runs::Checkpoint recovery_{};
  uint32_t activeSeconds_ = 0, lastCheckpointMs_ = 0, retryAt_ = 0;
  uint32_t revision_ = 0, writtenRevision_ = 0;
  bool reached_ = false, runtimeChanged_ = false, checkpointError_ = false;
  void mark(runs::Event kind, int value = 0);
  void appendRunStatus(String &j) const;
  struct AutotuneState {
    bool active = false;
    bool proposalAvailable = false;
    uint8_t targetC = 0;
    uint8_t stepDuty = 0;
    uint32_t startedMs = 0;
    uint8_t result = 0;
    int16_t startingTemperatureTenths = 0;
    float processGain = 0;
    float deadTimeSeconds = 0;
    float tauSeconds = 0;
    float lambdaSeconds = 0;
    float proposedKp = 0;
    float proposedKi = 0;
    float proposedKd = 0;
  };

  void loadSettings();
  void saveSettings();
  void loadHistory();
  void loadSafetyEvents();
  void saveSafetyEvents();
  void updateSafety(uint32_t nowMs, uint32_t epochSeconds);
  void logSafetyEvent(SafetyWarning warning, uint32_t nowMs, uint32_t epochSeconds);
  void applyProfile();
  void processButtons(uint32_t nowMs);
  void handleButton(uint8_t button, uint32_t nowMs);
  void updatePid();
  void updateAutotune(uint32_t nowMs);
  void loadCustomLedAnimation();
  void saveCustomLedAnimation();
  void resetPid();
  void updateDisplayedTemperature(uint32_t nowMs);
  void updateLed(uint32_t nowMs);
  void beginFanCooldown(uint32_t nowMs);
  bool fanCooldownActive(uint32_t nowMs) const;
  bool canStartHeating() const;
  bool canStartAutotune() const;
  bool beginSession();
  void finishSession(uint8_t result);
  void updateSessionMetrics(uint32_t nowMs);
  const SessionInsights *findSessionInsights(const SessionSummary &summary, const StoredSessionInsights *snapshot = nullptr) const;
  static void appendSessionMetricsJson(String &json, const session_metrics::Result *metrics,
                                       const SessionSummary *legacy = nullptr);
  void completeDrying(uint8_t result, uint8_t reason, uint32_t epochSeconds);
  void updateSmartDry(uint32_t nowMs, uint32_t epochSeconds);
  void recordCompletion(uint8_t reason, uint32_t epochSeconds);
  static const char *completionReasonName(uint8_t reason);
  void recordSample(uint32_t nowMs);
  bool temperatureSettled(size_t *firstStable = nullptr) const;
  uint8_t dryingStateCode() const;
  static const char *dryingStateName(uint8_t code);
  static void appendSampleJson(String &json, const HistorySample &sample);
  static void appendSampleCsv(String &csv, const HistorySample &sample);
  void persistSession(const SessionSummary &summary);
  static uint32_t settingsChecksum(const ControllerSettings &settings);
  static const char *modeName(ControllerMode mode);

  Preferences preferences_;
  ControllerSettings settings_{};
  ControllerMode mode_ = ControllerMode::Standby;
  Sn8Telemetry telemetry_{};
  bool telemetryInitialized_ = false;
  uint8_t lastButtonCounts_[4] = {0, 0, 0, 0};
  uint8_t pendingBeepPulses_ = 0;
  bool clearFaultRequested_ = false;
  bool startTapPending_ = false;
  uint32_t startTapDeadlineMs_ = 0;
  uint32_t lastTickMs_ = 0;
  uint32_t lastSecondMs_ = 0;
  uint32_t lastPidMs_ = 0;
  uint32_t lastSampleMs_ = 0;
  int sessionSaveSlot_ = -1;
  uint32_t sessionStartedMs_ = 0;
  uint32_t sessionStartedEpoch_ = 0;
  uint32_t remainingSeconds_ = 0;
  uint32_t uiActivityMs_ = 0;
  uint32_t fanCooldownUntilMs_ = 0;
  uint32_t fanCooldownMaxUntilMs_ = 0;
  uint8_t selectedField_ = 5;
  uint8_t targetC_ = 50;
  uint8_t durationHours_ = 6;
  uint8_t ledMode_ = 1;
  uint8_t previewLedMode_ = 0;
  uint8_t heaterDuty_ = 0;
  uint16_t ledWord_ = 0xFFFF;
  uint32_t ledPreviewUntilMs_ = 0;
  uint16_t customLedFrames_[kCustomLedFrameCount]{};
  uint8_t customLedFrameCount_ = 0;
  uint16_t customLedFrameDurationMs_ = 250;
  uint16_t previewCustomLedFrames_[kCustomLedFrameCount]{};
  uint8_t previewCustomLedFrameCount_ = 0;
  uint16_t previewCustomLedFrameDurationMs_ = 250;
  bool previewCustomLedActive_ = false;
  int16_t temperatureTenthsC_ = 200;
  int16_t displayedTemperatureTenthsC_ = 200;
  int16_t pendingDisplayedTemperatureTenthsC_ = 200;
  uint32_t displayedTemperatureCandidateSinceMs_ = 0;
  uint8_t displayedHumidityRh_ = 0;
  int16_t humidityFilteredTenths_ = 0;
  int16_t temperatureCalibrationTenths_ = 0;
  int16_t humidityCalibrationTenths_ = 0;
  uint32_t lastSensorFilterMs_ = 0;
  uint8_t humidityRh_ = 0;
  float pidInputC_ = 20.0f;
  float pidOutput_ = 0.0f; // Heater step output used by sTune.
  uint8_t pidRequestedDuty_ = 0;
  PlainPi temperaturePi_;
  sTune pidTuner_;
  bool keepDryHeating_ = false;
  uint32_t smartDryStableSinceMs_ = 0;
  uint8_t completionReason_ = 0;
  uint32_t completionEpoch_ = 0;
  uint32_t completionSequence_ = 0;
  AutotuneState autotune_{};
  // Keep the entire 15-minute Smart Dry window at the original 10 s cadence.
  HistorySample recent_[96]{};
  size_t recentCount_ = 0;
  uint32_t traceStride_ = 1, traceIndex_ = 0;
  bool waitingForTarget_ = false;
  HistorySample samples_[kHistorySamples]{};
  size_t sampleCount_ = 0;
  session_metrics::Accumulator sessionMetrics_{};
  StoredSessionInsights sessionInsights_{};
  char sessionProfileName_[16]{};
  uint32_t sessionDurationSeconds_ = 0;
  uint8_t sessionTargetC_ = 0;
  SessionSummary summaries_[kSessionSummaryCount]{};
  size_t summaryCount_ = 0;
  bool sessionStorageReady_ = false;
  uint32_t sessionSequence_ = 0;
  SafetyMonitor safetyMonitor_{};
  SafetyEvent safetyEvents_[kSafetyEventCount]{};
  size_t safetyEventCount_ = 0;
  uint32_t safetyEventSequence_ = 0;
};
