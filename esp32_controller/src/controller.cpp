#include "session_tools.h"
#include "controller.h"

#include <cmath>
#include <cctype>
#include <cstddef>
#include <cstring>
#include <LittleFS.h>

#include "drying_metrics.h"
#include "led_patterns.h"
#include "pid_autotune_math.h"
#include "session_save_queue.h"

namespace
{
  constexpr uint32_t kSettingsMagic = 0x53324333;
  constexpr uint16_t kSettingsVersion = kControllerSettingsSchema;
  constexpr uint32_t kBacklightTimeoutMs = 45000;
  constexpr uint32_t kSelectionTimeoutMs = 12000;
  constexpr uint32_t kAutotuneTestSeconds = 45UL * 60UL;
  constexpr uint32_t kAutotuneSettleSeconds = 5UL * 60UL;
  constexpr uint16_t kAutotuneSamples = 360;
  constexpr uint32_t kAutotuneTimeoutMs = 55UL * 60UL * 1000UL;
  constexpr uint8_t kAutotuneMaximumStartC = 35;
  constexpr uint8_t kAutotuneMinimumDeltaC = 15;
  constexpr float kAutotuneInputSpanC = 60.0f;
  constexpr float kAutotuneOutputSpan = 255.0f;
  constexpr int16_t kDisplayTemperatureHysteresisTenths = 11;
  constexpr uint32_t kDisplayTemperatureDwellMs = 5000;
  constexpr float kMaximumKp = 100.0f;
  constexpr float kMaximumKi = 5.0f;
  constexpr float kMaximumKd = 60.0f;
  constexpr uint8_t kFieldUnits = 0;
  constexpr uint8_t kFieldTarget = 1;
  constexpr uint8_t kFieldDuration = 2;
  constexpr uint8_t kFieldMaterial = 3;
  constexpr uint8_t kFieldLed = 4;
  constexpr uint8_t kFieldNone = 5;
  constexpr uint32_t kSessionInsightsMagic = 0x53324931;
  constexpr uint32_t kStoredSessionMagic = 0x53325348;
  constexpr uint16_t kStoredSessionVersion = 1;
  constexpr uint8_t kStoredSessionSlots = 5;
  constexpr uint8_t kHistoryFlagTrendReady = 0x01;
  constexpr uint8_t kHistoryFlagReadingValid = 0x02;
  constexpr uint32_t kSafetyEventsMagic = 0x53325345;
  constexpr uint16_t kSafetyEventsVersion = 1;
  constexpr uint32_t kCustomLedMagic = 0x53324C44;
  constexpr uint16_t kCustomLedVersion = 1;

  struct StoredSessionHeader
  {
    uint32_t magic;
    uint16_t version;
    uint16_t sampleSize;
    uint32_t sequence;
    uint32_t startedEpoch;
    uint32_t durationSeconds;
    int16_t startTemperatureTenthsC;
    int16_t endTemperatureTenthsC;
    uint8_t startHumidityRh;
    uint8_t endHumidityRh;
    uint8_t targetC;
    uint8_t result;
    uint8_t profileIndex;
    uint8_t reserved;
    uint16_t sampleCount;
    uint32_t samplesChecksum;
    char profileName[16];
    uint32_t headerChecksum;
  };

  struct SessionSaveJob {
    runs::Timeline timeline{};
    StoredSessionHeader header{};
    HistorySample samples[kHistorySamples]{};
    StoredSessionInsights insights{};
    SessionSummary summaries[kSessionSummaryCount]{};
    size_t summaryCount = 0;
    bool hasTrace = false;
    bool traceStored = false;
  };
  session_save::Queue<SessionSaveJob, 2> sessionSaves;
  bool completionDirty = false;
  uint32_t persistenceRetryAfterMs = 0;
  uint32_t sessionSavesCompleted = 0;
  uint32_t sessionSaveFailures = 0;
  uint32_t lastSessionSaveMs = 0;

  StoredSessionHeader storedSessionHeaders[kStoredSessionSlots]{};
  bool storedSessionHeaderValid[kStoredSessionSlots]{};

  struct StoredSafetyEvents
  {
    uint32_t magic;
    uint16_t version;
    uint16_t count;
    uint32_t sequence;
    SafetyEvent events[kSafetyEventCount];
    uint32_t checksum;
  };

  struct StoredCustomLedAnimation
  {
    uint32_t magic;
    uint16_t version;
    uint8_t frameCount;
    uint8_t reserved;
    uint16_t frameDurationMs;
    uint16_t frames[kCustomLedFrameCount];
    uint32_t checksum;
  };

  constexpr uint16_t kTemperatureThresholds[61] = {
      3532, 3509, 3486, 3463, 3438, 3413, 3387, 3361, 3334, 3307, 3279, 3250, 3221, 3191, 3161,
      3130, 3099, 3068, 3036, 3003, 2970, 2937, 2904, 2870, 2835, 2801, 2766, 2731, 2695, 2659,
      2623, 2587, 2551, 2515, 2478, 2441, 2405, 2368, 2331, 2294, 2258, 2221, 2184, 2148, 2111,
      2075, 2039, 2003, 1967, 1932, 1896, 1861, 1826, 1792, 1757, 1723, 1690, 1656, 1623, 1591, 1558};
  constexpr uint16_t kHumidityThresholds[76] = {
      196, 218, 243, 270, 300, 332, 368, 408, 451, 498, 550, 606, 666, 731, 802, 877, 957, 1042, 1131,
      1226, 1326, 1427, 1534, 1645, 1758, 1853, 1950, 2048, 2141, 2238, 2334, 2429, 2522, 2612, 2702,
      2773, 2844, 2913, 2979, 3043, 3103, 3163, 3218, 3272, 3322, 3374, 3425, 3471, 3513, 3556, 3593,
      3628, 3664, 3693, 3724, 3747, 3768, 3788, 3807, 3826, 3842, 3858, 3873, 3888, 3901, 3912, 3923,
      3932, 3942, 3951, 3959, 3967, 3974, 3982, 3988, 3995};
  void copyName(char *destination, const char *source)
  {
    strncpy(destination, source, 15);
    destination[15] = '\0';
  }

  struct FilamentProfileV5
  {
    char name[16];
    uint8_t targetC;
    uint8_t durationHours;
    uint8_t ledMode;
    uint8_t reserved;
  };

  struct ControllerSettingsV5
  {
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
    FilamentProfileV5 profiles[kProfileCount];
    uint32_t checksum;
  };

  struct ControllerSettingsV2
  {
    uint32_t magic;
    uint16_t version;
    uint8_t activeProfile;
    uint8_t fahrenheit;
    uint8_t keepDryEnabled;
    uint8_t keepDryRh;
    uint8_t keepDryTemperatureC;
    uint8_t keepDryHysteresisRh;
    uint32_t scheduledStartEpoch;
    PidSettings pid;
    FilamentProfileV5 profiles[kProfileCount];
    uint32_t checksum;
  };

  uint32_t checksumBytes(const uint8_t *bytes, size_t length)
  {
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < length; ++i)
    {
      hash ^= bytes[i];
      hash *= 16777619u;
    }
    return hash;
  }

  String storedSessionPath(uint8_t slot)
  {
    return String(F("/session-")) + slot + F(".bin");
  }

  bool readStoredHeader(uint8_t slot, StoredSessionHeader &header)
  {
    File file = LittleFS.open(storedSessionPath(slot), FILE_READ);
    if (!file || file.read(reinterpret_cast<uint8_t *>(&header), sizeof(header)) != sizeof(header))
      return false;
    return header.magic == kStoredSessionMagic &&
           header.version == kStoredSessionVersion &&
           header.sequence != 0 &&
           (header.sequence - 1) % kStoredSessionSlots == slot &&
           header.sampleSize == sizeof(HistorySample) &&
           header.sampleCount <= kHistorySamples &&
           header.profileName[15] == '\0' &&
           header.headerChecksum == checksumBytes(
               reinterpret_cast<const uint8_t *>(&header),
               offsetof(StoredSessionHeader, headerChecksum)) &&
           file.size() == sizeof(header) + header.sampleCount * sizeof(HistorySample);
  }

  bool findStoredSession(uint32_t sequence, StoredSessionHeader &header, uint8_t &slot)
  {
    if (!sequence)
      return false;
    for (uint8_t candidate = 0; candidate < kStoredSessionSlots; ++candidate)
    {
      if (storedSessionHeaderValid[candidate] &&
          storedSessionHeaders[candidate].sequence == sequence)
      {
        header = storedSessionHeaders[candidate];
        slot = candidate;
        return true;
      }
    }
    return false;
  }

  uint32_t refreshStoredSessionHeaders(uint32_t sequence)
  {
    for (uint8_t slot = 0; slot < kStoredSessionSlots; ++slot)
    {
      storedSessionHeaderValid[slot] = readStoredHeader(slot, storedSessionHeaders[slot]);
      if (storedSessionHeaderValid[slot])
      {
        // A trace rename can survive a reboot before NVS records its ID.
        const uint32_t storedSequence = storedSessionHeaders[slot].sequence;
        if (!sequence || static_cast<int32_t>(storedSequence - sequence) > 0)
          sequence = storedSequence;
      }
    }
    return sequence;
  }
}

DryerController::DryerController()
    : pidTuner_(&pidInputC_, &pidOutput_, sTune::NoOvershoot_PI,
                sTune::directIP, sTune::printOFF)
{
}

uint32_t DryerController::settingsChecksum(const ControllerSettings &settings)
{
  const auto *bytes = reinterpret_cast<const uint8_t *>(&settings);
  uint32_t hash = 2166136261u;
  for (size_t i = 0; i < offsetof(ControllerSettings, checksum); ++i)
  {
    hash ^= bytes[i];
    hash *= 16777619u;
  }
  return hash;
}

void DryerController::loadSettings()
{
  const size_t read = preferences_.getBytes("settings", &settings_, sizeof(settings_));
  if (read == sizeof(settings_) && settings_.magic == kSettingsMagic &&
      settings_.version == kSettingsVersion &&
      settings_.checksum == settingsChecksum(settings_))
  {
    if (settings_.pid.kp <= kMaximumKp && settings_.pid.ki <= kMaximumKi &&
        settings_.pid.kd <= kMaximumKd)
    {
      // This slow thermal plant intentionally uses PI control. Derivative
      // action mostly amplifies the quantized/noisy temperature signal.
      if (settings_.pid.kd != 0.0f)
      {
        settings_.pid.kd = 0.0f;
        saveSettings();
      }
      return;
    }
    settings_.pid = {10.0f, 0.02f, 0.0f};
    saveSettings();
    return;
  }

  ControllerSettingsV5 oldV5{};
  const size_t oldV5Read = preferences_.getBytes("settings", &oldV5, sizeof(oldV5));
  const bool migrateV5 = oldV5Read == sizeof(oldV5) && oldV5.magic == kSettingsMagic &&
                         oldV5.version >= 3 && oldV5.version <= 5 &&
                         oldV5.checksum == checksumBytes(
                             reinterpret_cast<const uint8_t *>(&oldV5),
                             offsetof(ControllerSettingsV5, checksum));

  ControllerSettingsV2 old{};
  const size_t oldRead = preferences_.getBytes("settings", &old, sizeof(old));
  const bool migrateV2 = oldRead == sizeof(old) && old.magic == kSettingsMagic &&
                         old.version == 2 && old.checksum == checksumBytes(reinterpret_cast<const uint8_t *>(&old), offsetof(ControllerSettingsV2, checksum));

  memset(&settings_, 0, sizeof(settings_));
  settings_.magic = kSettingsMagic;
  settings_.version = kSettingsVersion;
  settings_.activeProfile = 0;
  settings_.keepDryEnabled = 0;
  settings_.keepDryRh = 25;
  settings_.keepDryTemperatureC = 45;
  settings_.keepDryHysteresisRh = 3;
  settings_.fanCooldownMode = 0;
  settings_.fanCooldownMinutes = 1;
  settings_.fanCooldownTemperatureC = 40;
  settings_.fanCooldownMaxMinutes = 15;
  settings_.pid = {10.0f, 0.02f, 0.0f};
  const char *names[kProfileCount] = {"PLA", "PETG", "TPU", "ABS", "PA", "PC", "Custom 1", "Custom 2"};
  const uint8_t targets[kProfileCount] = {50, 50, 55, 55, 65, 65, 50, 55};
  for (size_t i = 0; i < kProfileCount; ++i)
  {
    copyName(settings_.profiles[i].name, names[i]);
    settings_.profiles[i].targetC = targets[i];
    settings_.profiles[i].durationHours = 6;
    settings_.profiles[i].ledMode = 1;
    settings_.profiles[i].smartDryEnabled = 0;
    settings_.profiles[i].smartDryMinimumHours = 2;
    settings_.profiles[i].smartDryStableMinutes = 20;
    settings_.profiles[i].keepDryAfterCompletion = 0;
    settings_.profiles[i].fanCooldownMode = settings_.fanCooldownMode;
    settings_.profiles[i].fanCooldownMinutes = settings_.fanCooldownMinutes;
    settings_.profiles[i].fanCooldownTemperatureC = settings_.fanCooldownTemperatureC;
    settings_.profiles[i].fanCooldownMaxMinutes = settings_.fanCooldownMaxMinutes;
  }
  if (migrateV5)
  {
    settings_.activeProfile = min<uint8_t>(oldV5.activeProfile, kProfileCount - 1);
    settings_.fahrenheit = oldV5.fahrenheit;
    settings_.keepDryEnabled = oldV5.keepDryEnabled;
    settings_.keepDryRh = oldV5.keepDryRh;
    settings_.keepDryTemperatureC = oldV5.keepDryTemperatureC;
    settings_.keepDryHysteresisRh = oldV5.keepDryHysteresisRh;
    settings_.fanCooldownMode = oldV5.fanCooldownMode;
    settings_.fanCooldownMinutes = oldV5.fanCooldownMinutes;
    settings_.fanCooldownTemperatureC = oldV5.fanCooldownTemperatureC;
    settings_.fanCooldownMaxMinutes = oldV5.fanCooldownMaxMinutes;
    settings_.scheduledStartEpoch = oldV5.scheduledStartEpoch;
    settings_.pid = oldV5.version == 5 ? oldV5.pid : PidSettings{10.0f, 0.02f, 0.0f};
    for (size_t i = 0; i < kProfileCount; ++i)
    {
      copyName(settings_.profiles[i].name, oldV5.profiles[i].name);
      settings_.profiles[i].targetC = oldV5.profiles[i].targetC;
      settings_.profiles[i].durationHours = oldV5.profiles[i].durationHours;
      settings_.profiles[i].ledMode = oldV5.profiles[i].ledMode;
      settings_.profiles[i].keepDryAfterCompletion = oldV5.keepDryEnabled;
      settings_.profiles[i].fanCooldownMode = oldV5.fanCooldownMode;
      settings_.profiles[i].fanCooldownMinutes = oldV5.fanCooldownMinutes;
      settings_.profiles[i].fanCooldownTemperatureC = oldV5.fanCooldownTemperatureC;
      settings_.profiles[i].fanCooldownMaxMinutes = oldV5.fanCooldownMaxMinutes;
    }
  }
  else if (migrateV2)
  {
    settings_.activeProfile = min<uint8_t>(old.activeProfile, kProfileCount - 1);
    settings_.fahrenheit = old.fahrenheit;
    settings_.keepDryEnabled = old.keepDryEnabled;
    settings_.keepDryRh = old.keepDryRh;
    settings_.keepDryTemperatureC = old.keepDryTemperatureC;
    settings_.keepDryHysteresisRh = old.keepDryHysteresisRh;
    settings_.scheduledStartEpoch = old.scheduledStartEpoch;
    for (size_t i = 0; i < kProfileCount; ++i)
    {
      copyName(settings_.profiles[i].name, old.profiles[i].name);
      settings_.profiles[i].targetC = old.profiles[i].targetC;
      settings_.profiles[i].durationHours = old.profiles[i].durationHours;
      settings_.profiles[i].ledMode = old.profiles[i].ledMode;
      settings_.profiles[i].keepDryAfterCompletion = old.keepDryEnabled;
    }
    // Do not carry pre-QuickPID gains into the new controller.
  }
  saveSettings();
}

void DryerController::saveSettings()
{
  settings_.checksum = settingsChecksum(settings_);
  preferences_.putBytes("settings", &settings_, sizeof(settings_));
}

void DryerController::loadHistory()
{
  const size_t read = preferences_.getBytes("summaries", summaries_, sizeof(summaries_));
  summaryCount_ = read / sizeof(SessionSummary);
  if (summaryCount_ > kSessionSummaryCount)
    summaryCount_ = 0;
  if (preferences_.getBytesLength("insights-v1") == sizeof(sessionInsights_))
    preferences_.getBytes("insights-v1", &sessionInsights_, sizeof(sessionInsights_));
  if (sessionInsights_.magic != kSessionInsightsMagic || sessionInsights_.version != 1 ||
      sessionInsights_.count > kSessionSummaryCount ||
      sessionInsights_.checksum != checksumBytes(reinterpret_cast<const uint8_t *>(&sessionInsights_),
                                                 offsetof(StoredSessionInsights, checksum)))
    sessionInsights_ = {};
}

void DryerController::loadSafetyEvents()
{
  StoredSafetyEvents stored{};
  const size_t read = preferences_.getBytes("safety-events", &stored, sizeof(stored));
  const bool valid = read == sizeof(stored) &&
                     stored.magic == kSafetyEventsMagic &&
                     stored.version == kSafetyEventsVersion &&
                     stored.count <= kSafetyEventCount &&
                     stored.checksum == checksumBytes(
                         reinterpret_cast<const uint8_t *>(&stored),
                         offsetof(StoredSafetyEvents, checksum));
  if (!valid)
  {
    safetyEventCount_ = 0;
    safetyEventSequence_ = 0;
    return;
  }
  safetyEventCount_ = stored.count;
  safetyEventSequence_ = stored.sequence;
  memcpy(safetyEvents_, stored.events, sizeof(safetyEvents_));
}

void DryerController::saveSafetyEvents()
{
  StoredSafetyEvents stored{};
  stored.magic = kSafetyEventsMagic;
  stored.version = kSafetyEventsVersion;
  stored.count = safetyEventCount_;
  stored.sequence = safetyEventSequence_;
  memcpy(stored.events, safetyEvents_, sizeof(safetyEvents_));
  stored.checksum = checksumBytes(
      reinterpret_cast<const uint8_t *>(&stored),
      offsetof(StoredSafetyEvents, checksum));
  preferences_.putBytes("safety-events", &stored, sizeof(stored));
}

void DryerController::loadCustomLedAnimation()
{
  StoredCustomLedAnimation stored{};
  const size_t read = preferences_.getBytes("led-custom", &stored, sizeof(stored));
  const bool valid = read == sizeof(stored) && stored.magic == kCustomLedMagic &&
                     stored.version == kCustomLedVersion && stored.frameCount > 0 &&
                     stored.frameCount <= kCustomLedFrameCount &&
                     stored.frameDurationMs >= 50 && stored.frameDurationMs <= 2000 &&
                     stored.checksum == checksumBytes(
                         reinterpret_cast<const uint8_t *>(&stored),
                         offsetof(StoredCustomLedAnimation, checksum));
  if (valid)
  {
    customLedFrameCount_ = stored.frameCount;
    customLedFrameDurationMs_ = stored.frameDurationMs;
    memcpy(customLedFrames_, stored.frames, sizeof(customLedFrames_));
    return;
  }

  // A simple four-position orbit gives the editor a useful, harmless default.
  customLedFrameCount_ = 4;
  customLedFrameDurationMs_ = 250;
  customLedFrames_[0] = 0x0001;
  customLedFrames_[1] = 0x0010;
  customLedFrames_[2] = 0x0100;
  customLedFrames_[3] = 0x1000;
  saveCustomLedAnimation();
}

void DryerController::saveCustomLedAnimation()
{
  StoredCustomLedAnimation stored{};
  stored.magic = kCustomLedMagic;
  stored.version = kCustomLedVersion;
  stored.frameCount = customLedFrameCount_;
  stored.frameDurationMs = customLedFrameDurationMs_;
  memcpy(stored.frames, customLedFrames_, sizeof(customLedFrames_));
  stored.checksum = checksumBytes(
      reinterpret_cast<const uint8_t *>(&stored),
      offsetof(StoredCustomLedAnimation, checksum));
  preferences_.putBytes("led-custom", &stored, sizeof(stored));
}

static void appendEvents(String &j, const runs::Timeline &line)
{
  j += F(",\"events\":[");
  for (unsigned i=0; i<line.count && i<32; ++i) {
    const auto &m = line.points[i];
    if (i) j += ',';
    j += '['; j += m.second; j += ','; j += static_cast<unsigned>(m.event);
    j += ','; j += m.value; j += ']';
  }
  j += ']';
}

void DryerController::begin()
{
  preferences_.begin("sunlu-control", false);
  loadSettings();
  loadHistory();
  if (preferences_.getBytesLength("runtime-v1") == sizeof(lifetime_)) {
    runs::Record saved{};
    if (preferences_.getBytes("runtime-v1", &saved, sizeof(saved)) == sizeof(saved) &&
        saved.checksum == checksumBytes(reinterpret_cast<const uint8_t *>(&saved), offsetof(runs::Record, checksum))) {
      lifetime_ = saved;
      if (saved.run.usable() && !settings_.scheduledStartEpoch) recovery_ = saved.run;
    }
  }
  loadSafetyEvents();
  loadCustomLedAnimation();
  completionReason_ = preferences_.getUChar("complete-reason", 0);
  completionEpoch_ = preferences_.getUInt("complete-epoch", 0);
  completionSequence_ = preferences_.getUInt("complete-seq", 0);
  temperatureCalibrationTenths_ = constrain(
      preferences_.getShort("cal-temp", 0), static_cast<int16_t>(-50), static_cast<int16_t>(50));
  humidityCalibrationTenths_ = constrain(
      preferences_.getShort("cal-rh", 0), static_cast<int16_t>(-200), static_cast<int16_t>(200));
  sessionSequence_ = preferences_.getUInt("session-seq", 0);
  sessionStorageReady_ = LittleFS.begin(true);
  if (sessionStorageReady_)
    sessionSequence_ = refreshStoredSessionHeaders(sessionSequence_);
  applyProfile();
  resetPid();
  lastTickMs_ = lastSecondMs_ = lastPidMs_ = lastSampleMs_ = millis();
  uiActivityMs_ = millis();
}

void DryerController::logSafetyEvent(SafetyWarning warning, uint32_t nowMs,
                                     uint32_t epochSeconds)
{
  if (safetyEventCount_ < kSafetyEventCount)
    ++safetyEventCount_;
  for (size_t i = safetyEventCount_ - 1; i > 0; --i)
    safetyEvents_[i] = safetyEvents_[i - 1];
  if (running()) mark(runs::Warning, static_cast<int>(warning));
  SafetyEvent &event = safetyEvents_[0];
  event = {};
  if (++safetyEventSequence_ == 0)
    safetyEventSequence_ = 1;
  event.sequence = safetyEventSequence_;
  event.epoch = epochSeconds;
  event.uptimeSeconds = nowMs / 1000UL;
  event.temperatureTenthsC = temperatureTenthsC_;
  event.targetC = mode_ == ControllerMode::KeepDry
                      ? settings_.keepDryTemperatureC
                      : targetC_;
  event.heaterDuty = heaterDuty_;
  event.mode = static_cast<uint8_t>(mode_);
  event.warning = static_cast<uint8_t>(warning);
  event.sn8Fault = telemetry_.faultCode;
  saveSafetyEvents();
}

void DryerController::updateSafety(uint32_t nowMs, uint32_t epochSeconds)
{
  SafetyMonitorInput input{};
  input.nowMs = nowMs;
  input.temperatureTenthsC = temperatureTenthsC_;
  input.rawTemperatureAdc = telemetry_.rawTemperatureAdc;
  input.targetC = mode_ == ControllerMode::KeepDry
                      ? settings_.keepDryTemperatureC
                      : targetC_;
  input.heaterDuty = heaterDuty_;
  input.normalDrying = mode_ == ControllerMode::Drying;
  input.heaterOffMonitoring = mode_ == ControllerMode::Paused || mode_ == ControllerMode::Standby ||
                              mode_ == ControllerMode::Delayed;
  input.telemetryOnline = telemetryInitialized_ && telemetry_.online &&
                          nowMs - telemetry_.receivedAtMs < 2500;
  input.sn8Fault = telemetry_.faultCode
                       ? telemetry_.faultCode
                       : (telemetry_.flags & 0x02) ? 255 : 0;
  const SafetyMonitorUpdate update = safetyMonitor_.update(input);
  for (uint8_t warning = 0;
       warning < static_cast<uint8_t>(SafetyWarning::Count); ++warning)
  {
    const SafetyWarning code = static_cast<SafetyWarning>(warning);
    if (update.newEventsMask & safetyWarningMask(code))
      logSafetyEvent(code, nowMs, epochSeconds);
  }
}

void DryerController::resetPid()
{
  temperaturePi_.reset();
  pidOutput_ = 0.0f;
  pidRequestedDuty_ = 0;
  heaterDuty_ = 0;
}

void DryerController::applyProfile()
{
  if (settings_.activeProfile >= kProfileCount)
    settings_.activeProfile = 0;
  const FilamentProfile &profile = settings_.profiles[settings_.activeProfile];
  targetC_ = constrain(profile.targetC, 35, 70);
  durationHours_ = constrain(profile.durationHours, 0, 99);
  ledMode_ = profile.ledMode <= led_patterns::kMaximumMode
                 ? profile.ledMode
                 : led_patterns::kBounce;
  settings_.keepDryEnabled = profile.keepDryAfterCompletion;
  settings_.fanCooldownMode = constrain(profile.fanCooldownMode, 0, 1);
  settings_.fanCooldownMinutes = constrain(profile.fanCooldownMinutes, 0, 60);
  settings_.fanCooldownTemperatureC = constrain(profile.fanCooldownTemperatureC, 25, 60);
  settings_.fanCooldownMaxMinutes = constrain(profile.fanCooldownMaxMinutes, 1, 60);
}

int16_t DryerController::temperatureFromRaw(uint16_t raw)
{
  if (raw >= kTemperatureThresholds[0])
    return 200;
  if (raw <= kTemperatureThresholds[60])
    return 800;
  for (size_t i = 0; i < 60; ++i)
  {
    const uint16_t high = kTemperatureThresholds[i];
    const uint16_t low = kTemperatureThresholds[i + 1];
    if (raw <= high && raw > low)
    {
      const uint16_t span = high - low;
      const uint16_t into = high - raw;
      return static_cast<int16_t>((20 + i) * 10 + (into * 10 + span / 2) / span);
    }
  }
  return 800;
}

uint8_t DryerController::humidityFromRaw(uint16_t raw, int16_t temperatureTenthsC)
{
  size_t index = 0;
  while (index < 76 && raw > kHumidityThresholds[index])
    ++index;
  if (index >= 76)
    index = 75;
  int value = 30 + static_cast<int>(index);
  const int temperatureC = temperatureTenthsC / 10;
  if (temperatureC < 25)
    value += ((25 - temperatureC) * 4) / 10;
  else
    value -= ((temperatureC - 25) * 4) / 10;
  return static_cast<uint8_t>(constrain(value, 0, 99));
}

float DryerController::absoluteHumidityGm3() const
{
  return drying_metrics::absoluteHumidityGm3(
      temperatureTenthsC_ / 10.0f, humidityFilteredTenths_ / 10.0f);
}

float DryerController::dewPointC() const
{
  return drying_metrics::dewPointC(
      temperatureTenthsC_ / 10.0f, humidityFilteredTenths_ / 10.0f);
}

bool DryerController::moistureTrendGm3PerHour(float &trend) const
{
  trend = 0.0f;
  // Heating changes the air temperature far faster than the RH sensor can
  // equilibrate, so an hourly extrapolation of warm-up samples is meaningless.
  // Use only the current uninterrupted, temperature-settled portion of a
  // normal drying run.
  size_t firstStable = 0;
  if (mode_ != ControllerMode::Drying || !temperatureSettled(&firstStable))
    return false;
  return drying_metrics::moistureTrendGm3PerHour(
      recent_ + firstStable, recentCount_ - firstStable, trend);
}

bool DryerController::temperatureSettled(size_t *firstStable) const
{
  size_t first = 0;
  const bool settled = drying_metrics::settledWindowStart(
      recent_, recentCount_, targetC_ * 10, 8,
      drying_metrics::kMinimumTrendSpanSeconds,
      drying_metrics::kMaximumHistoryGapSeconds,
      kHistoryFlagReadingValid, first);
  if (firstStable)
    *firstStable = first;
  return settled;
}

const char *DryerController::dryingState() const
{
  return dryingStateName(dryingStateCode());
}

uint8_t DryerController::dryingStateCode() const
{
  if (mode_ == ControllerMode::Paused) return 12;
  if (mode_ == ControllerMode::Fault) return 11;
  if (mode_ == ControllerMode::Autotune) return 10;
  if (mode_ == ControllerMode::Delayed) return 2;
  if (mode_ == ControllerMode::KeepDry) return 9;
  if (mode_ == ControllerMode::Standby) return fanCooldownActive(millis()) ? 1 : 0;
  if (temperatureTenthsC_ < targetC_ * 10 - 5) return 3;
  if (!temperatureSettled()) return 4;
  float trend = 0.0f;
  if (!moistureTrendGm3PerHour(trend)) return 5;
  uint8_t previousState = 0;
  if (recentCount_)
  {
    previousState = recent_[recentCount_ - 1].dryingState;
    if (!previousState && recentCount_ > 1)
      previousState = recent_[recentCount_ - 2].dryingState;
  }
  const int8_t previousDirection = previousState == 6 ? 1 : previousState == 7 ? -1 : 0;
  const int8_t direction = drying_metrics::moistureTrendDirection(trend, previousDirection);
  if (direction > 0) return 6;
  if (direction < 0) return 7;
  return 8;
}

const char *DryerController::dryingStateName(uint8_t code)
{
  static const char *const names[] = {
      "idle", "cooling", "scheduled", "heating", "temperature-settling",
      "observing-moisture", "moisture-releasing", "moisture-venting",
      "humidity-stable", "keep-dry", "autotuning", "fault", "paused"};
  return code < sizeof(names) / sizeof(names[0]) ? names[code] : "unknown";
}

void DryerController::updateDisplayedTemperature(uint32_t nowMs)
{
  int16_t candidate = displayedTemperatureTenthsC_;
  if (temperatureTenthsC_ >= displayedTemperatureTenthsC_ + kDisplayTemperatureHysteresisTenths)
    candidate = displayedTemperatureTenthsC_ + 10;
  else if (temperatureTenthsC_ <= displayedTemperatureTenthsC_ - kDisplayTemperatureHysteresisTenths)
    candidate = displayedTemperatureTenthsC_ - 10;

  if (candidate == displayedTemperatureTenthsC_)
  {
    pendingDisplayedTemperatureTenthsC_ = displayedTemperatureTenthsC_;
    displayedTemperatureCandidateSinceMs_ = 0;
    return;
  }
  if (candidate != pendingDisplayedTemperatureTenthsC_)
  {
    pendingDisplayedTemperatureTenthsC_ = candidate;
    displayedTemperatureCandidateSinceMs_ = nowMs;
    return;
  }
  if (displayedTemperatureCandidateSinceMs_ &&
      nowMs - displayedTemperatureCandidateSinceMs_ >= kDisplayTemperatureDwellMs)
  {
    displayedTemperatureTenthsC_ = candidate;
    pendingDisplayedTemperatureTenthsC_ = candidate;
    displayedTemperatureCandidateSinceMs_ = 0;
  }
}

void DryerController::onTelemetry(const Sn8Telemetry &telemetry)
{
  telemetry_ = telemetry;
  const int16_t measuredTemperature = static_cast<int16_t>(constrain(
      temperatureFromRaw(telemetry.rawTemperatureAdc) + temperatureCalibrationTenths_, 0, 900));
  const uint8_t rawHumidity = telemetry.localHumidityRh >= 5
                                       ? telemetry.localHumidityRh
                                       : humidityFromRaw(telemetry.rawHumidityAdc, measuredTemperature);
  const int16_t measuredHumidityTenths = static_cast<int16_t>(constrain(
      rawHumidity * 10 + humidityCalibrationTenths_, 0, 990));
  const uint32_t nowMs = millis();
  if (!telemetryInitialized_)
  {
    temperatureTenthsC_ = measuredTemperature;
    displayedTemperatureTenthsC_ = static_cast<int16_t>(((measuredTemperature + 5) / 10) * 10);
    pendingDisplayedTemperatureTenthsC_ = displayedTemperatureTenthsC_;
    displayedTemperatureCandidateSinceMs_ = 0;
    humidityFilteredTenths_ = measuredHumidityTenths;
    humidityRh_ = displayedHumidityRh_ = static_cast<uint8_t>((measuredHumidityTenths + 5) / 10);
    lastSensorFilterMs_ = nowMs;
    for (size_t i = 0; i < 4; ++i)
      lastButtonCounts_[i] = telemetry.buttonCounts[i];
    telemetryInitialized_ = true;
  }
  else
  {
    if (nowMs - lastSensorFilterMs_ >= 500)
    {
      lastSensorFilterMs_ = nowMs;
      temperatureTenthsC_ = static_cast<int16_t>((temperatureTenthsC_ * 4 + measuredTemperature + 2) / 5);
      humidityFilteredTenths_ = static_cast<int16_t>((humidityFilteredTenths_ * 4 + measuredHumidityTenths + 2) / 5);
      updateDisplayedTemperature(nowMs);
      const uint8_t roundedHumidity = static_cast<uint8_t>(constrain((humidityFilteredTenths_ + 5) / 10, 0, 99));
      if (roundedHumidity >= displayedHumidityRh_ + 2 || roundedHumidity + 2 <= displayedHumidityRh_)
        displayedHumidityRh_ = roundedHumidity;
      humidityRh_ = displayedHumidityRh_;
    }
    processButtons(nowMs);
  }
  if ((telemetry.flags & 0x02) || telemetry.faultCode)
  {
    if (running())
    {
      const bool normalDrying = mode_ == ControllerMode::Drying || mode_ == ControllerMode::Paused;
      finishSession(5);
      if (normalDrying) recordCompletion(4, static_cast<uint32_t>(time(nullptr)));
    }
    mode_ = ControllerMode::Fault;
    heaterDuty_ = 0;
    beginFanCooldown(nowMs);
  }
}

void DryerController::processButtons(uint32_t nowMs)
{
  uint8_t deltas[4] = {};
  for (uint8_t i = 0; i < 4; ++i)
  {
    deltas[i] = static_cast<uint8_t>(telemetry_.buttonCounts[i] - lastButtonCounts_[i]);
    lastButtonCounts_[i] = telemetry_.buttonCounts[i];
    if (deltas[i] > 3)
      deltas[i] = 0; // Counter reset or stale/corrupt frame: resync safely.
  }
  // One physical touch can briefly overlap adjacent electrodes. Treat each telemetry
  // update as one UI event and prioritize the intentional control keys.
  const uint8_t priority[4] = {0, 2, 3, 1};
  for (uint8_t p = 0; p < 4; ++p)
  {
    const uint8_t button = priority[p];
    if (deltas[button])
    {
      handleButton(button, nowMs);
      break;
    }
  }
}

void DryerController::handleButton(uint8_t button, uint32_t nowMs)
{
  if (mode_ == ControllerMode::Fault)
  {
    if (button != 0)
      return;
    uiActivityMs_ = nowMs;
    pendingBeepPulses_ = 1;
    clearFaultRequested_ = true;
    return;
  }
  if (mode_ == ControllerMode::Paused && button != 0) return;
  if (!running() && button != 0)
    return;
  uiActivityMs_ = nowMs;
  pendingBeepPulses_ = 1;
  if (button == 0)
  {
    if (!startTapPending_ || static_cast<int32_t>(startTapDeadlineMs_ - nowMs) <= 0)
    {
      startTapPending_ = true;
      startTapDeadlineMs_ = nowMs + 800;
      return;
    }
    startTapPending_ = false;
    if (running())
      stop();
    else
      start();
    return;
  }
  startTapPending_ = false;
  if (button == 2)
  {
    selectedField_ = selectedField_ == kFieldNone || selectedField_ >= kFieldLed
                         ? kFieldUnits
                         : selectedField_ + 1;
    return;
  }
  const int direction = button == 3 ? 1 : button == 1 ? -1
                                                      : 0;
  if (!direction)
    return;
  if (selectedField_ == kFieldNone)
    selectedField_ = kFieldTarget;
  if (selectedField_ == kFieldUnits)
    settings_.fahrenheit ^= 1;
  else if (selectedField_ == kFieldTarget)
    setTarget(constrain(static_cast<int>(targetC_) + direction, 35, 70));
  else if (selectedField_ == kFieldDuration)
  {
    durationHours_ = constrain(static_cast<int>(durationHours_) + direction, 0, 99);
    remainingSeconds_ = static_cast<uint32_t>(durationHours_) * 3600UL;
  }
  else if (selectedField_ == kFieldMaterial)
  {
    settings_.activeProfile = static_cast<uint8_t>((settings_.activeProfile + kProfileCount + direction) % kProfileCount);
    applyProfile();
    if (mode_ == ControllerMode::Drying) {
      remainingSeconds_ = durationHours_ * 3600UL;
      mark(runs::Target, targetC_);
      smartDryStableSinceMs_ = recentCount_ = 0;
      ++revision_;
    }
  }
  else if (selectedField_ == kFieldLed)
    ledMode_ = static_cast<uint8_t>((ledMode_ + 3 + direction) % 3);
  auto &edited = settings_.profiles[settings_.activeProfile];
  if (selectedField_ == kFieldTarget) edited.targetC = targetC_;
  if (selectedField_ == kFieldDuration) { edited.durationHours = durationHours_; ++revision_; }
  if (selectedField_ == kFieldLed) edited.ledMode = ledMode_;
  saveSettings();
}

bool DryerController::beginSession()
{
  const int reserved = sessionSaves.reserve();
  if (reserved < 0) return false;
  sessionSaveSlot_ = reserved;
  sessionStartedMs_ = millis();
  timeline_ = {};
  timeline_.add(0, runs::Start, targetC_);
  reached_ = false;
  activeSeconds_ = 0;
  ++revision_;
  sessionStartedEpoch_ = static_cast<uint32_t>(time(nullptr));
  sampleCount_ = recentCount_ = traceIndex_ = 0;
  traceStride_ = 1;
  waitingForTarget_ = false;
  sessionDurationSeconds_ = 0;
  copyName(sessionProfileName_, settings_.profiles[settings_.activeProfile].name);
  sessionMetrics_.reset(targetC_, mode_ == ControllerMode::Drying);
  updateSessionMetrics(sessionStartedMs_);
  resetPid();
  smartDryStableSinceMs_ = 0;
  lastSampleMs_ = 0;
  return true;
}

void DryerController::finishSession(uint8_t result)
{
  if (sessionSaveSlot_ < 0)
    return;
  updateSessionMetrics(millis());
  const auto &metrics = sessionMetrics_.result;
  SessionSummary summary{};
  summary.startedEpoch = sessionStartedEpoch_;
  summary.durationSeconds = (millis() - sessionStartedMs_) / 1000;
  summary.startTemperatureTenthsC = metrics.hasReading ? metrics.startTenthsC : temperatureTenthsC_;
  summary.endTemperatureTenthsC = temperatureTenthsC_;
  summary.startHumidityRh = metrics.hasReading ? metrics.startRh : humidityRh_;
  summary.endHumidityRh = humidityRh_;
  summary.targetC = targetC_;
  summary.result = result;
  sessionDurationSeconds_ = summary.durationSeconds;
  if (sessionInsights_.count < kSessionSummaryCount) ++sessionInsights_.count;
  for (size_t i = sessionInsights_.count - 1; i > 0; --i)
    sessionInsights_.entries[i] = sessionInsights_.entries[i - 1];
  SessionInsights &insights = sessionInsights_.entries[0];
  insights = {};
  insights.summary = summary;
  insights.metrics = metrics;
  copyName(insights.profileName, sessionProfileName_);
  sessionInsights_.magic = kSessionInsightsMagic;
  sessionInsights_.version = 1;
  sessionInsights_.checksum = checksumBytes(reinterpret_cast<const uint8_t *>(&sessionInsights_),
                                            offsetof(StoredSessionInsights, checksum));

  if (summaryCount_ < kSessionSummaryCount)
    ++summaryCount_;
  for (size_t i = summaryCount_ - 1; i > 0; --i)
    summaries_[i] = summaries_[i - 1];
  summaries_[0] = summary;
  // Snapshot into the slot reserved when this run started; never wait for flash.
  mark(result == 0 ? runs::Timer : result == 4 ? runs::Stable : result == 5 ? runs::Fault : runs::Stop);
  if (mode_ == ControllerMode::Drying && (result == 0 || result == 4)) {
    ++lifetime_.completed;
    ++lifetime_.byProfile[settings_.activeProfile];
  }
  ++revision_;
  persistSession(summary);
  sessionStartedMs_ = 0;
}

const char *DryerController::completionReasonName(uint8_t reason)
{
  static const char *const names[] = {"none", "timer", "moisture-stable", "manual-stop", "fault"};
  return reason < sizeof(names) / sizeof(names[0]) ? names[reason] : "unknown";
}

void DryerController::recordCompletion(uint8_t reason, uint32_t epochSeconds)
{
  completionReason_ = reason;
  completionEpoch_ = epochSeconds;
  if (++completionSequence_ == 0) completionSequence_ = 1;
  completionDirty = true;
}

void DryerController::completeDrying(uint8_t result, uint8_t reason, uint32_t epochSeconds)
{
  finishSession(result);
  recordCompletion(reason, epochSeconds);
  remainingSeconds_ = 0;
  smartDryStableSinceMs_ = 0;
  if (settings_.profiles[settings_.activeProfile].keepDryAfterCompletion)
  {
    mode_ = ControllerMode::KeepDry;
    keepDryHeating_ = false;
    if (beginSession()) return;
  }
  mode_ = ControllerMode::Standby;
  resetPid();
  beginFanCooldown(millis());
  selectedField_ = kFieldNone;
}

void DryerController::updateSmartDry(uint32_t nowMs, uint32_t epochSeconds)
{
  if (mode_ != ControllerMode::Drying)
  {
    smartDryStableSinceMs_ = 0;
    return;
  }
  const FilamentProfile &profile = settings_.profiles[settings_.activeProfile];
  const uint32_t elapsedSeconds = activeSeconds_;
  float trend = 0.0f;
  const bool settled = temperatureSettled();
  const bool trendReady = moistureTrendGm3PerHour(trend);
  const bool eligible = drying_metrics::smartDryEligible(
      profile.smartDryEnabled, settled, trendReady, trend, elapsedSeconds,
      profile.smartDryMinimumHours);
  if (!eligible)
  {
    smartDryStableSinceMs_ = 0;
    return;
  }
  if (!smartDryStableSinceMs_)
    smartDryStableSinceMs_ = nowMs;
  if (nowMs - smartDryStableSinceMs_ >=
      static_cast<uint32_t>(profile.smartDryStableMinutes) * 60000UL)
    completeDrying(4, 2, epochSeconds);
}

void DryerController::persistSession(const SessionSummary &summary)
{
  if (sessionSaveSlot_ < 0) return;
  SessionSaveJob &job = sessionSaves.payload(sessionSaveSlot_);
  job.insights = sessionInsights_;
  job.summaryCount = summaryCount_;
  memcpy(job.summaries, summaries_, sizeof(summaries_));
  job.hasTrace = sessionStorageReady_ && sampleCount_;
  job.traceStored = false;
  StoredSessionHeader &header = job.header;
  header = {};
  if (job.hasTrace) {
    if (++sessionSequence_ == 0) sessionSequence_ = 1;
    header.magic = kStoredSessionMagic;
    header.version = kStoredSessionVersion;
    header.sampleSize = sizeof(HistorySample);
    header.sequence = sessionSequence_;
    job.timeline = timeline_;
    job.timeline.sequence = header.sequence;
    header.startedEpoch = summary.startedEpoch;
    header.durationSeconds = summary.durationSeconds;
    header.startTemperatureTenthsC = summary.startTemperatureTenthsC;
    header.endTemperatureTenthsC = summary.endTemperatureTenthsC;
    header.startHumidityRh = summary.startHumidityRh;
    header.endHumidityRh = summary.endHumidityRh;
    header.targetC = summary.targetC;
    header.result = summary.result;
    header.profileIndex = settings_.activeProfile;
    header.sampleCount = sampleCount_;
    memcpy(job.samples, samples_, sampleCount_ * sizeof(HistorySample));
    header.samplesChecksum = checksumBytes(
        reinterpret_cast<const uint8_t *>(job.samples), sampleCount_ * sizeof(HistorySample));
    copyName(header.profileName, sessionProfileName_);
    header.headerChecksum = checksumBytes(
        reinterpret_cast<const uint8_t *>(&header), offsetof(StoredSessionHeader, headerChecksum));
  }
  sessionSaves.publish(sessionSaveSlot_);
  sessionSaveSlot_ = -1;
}

void DryerController::processPersistence(SemaphoreHandle_t runtimeMutex)
{
  // The Arduino loop is the only consumer. Reserve ownership briefly, then
  // release the SPI/control lock before every filesystem/NVS operation.
  const uint32_t now = millis();
  if (persistenceRetryAfterMs && static_cast<int32_t>(now - persistenceRetryAfterMs) < 0) return;
  xSemaphoreTakeRecursive(runtimeMutex, portMAX_DELAY);
  const int slot = sessionSaves.take();
  const bool writeCompletion = completionDirty;
  const uint8_t reason = completionReason_;
  const uint32_t epoch = completionEpoch_;
  const uint32_t completion = completionSequence_;
  xSemaphoreGiveRecursive(runtimeMutex);
  if (slot < 0 && !writeCompletion) return;

  bool ok = true;
  SessionSaveJob *job = slot >= 0 ? &sessionSaves.payload(slot) : nullptr;
  if (job && job->hasTrace && !job->traceStored) {
    const String temporaryPath = F("/session.tmp");
    File file = LittleFS.open(temporaryPath, FILE_WRITE);
    ok = file && file.write(reinterpret_cast<const uint8_t *>(&job->header), sizeof(job->header)) == sizeof(job->header);
    const auto *bytes = reinterpret_cast<const uint8_t *>(job->samples);
    const size_t length = job->header.sampleCount * sizeof(HistorySample);
    for (size_t offset = 0; ok && offset < length; offset += 256) {
      const size_t count = min<size_t>(256, length - offset);
      ok = file.write(bytes + offset, count) == count;
      delay(1); // Let control run between bounded writes.
    }
    if (file) { file.flush(); file.close(); }
    if (ok) {
      const uint8_t slotIndex = (job->header.sequence - 1) % kStoredSessionSlots;
      // LittleFS rename replaces an existing destination atomically.
      ok = LittleFS.rename(temporaryPath, storedSessionPath(slotIndex));
      if (ok) {
        job->traceStored = true;
        xSemaphoreTakeRecursive(runtimeMutex, portMAX_DELAY);
        storedSessionHeaders[slotIndex] = job->header;
        storedSessionHeaderValid[slotIndex] = true;
        xSemaphoreGiveRecursive(runtimeMutex);
      }
    }
    if (!ok) LittleFS.remove(temporaryPath);
  }
  Preferences storage;
  if (ok) ok = storage.begin("sunlu-control", false);
  if (ok && job) {
    ok = storage.putBytes("insights-v1", &job->insights, sizeof(job->insights)) == sizeof(job->insights);
    delay(1);
    if (ok) ok = storage.putBytes("summaries", job->summaries,
        job->summaryCount * sizeof(SessionSummary)) == job->summaryCount * sizeof(SessionSummary);
    delay(1);
    if (ok && job->hasTrace) {
      char key[] = "events0";
      key[6] += (job->header.sequence - 1) % kStoredSessionSlots;
      ok = storage.putBytes(key, &job->timeline, sizeof(job->timeline)) == sizeof(job->timeline);
    }
    if (ok && job->hasTrace) ok = storage.putUInt("session-seq", job->header.sequence) == sizeof(uint32_t);
  }
  if (ok && writeCompletion) {
    ok = storage.putUChar("complete-reason", reason) == sizeof(uint8_t);
    delay(1);
    if (ok) ok = storage.putUInt("complete-epoch", epoch) == sizeof(uint32_t);
    delay(1);
    if (ok) ok = storage.putUInt("complete-seq", completion) == sizeof(uint32_t);
  }
  storage.end();
  xSemaphoreTakeRecursive(runtimeMutex, portMAX_DELAY);
  if (slot >= 0) {
    if (ok) {
      ++sessionSavesCompleted;
      lastSessionSaveMs = millis() - now;
    }
    sessionSaves.finish(slot, ok);
  }
  if (ok && writeCompletion && completionSequence_ == completion) completionDirty = false;
  if (!ok) ++sessionSaveFailures;
  persistenceRetryAfterMs = ok ? 0 : millis() + 2000;
  xSemaphoreGiveRecursive(runtimeMutex);
}

bool DryerController::canStartHeating() const
{
  return !recovery_.valid && telemetry_.online && millis() - telemetry_.receivedAtMs <= 250 &&
         (telemetry_.flags & 0x01) && !(telemetry_.flags & 0x02) &&
         !telemetry_.faultCode && mode_ != ControllerMode::Fault && !running();
}

bool DryerController::canStartAutotune() const
{
  return !settings_.scheduledStartEpoch && canStartHeating();
}

bool DryerController::start(bool waitForTarget)
{
  if (!canStartHeating())
    return false;
  const ControllerMode previousMode = mode_;
  mode_ = ControllerMode::Drying;
  if (!beginSession()) { mode_ = previousMode; return false; }
  remainingSeconds_ = static_cast<uint32_t>(durationHours_) * 3600UL;
  waitingForTarget_ = waitForTarget && durationHours_ &&
      session_tools::waitForTarget(0, temperatureTenthsC_, targetC_);
  settings_.scheduledStartEpoch = 0;
  selectedField_ = kFieldNone;
  uiActivityMs_ = millis();
  saveSettings();
  return true;
}

bool DryerController::extendTimer(unsigned minutes)
{
  if (mode_ != ControllerMode::Drying || !durationHours_ ||
      !session_tools::extend(remainingSeconds_, minutes)) return false;
  mark(runs::Extended, minutes);
  ++revision_;
  return true;
}

void DryerController::stop(uint8_t result)
{
  if (settings_.scheduledStartEpoch)
    setSchedule(0);
  if (mode_ == ControllerMode::Autotune && autotune_.active && autotune_.result == 1)
    autotune_.result = 2;
  const bool normalDrying = mode_ == ControllerMode::Drying || mode_ == ControllerMode::Paused;
  if (running())
    finishSession(result);
  if (normalDrying)
    recordCompletion(result == 0 ? 1 : 3, static_cast<uint32_t>(time(nullptr)));
  mode_ = ControllerMode::Standby;
  resetPid();
  beginFanCooldown(millis());
  remainingSeconds_ = 0;
  selectedField_ = kFieldNone;
  autotune_.active = false;
  smartDryStableSinceMs_ = 0;
}

bool DryerController::startAutotune(uint8_t targetC)
{
  const int16_t maximumStartTenths =
      min<int16_t>(kAutotuneMaximumStartC, targetC - kAutotuneMinimumDeltaC) * 10;
  if (!canStartAutotune() || autotune_.proposalAvailable ||
      targetC < 40 || targetC > 65 ||
      temperatureTenthsC_ > maximumStartTenths)
    return false;
  const ControllerMode previousMode = mode_;
  const uint8_t previousTarget = targetC_;
  mode_ = ControllerMode::Autotune;
  targetC_ = targetC;
  if (!beginSession()) { mode_ = previousMode; targetC_ = previousTarget; return false; }
  autotune_ = {};
  autotune_.active = true;
  autotune_.targetC = targetC;
  autotune_.stepDuty =
      static_cast<uint8_t>(lroundf(thermalAutotuneStepDutyEstimate(targetC)));
  autotune_.startingTemperatureTenths = temperatureTenthsC_;
  autotune_.result = 1;
  pidInputC_ = temperatureTenthsC_ / 10.0f;
  pidOutput_ = 0.0f;
  pidTuner_.SetControllerAction(sTune::directIP);
  pidTuner_.SetTuningMethod(sTune::NoOvershoot_PI);
  pidTuner_.SetSerialMode(sTune::printOFF);
  pidTuner_.Configure(kAutotuneInputSpanC, kAutotuneOutputSpan, 0.0f,
                      autotune_.stepDuty, kAutotuneTestSeconds,
                      kAutotuneSettleSeconds, kAutotuneSamples);
  // sTune 2.4 resets before it stores the new outputStart configuration.
  // Reassert the safe settling output explicitly after Configure().
  pidOutput_ = 0.0f;
  pidTuner_.SetEmergencyStop(min<float>(75.0f, targetC + 10.0f));
  autotune_.startedMs = millis();
  return true;
}

void DryerController::abortAutotune()
{
  if (mode_ == ControllerMode::Autotune)
  {
    if (autotune_.result == 1)
      autotune_.result = 2;
    stop(3);
  }
}

bool DryerController::acceptAutotuneProposal()
{
  if (mode_ != ControllerMode::Standby || !autotune_.proposalAvailable)
    return false;
  if (!setPid(autotune_.proposedKp, autotune_.proposedKi, autotune_.proposedKd))
    return false;
  autotune_.proposalAvailable = false;
  autotune_.result = 7;
  return true;
}

bool DryerController::rejectAutotuneProposal()
{
  if (!autotune_.proposalAvailable)
    return false;
  autotune_.proposalAvailable = false;
  autotune_.result = 8;
  return true;
}

void DryerController::updateAutotune(uint32_t nowMs)
{
  if (!autotune_.active)
    return;
  if (temperatureTenthsC_ >= min<int>(750, (autotune_.targetC + 10) * 10))
  {
    autotune_.result = 4;
    abortAutotune();
    return;
  }
  if (nowMs - autotune_.startedMs > kAutotuneTimeoutMs)
  {
    autotune_.result = 3; // The step response did not produce a usable model in time.
    abortAutotune();
    return;
  }
  pidInputC_ = temperatureTenthsC_ / 10.0f;
  const uint8_t tunerStatus = pidTuner_.Run();
  heaterDuty_ = static_cast<uint8_t>(constrain(lroundf(pidOutput_), 0L, 255L));
  if (tunerStatus == sTune::tunings)
  {
    autotune_.processGain = pidTuner_.GetProcessGain();
    autotune_.deadTimeSeconds = pidTuner_.GetDeadTime();
    autotune_.tauSeconds = pidTuner_.GetTau();
    const ImcPiResult tuned = calculateConservativeImcPi(
        autotune_.processGain, kAutotuneInputSpanC, kAutotuneOutputSpan,
        autotune_.deadTimeSeconds, autotune_.tauSeconds);
    if (!tuned.valid)
    {
      autotune_.result = 5;
      abortAutotune();
      return;
    }
    autotune_.lambdaSeconds = tuned.lambdaSeconds;
    autotune_.proposedKp = tuned.kp;
    autotune_.proposedKi = tuned.ki;
    autotune_.proposedKd = tuned.kd;
    autotune_.proposalAvailable = true;
    autotune_.result = 6;
    stop(0);
  }
}

void DryerController::updatePid()
{
  bool heatDemand = mode_ == ControllerMode::Drying;
  uint8_t controlTarget = targetC_;
  if (mode_ == ControllerMode::KeepDry)
  {
    controlTarget = settings_.keepDryTemperatureC;
    const uint8_t turnOnRh = static_cast<uint8_t>(min<int>(99,
                                                           settings_.keepDryRh + settings_.keepDryHysteresisRh));
    if (humidityRh_ >= turnOnRh)
      keepDryHeating_ = true;
    else if (humidityRh_ <= settings_.keepDryRh)
      keepDryHeating_ = false;
    heatDemand = keepDryHeating_;
  }
  else
  {
    keepDryHeating_ = false;
  }
  if (!heatDemand)
  {
    resetPid();
    return;
  }
  const float error = controlTarget - temperatureTenthsC_ / 10.0f;
  const float duty = temperaturePi_.update(error, settings_.pid.kp, settings_.pid.ki);
  pidRequestedDuty_ = static_cast<uint8_t>(lroundf(duty));
  heaterDuty_ = pidRequestedDuty_;
}

void DryerController::updateSessionMetrics(uint32_t nowMs)
{
  if (!sessionStartedMs_) return;
  sessionTargetC_ = targetC_;
  float trend = 0;
  const bool trendReady = moistureTrendGm3PerHour(trend);
  sessionMetrics_.observe((nowMs - sessionStartedMs_) / 1000, temperatureTenthsC_,
                          humidityRh_, absoluteHumidityGm3(), heaterDuty_, targetC_,
                          telemetry_.online && (telemetry_.flags & 0x01) && !telemetry_.faultCode,
                          trendReady, trend);
}

const SessionInsights *DryerController::findSessionInsights(const SessionSummary &summary, const StoredSessionInsights *snapshot) const
{
  const auto &stored = snapshot ? *snapshot : sessionInsights_;
  for (uint16_t i = 0; i < stored.count; ++i)
  {
    const SessionSummary &candidate = stored.entries[i].summary;
    // LittleFS headers and the legacy NVS summary can legitimately differ in
    // rounded endpoint sensor values. The trace identity is the same stable
    // tuple used by historyJson when it associates a summary with a trace.
    if (candidate.startedEpoch == summary.startedEpoch &&
        candidate.durationSeconds == summary.durationSeconds &&
        candidate.targetC == summary.targetC && candidate.result == summary.result)
      return &stored.entries[i];
  }
  return nullptr;
}

void DryerController::appendSessionMetricsJson(String &j, const session_metrics::Result *m,
                                               const SessionSummary *legacy)
{
  const bool available = m && m->hasReading;
  const bool comparable = available && m->normalDrying && !m->targetChanged;
  j += F(",\"metrics\":{\"source\":\"");
  j += available ? "recorded" : legacy ? "legacy" : "empty";
  j += F("\",\"target_changed\":"); j += m && m->targetChanged ? "true" : "false";
  j += F(",\"normal_drying\":"); j += available ? (m->normalDrying ? "true" : "false") : "null";
  j += F(",\"has_gaps\":"); j += m && m->hasGaps ? "true" : "false";
  j += F(",\"peak_c\":"); j += available ? String(m->peakTenthsC / 10.0f, 1) : "null";
  j += F(",\"overshoot_c\":");
  j += comparable ? String(max(0, m->peakTenthsC - m->initialTargetC * 10) / 10.0f, 1) : "null";
  j += F(",\"time_to_target_s\":");
  j += comparable && m->timeToTargetSeconds != session_metrics::kUnavailable ? String(m->timeToTargetSeconds) : "null";
  j += F(",\"settling_s\":");
  j += comparable && m->settlingSeconds != session_metrics::kUnavailable ? String(m->settlingSeconds) : "null";
  j += F(",\"mean_holding_duty_pct\":");
  j += comparable && m->holdingSeconds ? String(m->holdingDutySeconds / m->holdingSeconds * 100.0f / 255.0f, 1) : "null";
  j += F(",\"holding_s\":"); j += comparable ? String(m->holdingSeconds) : "null";
  j += F(",\"start_rh\":"); j += available ? String(m->startRh) : legacy ? String(legacy->startHumidityRh) : "null";
  j += F(",\"end_rh\":"); j += available ? String(m->endRh) : legacy ? String(legacy->endHumidityRh) : "null";
  const float startAh = available ? m->startAbsoluteHumidity : legacy ?
      drying_metrics::absoluteHumidityGm3(legacy->startTemperatureTenthsC / 10.0f, legacy->startHumidityRh) : 0;
  const float endAh = available ? m->endAbsoluteHumidity : legacy ?
      drying_metrics::absoluteHumidityGm3(legacy->endTemperatureTenthsC / 10.0f, legacy->endHumidityRh) : 0;
  j += F(",\"start_ah_g_m3\":"); j += available || legacy ? String(startAh, 2) : "null";
  j += F(",\"end_ah_g_m3\":"); j += available || legacy ? String(endAh, 2) : "null";
  j += F(",\"ah_change_g_m3\":"); j += available || legacy ? String(endAh - startAh, 2) : "null";
  j += F(",\"final_moisture_trend_g_m3_h\":");
  j += comparable && m->trendReady ? String(m->finalTrend, 2) : "null";
  j += '}';
}

void DryerController::recordSample(uint32_t nowMs)
{
  if (!running())
    return;
  HistorySample sample{};
  sample.elapsedSeconds = (nowMs - sessionStartedMs_) / 1000;
  sample.temperatureTenthsC = temperatureTenthsC_;
  sample.rawTemperatureAdc = telemetry_.rawTemperatureAdc;
  sample.rawHumidityAdc = telemetry_.rawHumidityAdc;
  sample.absoluteHumidityHundredths = static_cast<uint16_t>(constrain(
      lroundf(absoluteHumidityGm3() * 100.0f), 0L, 65535L));
  sample.dewPointTenthsC = static_cast<int16_t>(constrain(
      lroundf(dewPointC() * 10.0f), -400L, 1000L));
  sample.humidityRh = humidityRh_;
  sample.heaterDuty = heaterDuty_;
  if (telemetry_.online && nowMs - telemetry_.receivedAtMs < 2500 &&
      (telemetry_.flags & 0x01) && !telemetry_.faultCode)
    sample.flags |= kHistoryFlagReadingValid;
  if (recentCount_ == sizeof(recent_) / sizeof(recent_[0]))
  {
    --recentCount_;
    memmove(recent_, recent_ + 1, recentCount_ * sizeof(HistorySample));
  }
  HistorySample &stored = recent_[recentCount_++];
  stored = sample;
  float moistureTrend = 0.0f;
  if (moistureTrendGm3PerHour(moistureTrend))
  {
    stored.flags |= kHistoryFlagTrendReady;
    stored.moistureTrendHundredthsPerHour = static_cast<int16_t>(constrain(
        lroundf(moistureTrend * 100.0f), -32768L, 32767L));
  }
  stored.dryingState = dryingStateCode();
  session_tools::append(samples_, sampleCount_, traceStride_, traceIndex_++, stored);
}

void DryerController::updateLed(uint32_t nowMs)
{
  const bool preview = static_cast<int32_t>(ledPreviewUntilMs_ - nowMs) > 0;
  const uint8_t effectiveMode = preview ? previewLedMode_ : ledMode_;
  const uint8_t effectiveTarget = mode_ == ControllerMode::KeepDry
                                      ? settings_.keepDryTemperatureC
                                      : targetC_;
  if (!preview && (mode_ == ControllerMode::Standby || mode_ == ControllerMode::Delayed))
    ledWord_ = 0xFFFF;
  else if (mode_ == ControllerMode::Fault)
    ledWord_ = (nowMs / 500) & 1 ? 0x0000 : 0xFFFF;
  else if (!preview &&
           (effectiveMode == led_patterns::kBounce || effectiveMode == led_patterns::kOrbit) &&
           abs(temperatureTenthsC_ - effectiveTarget * 10) <= 5)
    ledWord_ = led_patterns::kAllOn;
  else
  {
    const uint32_t totalSeconds = static_cast<uint32_t>(durationHours_) * 3600UL;
    // Standby normally has no countdown value. Show a representative half-ring
    // during preview so the time preset is visibly distinguishable before save.
    const uint32_t displayedRemaining =
        preview && effectiveMode == led_patterns::kTimeRemaining && remainingSeconds_ == 0
            ? totalSeconds / 2
            : remainingSeconds_;
    const bool customDraft = preview && previewCustomLedActive_ &&
                             effectiveMode == led_patterns::kCustom;
    ledWord_ = effectiveMode == led_patterns::kCustom
                   ? led_patterns::customPattern(
                         customDraft ? previewCustomLedFrames_ : customLedFrames_,
                         customDraft ? previewCustomLedFrameCount_ : customLedFrameCount_,
                         customDraft ? previewCustomLedFrameDurationMs_ : customLedFrameDurationMs_,
                         nowMs)
                   : led_patterns::pattern(effectiveMode, nowMs, temperatureTenthsC_,
                                           effectiveTarget, displayedRemaining, totalSeconds);
  }
}

void DryerController::tick(uint32_t nowMs, uint32_t epochSeconds)
{
  if (!lastTickMs_)
    lastTickMs_ = nowMs;
  if (sessionStartedMs_ && targetC_ != sessionMetrics_.result.initialTargetC)
    sessionMetrics_.result.targetChanged = true;
  if (startTapPending_ && static_cast<int32_t>(startTapDeadlineMs_ - nowMs) <= 0)
    startTapPending_ = false;
  if (selectedField_ != kFieldNone && nowMs - uiActivityMs_ >= kSelectionTimeoutMs)
    selectedField_ = kFieldNone;

  if (runs::expired(epochSeconds, settings_.scheduledStartEpoch)) setSchedule(0);
  if (mode_ == ControllerMode::Delayed && settings_.scheduledStartEpoch &&
      epochSeconds >= settings_.scheduledStartEpoch)
    start();
  if (settings_.scheduledStartEpoch && mode_ == ControllerMode::Standby)
    mode_ = ControllerMode::Delayed;

  if (temperatureTenthsC_ >= 780 && mode_ != ControllerMode::Standby)
  {
    if (running())
    {
      const bool normalDrying = mode_ == ControllerMode::Drying || mode_ == ControllerMode::Paused;
      finishSession(5);
      if (normalDrying) recordCompletion(4, epochSeconds);
    }
    mode_ = ControllerMode::Fault;
    heaterDuty_ = 0;
    beginFanCooldown(nowMs);
  }
  if (nowMs - lastPidMs_ >= 1000)
  {
    lastPidMs_ = nowMs;
    if (mode_ == ControllerMode::Autotune)
      updateAutotune(nowMs);
    else
      updatePid();
    updateSafety(nowMs, epochSeconds);
    updateSessionMetrics(nowMs);
  }
  if (nowMs - lastSecondMs_ >= 1000)
  {
    const uint32_t elapsed = (nowMs - lastSecondMs_) / 1000;
    lastSecondMs_ += elapsed * 1000;
    const auto out = outputs();
    if (out.fan || mode_ == ControllerMode::Drying) runtimeChanged_ = true;
    if (out.fan) lifetime_.fan += elapsed;
    lifetime_.dutySeconds += static_cast<uint64_t>(out.heaterDuty) * elapsed;
    if (mode_ == ControllerMode::Drying) {
      activeSeconds_ += elapsed;
      lifetime_.drying += elapsed;
      if (!reached_ && temperatureTenthsC_ >= targetC_ * 10) {
        reached_ = true;
        mark(runs::Reached, targetC_);
        if (!sessionMetrics_.result.targetChanged) {
          lifetime_.warmSeconds += activeSeconds_;
          ++lifetime_.warmCount;
        }
      }
    }
    if (mode_ == ControllerMode::Drying && durationHours_ > 0)
    {
      if (waitingForTarget_)
        waitingForTarget_ = session_tools::waitForTarget(
            activeSeconds_, temperatureTenthsC_, targetC_);
      else if (remainingSeconds_ > elapsed)
        remainingSeconds_ -= elapsed;
      else
      {
        remainingSeconds_ = 0;
        completeDrying(0, 1, epochSeconds);
      }
    }
  }
  if (!lastSampleMs_ || nowMs - lastSampleMs_ >= 10000)
  {
    lastSampleMs_ = nowMs;
    recordSample(nowMs);
    updateSmartDry(nowMs, epochSeconds);
  }
  updateLed(nowMs);
  lastTickMs_ = nowMs;
}

void DryerController::beginFanCooldown(uint32_t nowMs)
{
  if (settings_.fanCooldownMode == 0)
  {
    fanCooldownUntilMs_ = nowMs + static_cast<uint32_t>(settings_.fanCooldownMinutes) * 60000UL;
    fanCooldownMaxUntilMs_ = fanCooldownUntilMs_;
  }
  else
  {
    fanCooldownUntilMs_ = 0;
    fanCooldownMaxUntilMs_ = nowMs +
                             static_cast<uint32_t>(settings_.fanCooldownMaxMinutes) * 60000UL;
  }
}

bool DryerController::fanCooldownActive(uint32_t nowMs) const
{
  if (settings_.fanCooldownMode == 0)
    return static_cast<int32_t>(fanCooldownUntilMs_ - nowMs) > 0;
  return static_cast<int32_t>(fanCooldownMaxUntilMs_ - nowMs) > 0 &&
         temperatureTenthsC_ > settings_.fanCooldownTemperatureC * 10;
}

Sn8Outputs DryerController::outputs() const
{
  Sn8Outputs output;
  const uint32_t now = millis();
  const bool fresh = telemetry_.online && now - telemetry_.receivedAtMs < 2500;
  const bool activeMode = mode_ == ControllerMode::Drying || mode_ == ControllerMode::Autotune ||
                          (mode_ == ControllerMode::KeepDry && heaterDuty_ > 0);
  output.heaterDuty = fresh && activeMode && mode_ != ControllerMode::Fault ? heaterDuty_ : 0;
  output.fan = fresh && (activeMode || fanCooldownActive(now));
  output.backlight = fresh && mode_ != ControllerMode::Standby && now - uiActivityMs_ < kBacklightTimeoutMs;
  output.active = fresh && activeMode;
  output.ledWord = fresh ? ledWord_ : 0xFFFF;
  output.safetyTargetC = mode_ == ControllerMode::KeepDry ? settings_.keepDryTemperatureC : targetC_;
  return output;
}

Sn8UiModel DryerController::uiModel() const
{
  Sn8UiModel ui;
  ui.displayedC = static_cast<uint8_t>(constrain((displayedTemperatureTenthsC_ + 5) / 10, 0, 99));
  ui.humidityRh = humidityRh_;
  ui.targetC = mode_ == ControllerMode::KeepDry ? settings_.keepDryTemperatureC : targetC_;
  ui.hours = remainingSeconds_ / 3600;
  ui.minutes = (remainingSeconds_ / 60) % 60;
  ui.seconds = remainingSeconds_ % 60;
  ui.material = min<uint8_t>(settings_.activeProfile, 5);
  ui.fahrenheit = settings_.fahrenheit;
  ui.closeMode = mode_ == ControllerMode::KeepDry;
  ui.displaySleep = mode_ == ControllerMode::Standby || mode_ == ControllerMode::Delayed;
  ui.targetReached = abs(temperatureTenthsC_ - ui.targetC * 10) <= 5;
  ui.selectedField = selectedField_;
  // The fixed SUNLU LCD has only Off/Default/Run annunciators. Extended S3
  // patterns therefore use the existing Run indicator without changing SN8.
  ui.ledMode = led_patterns::lcdMode(ledMode_);
  return ui;
}

bool DryerController::setActiveProfile(uint8_t index)
{
  if (index >= kProfileCount || mode_ == ControllerMode::Autotune || mode_ == ControllerMode::Fault ||
      mode_ == ControllerMode::KeepDry)
    return false;
  if (mode_ == ControllerMode::Paused) return false;
  if (mode_ == ControllerMode::Drying && settings_.activeProfile == index) return true;
  settings_.activeProfile = index;
  applyProfile();
  if (mode_ == ControllerMode::Drying) { mark(runs::Target, targetC_); smartDryStableSinceMs_ = recentCount_ = 0; ++revision_; }
  if (mode_ == ControllerMode::Drying)
    remainingSeconds_ = static_cast<uint32_t>(durationHours_) * 3600UL;
  uiActivityMs_ = millis();
  saveSettings();
  return true;
}

bool DryerController::updateProfile(uint8_t index, const String &name, uint8_t targetC,
                                    uint8_t durationHours, uint8_t ledMode)
{
  if (index >= kProfileCount || name.isEmpty() || targetC < 35 || targetC > 70 ||
      durationHours > 99 || ledMode > led_patterns::kMaximumMode)
    return false;
  char cleaned[16] = {};
  size_t used = 0;
  for (size_t i = 0; i < name.length() && used < 15; ++i)
  {
    const char c = name[i];
    if (isalnum(static_cast<unsigned char>(c)) || c == ' ' || c == '-' || c == '_')
      cleaned[used++] = c;
  }
  if (!used)
    return false;
  copyName(settings_.profiles[index].name, cleaned);
  const auto old = settings_.profiles[index];
  settings_.profiles[index].targetC = targetC;
  settings_.profiles[index].durationHours = durationHours;
  settings_.profiles[index].ledMode = ledMode;
  if (settings_.activeProfile == index) {
    if (mode_ == ControllerMode::Drying) {
      if (old.targetC != targetC) setTarget(targetC);
      if (old.durationHours != durationHours) setDuration(durationHours);
      if (old.ledMode != ledMode) setLedMode(ledMode);
    } else if (!running()) applyProfile();
  }
  saveSettings();
  return true;
}

bool DryerController::updateProfileBehavior(uint8_t index, bool smartDryEnabled,
                                            uint8_t minimumHours, uint8_t stableMinutes,
                                            bool keepDryAfterCompletion, uint8_t cooldownMode,
                                            uint8_t cooldownMinutes, uint8_t cooldownTemperatureC,
                                            uint8_t cooldownMaxMinutes)
{
  if (index >= kProfileCount || minimumHours > 24 || stableMinutes < 5 ||
      stableMinutes > 120 || cooldownMode > 1 || cooldownMinutes > 60 ||
      cooldownTemperatureC < 25 || cooldownTemperatureC > 60 ||
      cooldownMaxMinutes < 1 || cooldownMaxMinutes > 60)
    return false;
  FilamentProfile &profile = settings_.profiles[index];
  profile.smartDryEnabled = smartDryEnabled;
  profile.smartDryMinimumHours = minimumHours;
  profile.smartDryStableMinutes = stableMinutes;
  profile.keepDryAfterCompletion = keepDryAfterCompletion;
  profile.fanCooldownMode = cooldownMode;
  profile.fanCooldownMinutes = cooldownMinutes;
  profile.fanCooldownTemperatureC = cooldownTemperatureC;
  profile.fanCooldownMaxMinutes = cooldownMaxMinutes;
  if (settings_.activeProfile == index) {
    settings_.keepDryEnabled = keepDryAfterCompletion;
    settings_.fanCooldownMode = cooldownMode;
    settings_.fanCooldownMinutes = cooldownMinutes;
    settings_.fanCooldownTemperatureC = cooldownTemperatureC;
    settings_.fanCooldownMaxMinutes = cooldownMaxMinutes;
  }
  saveSettings();
  return true;
}

bool DryerController::setTarget(uint8_t value)
{
  if (mode_ == ControllerMode::Paused || value < 35 || value > 70)
    return false;
  if (mode_ == ControllerMode::Drying && targetC_ != value) {
    mark(runs::Target, value);
    smartDryStableSinceMs_ = recentCount_ = 0;
    ++revision_;
  }
  targetC_ = value;
  return true;
}
bool DryerController::setDuration(uint8_t value)
{
  if (mode_ == ControllerMode::Paused || value > 99)
    return false;
  if (mode_ == ControllerMode::Drying) ++revision_;
  if (!value) waitingForTarget_ = false;
  durationHours_ = value;
  if (mode_ != ControllerMode::Autotune && mode_ != ControllerMode::KeepDry)
    remainingSeconds_ = static_cast<uint32_t>(value) * 3600UL;
  return true;
}
bool DryerController::setLedMode(uint8_t value)
{
  if (value > led_patterns::kMaximumMode)
    return false;
  ledMode_ = value;
  return true;
}
bool DryerController::previewLedMode(uint8_t value)
{
  if (value > led_patterns::kMaximumMode || running())
    return false;
  previewLedMode_ = value;
  previewCustomLedActive_ = false;
  ledPreviewUntilMs_ = millis() + 12000;
  return true;
}
bool DryerController::setCustomLedAnimation(const uint16_t *frames, uint8_t frameCount,
                                            uint16_t frameDurationMs)
{
  if (!frames || frameCount == 0 || frameCount > kCustomLedFrameCount ||
      frameDurationMs < 50 || frameDurationMs > 2000 || running())
    return false;
  memset(customLedFrames_, 0, sizeof(customLedFrames_));
  memcpy(customLedFrames_, frames, frameCount * sizeof(uint16_t));
  customLedFrameCount_ = frameCount;
  customLedFrameDurationMs_ = frameDurationMs;
  saveCustomLedAnimation();
  previewLedMode_ = led_patterns::kCustom;
  previewCustomLedActive_ = false;
  ledPreviewUntilMs_ = millis() + 12000;
  return true;
}
bool DryerController::previewCustomLedAnimation(const uint16_t *frames, uint8_t frameCount,
                                                uint16_t frameDurationMs)
{
  if (!frames || frameCount == 0 || frameCount > kCustomLedFrameCount ||
      frameDurationMs < 50 || frameDurationMs > 2000 || running())
    return false;
  memset(previewCustomLedFrames_, 0, sizeof(previewCustomLedFrames_));
  memcpy(previewCustomLedFrames_, frames, frameCount * sizeof(uint16_t));
  previewCustomLedFrameCount_ = frameCount;
  previewCustomLedFrameDurationMs_ = frameDurationMs;
  previewLedMode_ = led_patterns::kCustom;
  previewCustomLedActive_ = true;
  ledPreviewUntilMs_ = millis() + 12000;
  return true;
}
bool DryerController::setSchedule(uint32_t epochSeconds, int profile)
{
  if (epochSeconds && (recovery_.valid || running() || mode_ == ControllerMode::Fault ||
                       profile < -1 || profile >= static_cast<int>(kProfileCount)))
    return false;
  if (epochSeconds && profile >= 0)
  {
    settings_.activeProfile = static_cast<uint8_t>(profile);
    applyProfile();
  }
  settings_.scheduledStartEpoch = epochSeconds;
  if (epochSeconds)
    mode_ = ControllerMode::Delayed;
  else if (mode_ == ControllerMode::Delayed)
    mode_ = ControllerMode::Standby;
  saveSettings();
  return true;
}
void DryerController::setKeepDry(bool enabled, uint8_t rh, uint8_t temperatureC)
{
  settings_.keepDryEnabled = enabled;
  settings_.profiles[settings_.activeProfile].keepDryAfterCompletion = enabled;
  setKeepDryLimits(rh, temperatureC);
}
void DryerController::setKeepDryLimits(uint8_t rh, uint8_t temperatureC)
{
  settings_.keepDryRh = constrain(rh, 5, 80);
  settings_.keepDryTemperatureC = constrain(temperatureC, 35, 60);
  keepDryHeating_ = false;
  saveSettings();
}
bool DryerController::setSmartDry(bool enabled, uint8_t minimumHours, uint8_t stableMinutes)
{
  if (minimumHours > 24 || stableMinutes < 5 || stableMinutes > 120)
    return false;
  FilamentProfile &profile = settings_.profiles[settings_.activeProfile];
  profile.smartDryEnabled = enabled;
  profile.smartDryMinimumHours = minimumHours;
  profile.smartDryStableMinutes = stableMinutes;
  smartDryStableSinceMs_ = 0;
  saveSettings();
  return true;
}
bool DryerController::setFanCooldown(uint8_t mode, uint8_t minutes, uint8_t temperatureC,
                                     uint8_t maxMinutes)
{
  if (mode > 1 || minutes > 60 || temperatureC < 25 || temperatureC > 60 ||
      maxMinutes < 1 || maxMinutes > 60)
    return false;
  settings_.fanCooldownMode = mode;
  settings_.fanCooldownMinutes = minutes;
  settings_.fanCooldownTemperatureC = temperatureC;
  settings_.fanCooldownMaxMinutes = maxMinutes;
  FilamentProfile &profile = settings_.profiles[settings_.activeProfile];
  profile.fanCooldownMode = mode;
  profile.fanCooldownMinutes = minutes;
  profile.fanCooldownTemperatureC = temperatureC;
  profile.fanCooldownMaxMinutes = maxMinutes;
  saveSettings();
  return true;
}
bool DryerController::setPid(float kp, float ki, float kd)
{
  if (!isfinite(kp) || !isfinite(ki) || !isfinite(kd) || kp < 0 || kp > kMaximumKp ||
      ki < 0 || ki > kMaximumKi || kd < 0 || kd > kMaximumKd)
    return false;
  settings_.pid = {kp, ki, 0.0f};
  saveSettings();
  if (autotune_.proposalAvailable)
  {
    autotune_.proposalAvailable = false;
    autotune_.result = 8;
  }
  return true;
}

bool DryerController::setCalibration(float temperatureOffsetC, float humidityOffsetRh)
{
  if (!isfinite(temperatureOffsetC) || !isfinite(humidityOffsetRh) ||
      temperatureOffsetC < -5.0f || temperatureOffsetC > 5.0f ||
      humidityOffsetRh < -20.0f || humidityOffsetRh > 20.0f)
    return false;
  temperatureCalibrationTenths_ = static_cast<int16_t>(lroundf(temperatureOffsetC * 10.0f));
  humidityCalibrationTenths_ = static_cast<int16_t>(lroundf(humidityOffsetRh * 10.0f));
  preferences_.putShort("cal-temp", temperatureCalibrationTenths_);
  preferences_.putShort("cal-rh", humidityCalibrationTenths_);
  return true;
}

bool DryerController::takeBeepRequest(uint8_t &pulses)
{
  if (!pendingBeepPulses_)
    return false;
  pulses = pendingBeepPulses_;
  pendingBeepPulses_ = 0;
  return true;
}
bool DryerController::clearFaultRequested() { return clearFaultRequested_; }

const char *DryerController::modeName(ControllerMode mode)
{
  switch (mode)
  {
  case ControllerMode::Paused: return "paused";
  case ControllerMode::Standby:
    return "standby";
  case ControllerMode::Drying:
    return "drying";
  case ControllerMode::KeepDry:
    return "keep-dry";
  case ControllerMode::Delayed:
    return "delayed";
  case ControllerMode::Autotune:
    return "autotune";
  case ControllerMode::Fault:
    return "fault";
  }
  return "unknown";
}

String DryerController::statusJson(const Sn8Telemetry &t, int32_t rssi,
                                   uint32_t espUptime, const char *resetReason) const
{
  String j;
  j.reserve(1800);
  j += F("{\"online\":");
  j += t.online && millis() - t.receivedAtMs < 2500 ? "true" : "false";
  j += F(",\"mode\":\"");
  j += modeName(mode_);
  j += '"';
  j += F(",\"temperature_c\":");
  j += temperatureTenthsC_ / 10.0f;
  j += F(",\"lcd_temperature_c\":");
  j += displayedTemperatureTenthsC_ / 10;
  j += F(",\"humidity_rh\":");
  j += humidityRh_;
  j += F(",\"absolute_humidity_g_m3\":");
  j += String(absoluteHumidityGm3(), 2);
  j += F(",\"dew_point_c\":");
  j += String(dewPointC(), 1);
  float moistureTrend = 0.0f;
  const bool moistureTrendReady = moistureTrendGm3PerHour(moistureTrend);
  j += F(",\"moisture_trend_g_m3_h\":");
  j += String(moistureTrend, 2);
  j += F(",\"moisture_trend_ready\":");
  j += moistureTrendReady ? "true" : "false";
  j += F(",\"drying_state\":\"");
  j += dryingState();
  j += '"';
  j += F(",\"sn8_local_humidity_rh\":");
  j += t.localHumidityRh;
  j += F(",\"raw_temperature_adc\":");
  j += t.rawTemperatureAdc;
  j += F(",\"raw_humidity_adc\":");
  j += t.rawHumidityAdc;
  j += F(",\"target_c\":");
  j += targetC_;
  j += F(",\"duration_h\":");
  j += durationHours_;
  j += F(",\"remaining_s\":");
  j += remainingSeconds_;
  appendRunStatus(j);
  j += F(",\"waiting_for_target\":");
  j += mode_ == ControllerMode::Drying && durationHours_ && waitingForTarget_ ? "true" : "false";
  j += F(",\"elapsed_s\":");
  j += running() ? (millis() - sessionStartedMs_) / 1000UL : 0UL;
  j += F(",\"trace_stride\":");
  j += traceStride_;
  j += F(",\"session_started_epoch\":");
  j += sessionStartedEpoch_;
  j += F(",\"sample_count\":");
  j += sampleCount_;
  j += F(",\"heater_duty\":");
  j += heaterDuty_;
  j += F(",\"fan\":");
  j += outputs().fan ? "true" : "false";
  j += F(",\"fan_cooldown_active\":");
  j += fanCooldownActive(millis()) ? "true" : "false";
  j += F(",\"backlight\":");
  j += outputs().backlight ? "true" : "false";
  j += F(",\"sn8_fault\":");
  j += t.faultCode;
  j += F(",\"sn8_link_age_ms\":");
  j += static_cast<uint16_t>(t.linkAge100ms) * 100;
  j += F(",\"sn8_uptime_s\":");
  j += t.sn8UptimeSeconds;
  j += F(",\"spi_clock_hz\":");
  j += Sn8Link::kClockHz;
  j += F(",\"spi_transactions\":");
  j += t.transactions;
  j += F(",\"spi_response_crc_errors\":");
  j += t.responseCrcErrors;
  j += F(",\"spi_sequence_errors\":");
  j += t.sequenceErrors;
  j += F(",\"spi_miso_idle_high\":");
  j += t.misoIdleHigh ? "true" : "false";
  j += F(",\"spi_last_response\":[");
  for (uint8_t i = 0; i < 4; ++i)
  {
    if (i)
      j += ',';
    j += t.lastResponse[i];
  }
  j += ']';
  j += F(",\"spi_last_response_crc\":");
  j += t.lastResponseCrc;
  j += F(",\"spi_last_computed_crc\":");
  j += t.lastComputedCrc;
  j += F(",\"sn8_crc_errors\":");
  j += t.sn8CrcErrors;
  j += F(",\"sn8_frame_aborts\":");
  j += t.sn8FrameAborts;
  j += F(",\"sn8_process_result\":");
  j += t.processResult;
  j += F(",\"button_counts\":[");
  for (uint8_t i = 0; i < 4; ++i)
  {
    if (i)
      j += ',';
    j += t.buttonCounts[i];
  }
  j += ']';
  j += F(",\"esp_uptime_s\":");
  j += espUptime;
  j += F(",\"wifi_rssi\":");
  j += rssi;
  j += F(",\"reset_reason\":\"");
  j += resetReason;
  j += '"';
  j += F(",\"session_storage\":{\"pending\":"); j += sessionSaves.pending();
  j += F(",\"completion_pending\":"); j += completionDirty ? "true" : "false";
  j += F(",\"saved\":"); j += sessionSavesCompleted;
  j += F(",\"failures\":"); j += sessionSaveFailures;
  j += F(",\"last_save_ms\":"); j += lastSessionSaveMs; j += '}';
  j += F(",\"firmware\":{\"version\":\""); j += kFirmwareVersion;
  j += F("\",\"built\":\""); j += __DATE__; j += ' '; j += __TIME__;
  j += F("\",\"settings_schema\":"); j += kControllerSettingsSchema; j += '}';
  j += F(",\"calibration\":{\"temperature_offset_c\":");
  j += String(temperatureCalibrationTenths_ / 10.0f, 1);
  j += F(",\"humidity_offset_rh\":");
  j += String(humidityCalibrationTenths_ / 10.0f, 1); j += '}';
  j += F(",\"active_profile\":");
  j += settings_.activeProfile;
  j += F(",\"schedule_epoch\":");
  j += settings_.scheduledStartEpoch;
  j += F(",\"led_preview\":");
  j += static_cast<int32_t>(ledPreviewUntilMs_ - millis()) > 0 ? "true" : "false";
  j += F(",\"keep_dry\":");
  j += settings_.keepDryEnabled ? "true" : "false";
  const FilamentProfile &activeProfile = settings_.profiles[settings_.activeProfile];
  j += F(",\"smart_dry\":{\"enabled\":");
  j += activeProfile.smartDryEnabled ? "true" : "false";
  j += F(",\"settled\":"); j += temperatureSettled() ? "true" : "false";
  j += F(",\"minimum_hours\":"); j += activeProfile.smartDryMinimumHours;
  j += F(",\"stable_minutes\":"); j += activeProfile.smartDryStableMinutes;
  j += F(",\"trend_threshold_g_m3_h\":"); j += String(drying_metrics::kSmartDryStableTrendGm3PerHour, 2);
  j += F(",\"trend_in_range\":");
  j += moistureTrendReady && std::fabs(moistureTrend) <= drying_metrics::kSmartDryStableTrendGm3PerHour ? "true" : "false";
  j += F(",\"stable_for_s\":");
  j += smartDryStableSinceMs_ ? (millis() - smartDryStableSinceMs_) / 1000UL : 0;
  j += F("},\"completion\":{\"reason\":\"");
  j += completionReasonName(completionReason_);
  j += F("\",\"epoch\":"); j += completionEpoch_;
  j += F(",\"sequence\":"); j += completionSequence_;
  j += '}';
  const uint16_t safetyMask = safetyMonitor_.activeMask();
  j += F(",\"safety\":{\"warning\":");
  j += safetyMask ? "true" : "false";
  j += F(",\"state\":\"");
  j += safetyMask ? "warning" : "ok";
  j += F("\",\"active\":[");
  bool firstSafety = true;
  for (uint8_t warning = 0;
       warning < static_cast<uint8_t>(SafetyWarning::Count); ++warning)
  {
    const SafetyWarning code = static_cast<SafetyWarning>(warning);
    if (!(safetyMask & safetyWarningMask(code))) continue;
    if (!firstSafety) j += ',';
    firstSafety = false;
    j += '"'; j += safetyWarningName(code); j += '"';
  }
  j += F("],\"last_event\":\"");
  if (safetyEventCount_)
    j += safetyWarningName(static_cast<SafetyWarning>(safetyEvents_[0].warning));
  else
    j += F("none");
  j += F("\",\"last_event_epoch\":");
  j += safetyEventCount_ ? safetyEvents_[0].epoch : 0;
  j += F(",\"sequence\":");
  j += safetyEventSequence_;
  j += '}';
  j += F(",\"pid\":{\"kp\":");
  j += String(settings_.pid.kp, 3);
  j += F(",\"ki\":");
  j += String(settings_.pid.ki, 4);
  j += F(",\"kd\":");
  j += String(settings_.pid.kd, 3);
  j += F(",\"holding_bias\":0,\"holding_bias_learned\":false,\"feed_forward\":0");
  j += F(",\"integral_duty\":");
  j += String(temperaturePi_.integral(), 2);
  j += F(",\"correction\":");
  j += String(temperaturePi_.proportional(), 2);
  j += F(",\"requested_duty\":");
  j += pidRequestedDuty_;
  j += '}';
  appendSessionMetricsJson(j, &sessionMetrics_.result);
  j += F(",\"autotune\":{\"active\":");
  j += autotune_.active ? "true" : "false";
  j += F(",\"proposal_available\":");
  j += autotune_.proposalAvailable ? "true" : "false";
  j += F(",\"maximum_start_c\":");
  j += kAutotuneMaximumStartC;
  j += F(",\"minimum_delta_c\":");
  j += kAutotuneMinimumDeltaC;
  j += F(",\"phase\":\"");
  const uint32_t autotuneElapsedSeconds = autotune_.active
                                              ? (millis() - autotune_.startedMs) / 1000UL
                                              : 0;
  const uint32_t stepStartEstimate = kAutotuneSettleSeconds +
                                     2UL * kAutotuneTestSeconds / kAutotuneSamples;
  j += !autotune_.active ? "idle"
                         : autotuneElapsedSeconds < stepStartEstimate ? "settling"
                                                                       : "step-test";
  j += '"';
  j += F(",\"elapsed_s\":");
  j += autotuneElapsedSeconds;
  j += F(",\"step_duty\":");
  j += autotune_.stepDuty;
  j += F(",\"tune_for_c\":");
  j += autotune_.targetC;
  j += F(",\"process_gain\":");
  j += String(autotune_.processGain, 5);
  j += F(",\"dead_time_s\":");
  j += String(autotune_.deadTimeSeconds, 1);
  j += F(",\"tau_s\":");
  j += String(autotune_.tauSeconds, 1);
  j += F(",\"lambda_s\":");
  j += String(autotune_.lambdaSeconds, 1);
  j += F(",\"proposed_kp\":");
  j += String(autotune_.proposedKp, 3);
  j += F(",\"proposed_ki\":");
  j += String(autotune_.proposedKi, 4);
  j += F(",\"proposed_kd\":");
  j += String(autotune_.proposedKd, 3);
  j += F(",\"result\":");
  j += autotune_.result;
  j += F("}}");
  return j;
}

String DryerController::safetyEventsJson() const
{
  String j;
  j.reserve(512 + safetyEventCount_ * 220);
  const uint16_t safetyMask = safetyMonitor_.activeMask();
  j += F("{\"warning\":");
  j += safetyMask ? "true" : "false";
  j += F(",\"active\":[");
  bool first = true;
  for (uint8_t warning = 0;
       warning < static_cast<uint8_t>(SafetyWarning::Count); ++warning)
  {
    const SafetyWarning code = static_cast<SafetyWarning>(warning);
    if (!(safetyMask & safetyWarningMask(code))) continue;
    if (!first) j += ',';
    first = false;
    j += F("{\"code\":\""); j += safetyWarningName(code);
    j += F("\",\"label\":\""); j += safetyWarningLabel(code); j += F("\"}");
  }
  j += F("],\"sequence\":");
  j += safetyEventSequence_;
  j += F(",\"events\":[");
  for (size_t i = 0; i < safetyEventCount_; ++i)
  {
    if (i) j += ',';
    const SafetyEvent &event = safetyEvents_[i];
    const SafetyWarning warning = event.warning < static_cast<uint8_t>(SafetyWarning::Count)
                                      ? static_cast<SafetyWarning>(event.warning)
                                      : SafetyWarning::Count;
    const ControllerMode eventMode = event.mode <= static_cast<uint8_t>(ControllerMode::Fault)
                                         ? static_cast<ControllerMode>(event.mode)
                                         : ControllerMode::Fault;
    j += F("{\"sequence\":"); j += event.sequence;
    j += F(",\"epoch\":"); j += event.epoch;
    j += F(",\"uptime_s\":"); j += event.uptimeSeconds;
    j += F(",\"code\":\""); j += safetyWarningName(warning);
    j += F("\",\"label\":\""); j += safetyWarningLabel(warning);
    j += F("\",\"temperature_c\":"); j += String(event.temperatureTenthsC / 10.0f, 1);
    j += F(",\"target_c\":"); j += event.targetC;
    j += F(",\"heater_duty\":"); j += event.heaterDuty;
    j += F(",\"mode\":\""); j += modeName(eventMode);
    j += F("\",\"sn8_fault\":"); j += event.sn8Fault;
    j += '}';
  }
  j += F("]}");
  return j;
}

String DryerController::configJson(const String &apiToken) const
{
  String j;
  j.reserve(4000);
  j += F("{\"api_token\":\"");
  j += apiToken;
  j += F("\",\"active_profile\":");
  j += settings_.activeProfile;
  j += F(",\"fahrenheit\":");
  j += settings_.fahrenheit ? "true" : "false";
  j += F(",\"keep_dry_enabled\":");
  j += settings_.keepDryEnabled ? "true" : "false";
  j += F(",\"keep_dry_rh\":");
  j += settings_.keepDryRh;
  j += F(",\"keep_dry_temp_c\":");
  j += settings_.keepDryTemperatureC;
  j += F(",\"fan_cooldown_mode\":");
  j += settings_.fanCooldownMode;
  j += F(",\"fan_cooldown_minutes\":");
  j += settings_.fanCooldownMinutes;
  j += F(",\"fan_cooldown_temp_c\":");
  j += settings_.fanCooldownTemperatureC;
  j += F(",\"fan_cooldown_max_minutes\":");
  j += settings_.fanCooldownMaxMinutes;
  j += F(",\"temperature_offset_c\":");
  j += String(temperatureCalibrationTenths_ / 10.0f, 1);
  j += F(",\"humidity_offset_rh\":");
  j += String(humidityCalibrationTenths_ / 10.0f, 1);
  j += F(",\"pid\":{\"kp\":"); j += String(settings_.pid.kp, 3);
  j += F(",\"ki\":"); j += String(settings_.pid.ki, 4); j += F(",\"kd\":0}");
  j += F(",\"custom_led\":{\"frame_duration_ms\":");
  j += customLedFrameDurationMs_;
  j += F(",\"frames\":[");
  for (uint8_t i = 0; i < customLedFrameCount_; ++i)
  {
    if (i) j += ',';
    j += customLedFrames_[i];
  }
  j += F("]}");
  j += F(",\"profiles\":[");
  for (size_t i = 0; i < kProfileCount; ++i)
  {
    if (i)
      j += ',';
    j += F("{\"index\":");
    j += i;
    j += F(",\"name\":\"");
    j += settings_.profiles[i].name;
    j += F("\",\"target_c\":");
    j += settings_.profiles[i].targetC;
    j += F(",\"duration_h\":");
    j += settings_.profiles[i].durationHours;
    j += F(",\"led_mode\":");
    j += settings_.profiles[i].ledMode;
    j += F(",\"smart_dry_enabled\":");
    j += settings_.profiles[i].smartDryEnabled ? "true" : "false";
    j += F(",\"smart_dry_minimum_h\":");
    j += settings_.profiles[i].smartDryMinimumHours;
    j += F(",\"smart_dry_stable_minutes\":");
    j += settings_.profiles[i].smartDryStableMinutes;
    j += F(",\"keep_dry_after\":");
    j += settings_.profiles[i].keepDryAfterCompletion ? "true" : "false";
    j += F(",\"fan_cooldown_mode\":");
    j += settings_.profiles[i].fanCooldownMode;
    j += F(",\"fan_cooldown_minutes\":");
    j += settings_.profiles[i].fanCooldownMinutes;
    j += F(",\"fan_cooldown_temp_c\":");
    j += settings_.profiles[i].fanCooldownTemperatureC;
    j += F(",\"fan_cooldown_max_minutes\":");
    j += settings_.profiles[i].fanCooldownMaxMinutes;
    j += '}';
  }
  j += F("]}");
  return j;
}

void DryerController::appendSampleJson(String &j, const HistorySample &s)
{
  j += '[';
  j += s.elapsedSeconds;
  j += ',';
  j += String(s.temperatureTenthsC / 10.0f, 1);
  j += ',';
  j += s.humidityRh;
  j += ',';
  j += s.heaterDuty;
  j += ',';
  j += String(s.absoluteHumidityHundredths / 100.0f, 2);
  j += ',';
  j += String(s.dewPointTenthsC / 10.0f, 1);
  j += ',';
  j += String(s.moistureTrendHundredthsPerHour / 100.0f, 2);
  j += ',';
  j += (s.flags & kHistoryFlagTrendReady) ? "true" : "false";
  j += F(",\"");
  j += dryingStateName(s.dryingState);
  j += F("\",");
  j += s.rawTemperatureAdc;
  j += ',';
  j += s.rawHumidityAdc;
  j += ']';
}

void DryerController::appendSampleCsv(String &csv, const HistorySample &s)
{
  csv += s.elapsedSeconds;
  csv += ',';
  csv += String(s.temperatureTenthsC / 10.0f, 1);
  csv += ',';
  csv += s.humidityRh;
  csv += ',';
  csv += String(s.absoluteHumidityHundredths / 100.0f, 2);
  csv += ',';
  csv += String(s.dewPointTenthsC / 10.0f, 1);
  csv += ',';
  if (s.flags & kHistoryFlagTrendReady)
    csv += String(s.moistureTrendHundredthsPerHour / 100.0f, 2);
  csv += ',';
  csv += dryingStateName(s.dryingState);
  csv += ',';
  csv += s.heaterDuty;
  csv += ',';
  csv += s.rawTemperatureAdc;
  csv += ',';
  csv += s.rawHumidityAdc;
  csv += '\n';
}

bool DryerController::streamHistoryJson(TextChunkSink sink, void *context) const
{
  String j;
  if (!sink || !j.reserve(2048)) return false;
  const auto flush = [&]() {
    if (j.isEmpty()) return true;
    if (!sink(context, j)) return false;
    j.remove(0);
    return true;
  };
  j += F("{\"id\":0");
  appendEvents(j, timeline_);
  j += F(",\"started\":");
  j += sessionStartedEpoch_;
  j += F(",\"duration_s\":");
  j += sessionStartedMs_ ? (millis() - sessionStartedMs_) / 1000 : sessionDurationSeconds_;
  j += F(",\"profile\":\"");
  j += sessionProfileName_;
  j += F("\",\"target_c\":");
  j += sessionTargetC_ ? sessionTargetC_ : targetC_;
  appendSessionMetricsJson(j, &sessionMetrics_.result);
  j += F(",\"samples\":[");
  for (size_t i = 0; i < sampleCount_; ++i)
  {
    if (i) j += ',';
    appendSampleJson(j, samples_[i]);
    if (j.length() >= 1536 && !flush()) return false;
  }
  j += F("],\"sessions\":[");

  for (size_t i = 0; i < summaryCount_; ++i)
  {
    if (i) j += ',';
    const auto &s = summaries_[i];
    const StoredSessionHeader *match = nullptr;
    for (uint8_t slot = 0; slot < kStoredSessionSlots; ++slot)
    {
      if (storedSessionHeaderValid[slot] &&
          storedSessionHeaders[slot].startedEpoch == s.startedEpoch &&
          storedSessionHeaders[slot].durationSeconds == s.durationSeconds &&
          storedSessionHeaders[slot].targetC == s.targetC &&
          storedSessionHeaders[slot].result == s.result)
      {
        match = &storedSessionHeaders[slot];
        break;
      }
    }
    const SessionInsights *insights = findSessionInsights(s);
    j += F("{\"id\":");
    j += match ? match->sequence : 0;
    j += F(",\"has_samples\":");
    j += match ? "true" : "false";
    j += F(",\"profile\":\"");
    j += insights ? insights->profileName : match ? match->profileName : "Legacy";
    j += F("\",\"started\":");
    j += s.startedEpoch;
    j += F(",\"duration_s\":");
    j += s.durationSeconds;
    j += F(",\"start_c\":");
    j += String(s.startTemperatureTenthsC / 10.0f, 1);
    j += F(",\"end_c\":");
    j += String(s.endTemperatureTenthsC / 10.0f, 1);
    j += F(",\"start_rh\":");
    j += s.startHumidityRh;
    j += F(",\"end_rh\":");
    j += s.endHumidityRh;
    j += F(",\"target_c\":");
    j += s.targetC;
    j += F(",\"result\":");
    j += s.result;
    appendSessionMetricsJson(j, insights ? &insights->metrics : nullptr, &s);
    j += '}';
    if (j.length() >= 1536 && !flush()) return false;
  }
  j += F("]}");
  return flush();
}

namespace
{
bool appendTextChunk(void *context, const String &chunk)
{
  *static_cast<String *>(context) += chunk;
  return true;
}
}

String DryerController::historyJson() const
{
  String j;
  streamHistoryJson(appendTextChunk, &j);
  return j;
}

bool DryerController::streamStoredSessionJson(uint32_t id, TextChunkSink sink, void *context,
                                              const StoredSessionInsights *snapshot) const
{
  StoredSessionHeader header{};
  uint8_t slot = 0;
  if (!sink || !sessionStorageReady_ || !findStoredSession(id, header, slot))
    return false;
  File validation = LittleFS.open(storedSessionPath(slot), FILE_READ);
  if (!validation || !validation.seek(sizeof(header)))
    return false;
  uint32_t validationHash = 2166136261u;
  for (uint16_t i = 0; i < header.sampleCount; ++i)
  {
    HistorySample sample{};
    if (validation.read(reinterpret_cast<uint8_t *>(&sample), sizeof(sample)) != sizeof(sample))
      return false;
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(&sample);
    for (size_t b = 0; b < sizeof(sample); ++b) { validationHash ^= bytes[b]; validationHash *= 16777619u; }
  }
  validation.close();
  if (validationHash != header.samplesChecksum) return false;

  File file = LittleFS.open(storedSessionPath(slot), FILE_READ);
  if (!file || !file.seek(sizeof(header))) return false;
  String j;
  if (!j.reserve(2048)) return false;
  const auto flush = [&]() {
    if (j.isEmpty()) return true;
    if (!sink(context, j)) return false;
    j.remove(0);
    return true;
  };
  j += F("{\"id\":"); j += header.sequence;
  runs::Timeline saved{};
  Preferences store;
  if (store.begin("sunlu-control", true)) {
    char key[] = "events0";
    key[6] += slot;
    if (store.getBytesLength(key) == sizeof(saved) &&
        store.getBytes(key, &saved, sizeof(saved)) == sizeof(saved) &&
        saved.sequence == header.sequence) appendEvents(j, saved);
    store.end();
  }
  j += F(",\"started\":"); j += header.startedEpoch;
  j += F(",\"duration_s\":"); j += header.durationSeconds;
  j += F(",\"profile\":\""); j += header.profileName;
  j += F("\",\"target_c\":"); j += header.targetC;
  j += F(",\"result\":"); j += header.result;
  SessionSummary summary{header.startedEpoch, header.durationSeconds,
                         header.startTemperatureTenthsC, header.endTemperatureTenthsC,
                         header.startHumidityRh, header.endHumidityRh, header.targetC, header.result};
  const SessionInsights *insights = findSessionInsights(summary, snapshot);
  appendSessionMetricsJson(j, insights ? &insights->metrics : nullptr, &summary);
  j += F(",\"samples\":[");
  uint32_t hash = 2166136261u;
  for (uint16_t i = 0; i < header.sampleCount; ++i)
  {
    HistorySample sample{};
    if (file.read(reinterpret_cast<uint8_t *>(&sample), sizeof(sample)) != sizeof(sample))
    {
      j = String();
      return false;
    }
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(&sample);
    for (size_t b = 0; b < sizeof(sample); ++b) { hash ^= bytes[b]; hash *= 16777619u; }
    if (i) j += ',';
    appendSampleJson(j, sample);
    if (j.length() >= 1536 && !flush()) return false;
  }
  if (hash != header.samplesChecksum)
  {
    j = String();
    return false;
  }
  j += F("]}");
  return flush();
}

bool DryerController::storedSessionJson(uint32_t id, String &j,
                                        const StoredSessionInsights *snapshot) const
{
  j = String();
  return streamStoredSessionJson(id, appendTextChunk, &j, snapshot);
}

bool DryerController::streamSessionCsv(uint32_t id, TextChunkSink sink, void *context) const
{
  if (!sink) return false;
  String csv;
  if (!csv.reserve(2048)) return false;
  const auto flush = [&]() {
    if (csv.isEmpty()) return true;
    if (!sink(context, csv)) return false;
    csv.remove(0);
    return true;
  };
  csv = F("elapsed_s,temperature_c,humidity_rh,absolute_humidity_g_m3,dew_point_c,moisture_trend_g_m3_h,drying_state,heater_duty,raw_temperature_adc,raw_humidity_adc\n");
  if (!id)
  {
    if (!sampleCount_) return false;
    for (size_t i = 0; i < sampleCount_; ++i)
    {
      appendSampleCsv(csv, samples_[i]);
      if (csv.length() >= 1536 && !flush()) return false;
    }
    return flush();
  }
  StoredSessionHeader header{};
  uint8_t slot = 0;
  if (!sessionStorageReady_ || !findStoredSession(id, header, slot))
    return false;
  File validation = LittleFS.open(storedSessionPath(slot), FILE_READ);
  if (!validation || !validation.seek(sizeof(header)))
    return false;
  uint32_t validationHash = 2166136261u;
  for (uint16_t i = 0; i < header.sampleCount; ++i)
  {
    HistorySample sample{};
    if (validation.read(reinterpret_cast<uint8_t *>(&sample), sizeof(sample)) != sizeof(sample))
      return false;
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(&sample);
    for (size_t b = 0; b < sizeof(sample); ++b) { validationHash ^= bytes[b]; validationHash *= 16777619u; }
  }
  validation.close();
  if (validationHash != header.samplesChecksum) return false;
  File file = LittleFS.open(storedSessionPath(slot), FILE_READ);
  if (!file || !file.seek(sizeof(header))) return false;
  uint32_t hash = 2166136261u;
  for (uint16_t i = 0; i < header.sampleCount; ++i)
  {
    HistorySample sample{};
    if (file.read(reinterpret_cast<uint8_t *>(&sample), sizeof(sample)) != sizeof(sample))
      return false;
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(&sample);
    for (size_t b = 0; b < sizeof(sample); ++b) { hash ^= bytes[b]; hash *= 16777619u; }
    appendSampleCsv(csv, sample);
    if (csv.length() >= 1536 && !flush()) return false;
  }
  return hash == header.samplesChecksum && flush();
}

bool DryerController::sessionCsv(uint32_t id, String &csv) const
{
  csv = String();
  return streamSessionCsv(id, appendTextChunk, &csv);
}

String DryerController::latestSampleJson() const
{
  if (!sampleCount_)
    return F("null");
  String j;
  j.reserve(128);
  appendSampleJson(j, samples_[sampleCount_ - 1]);
  return j;
}

void DryerController::mark(runs::Event kind, int value)
{
  timeline_.add((millis() - sessionStartedMs_) / 1000UL, kind, value);
}

bool DryerController::pauseDrying()
{
  if (mode_ != ControllerMode::Drying) return false;
  mode_ = ControllerMode::Paused;
  resetPid();
  beginFanCooldown(millis());
  smartDryStableSinceMs_ = 0;
  mark(runs::Pause);
  ++revision_;
  return true;
}

bool DryerController::resumeDrying()
{
  if (mode_ != ControllerMode::Paused || temperatureTenthsC_ >= 780 || safetyActiveMask()) return false;
  // Reuse every normal heating interlock without creating another session.
  mode_ = ControllerMode::Standby;
  if (!canStartHeating()) { mode_ = ControllerMode::Paused; return false; }
  mode_ = ControllerMode::Drying;
  recentCount_ = 0;
  lastSecondMs_ = millis();
  mark(runs::Resume);
  ++revision_;
  return true;
}

bool DryerController::discardRecovery()
{
  if (!recovery_.valid) return false;
  recovery_ = {};
  ++revision_;
  return true;
}

bool DryerController::recoverDrying()
{
  if (mode_ != ControllerMode::Standby || !recovery_.usable() || safetyActiveMask() ||
      settings_.scheduledStartEpoch || temperatureTenthsC_ >= 780) return false;
  auto saved = recovery_;
  const auto previous = settings_;
  const auto oldTarget = targetC_, oldDuration = durationHours_, oldLed = ledMode_;
  recovery_ = {};
  settings_.activeProfile = saved.profile;
  applyProfile();
  targetC_ = saved.target;
  durationHours_ = saved.hours;
  if (!start(false)) {
    settings_ = previous;
    targetC_ = oldTarget; durationHours_ = oldDuration; ledMode_ = oldLed;
    recovery_ = saved;
    return false;
  }
  remainingSeconds_ = saved.remaining;
  mark(runs::Recovered);
  return true;
}

void DryerController::checkpoint(SemaphoreHandle_t mutex)
{
  const uint32_t now = millis();
  xSemaphoreTakeRecursive(mutex, portMAX_DELAY);
  const uint32_t rev = revision_;
  if ((rev == writtenRevision_ && (!runtimeChanged_ || now - lastCheckpointMs_ < 300000UL)) ||
      (checkpointError_ && now - retryAt_ < 10000UL)) {
    xSemaphoreGiveRecursive(mutex);
    return;
  }
  runs::Record snapshot = lifetime_;
  snapshot.run = recovery_;
  if (mode_ == ControllerMode::Drying || mode_ == ControllerMode::Paused)
    snapshot.run = {remainingSeconds_, activeSeconds_, targetC_, settings_.activeProfile, durationHours_, 1};
  runtimeChanged_ = false;
  xSemaphoreGiveRecursive(mutex);
  snapshot.checksum = checksumBytes(reinterpret_cast<const uint8_t *>(&snapshot), offsetof(runs::Record, checksum));
  Preferences store;
  bool ok = store.begin("sunlu-control", false) &&
      store.putBytes("runtime-v1", &snapshot, sizeof(snapshot)) == sizeof(snapshot);
  store.end();
  xSemaphoreTakeRecursive(mutex, portMAX_DELAY);
  if (ok) { writtenRevision_ = rev; lastCheckpointMs_ = now; }
  else { runtimeChanged_ = true; retryAt_ = now; }
  checkpointError_ = !ok;
  xSemaphoreGiveRecursive(mutex);
}

void DryerController::appendRunStatus(String &j) const
{
  j += F(",\"active_s\":"); j += activeSeconds_;
  j += F(",\"checkpoint_error\":"); j += checkpointError_ ? "true" : "false";
  j += F(",\"recovery\":");
  if (recovery_.usable()) {
    j += F("{\"profile\":"); j += recovery_.profile;
    j += F(",\"target_c\":"); j += recovery_.target;
    j += F(",\"remaining_s\":"); j += recovery_.remaining;
    j += F(",\"active_s\":"); j += recovery_.active;
    j += '}';
  } else j += F("null");
  j += F(",\"lifetime\":{\"drying_s\":"); j += lifetime_.drying;
  j += F(",\"fan_s\":"); j += lifetime_.fan;
  j += F(",\"heater_s\":"); j += static_cast<uint32_t>(lifetime_.dutySeconds / 255);
  j += F(",\"completed\":"); j += lifetime_.completed;
  j += F(",\"warmup_s\":");
  if (lifetime_.warmCount) j += lifetime_.warmSeconds / lifetime_.warmCount;
  else j += F("null");
  j += F(",\"profiles\":[");
  for (unsigned i=0; i<kProfileCount; ++i) { if (i) j += ','; j += lifetime_.byProfile[i]; }
  j += F("]}");
  appendEvents(j, timeline_);
}
