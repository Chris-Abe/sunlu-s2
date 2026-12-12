#pragma once

#include <Arduino.h>
#include <SPI.h>

struct Sn8Telemetry {
  bool online = false;
  uint32_t receivedAtMs = 0;
  uint16_t rawTemperatureAdc = 0;
  uint16_t rawHumidityAdc = 0;
  uint16_t sn8UptimeSeconds = 0;
  uint16_t ledWord = 0xFFFF;
  uint8_t state = 0;
  uint8_t flags = 0;
  uint8_t safetyTemperatureC = 0;
  uint8_t localHumidityRh = 0;
  uint8_t heaterDuty = 0;
  uint8_t faultCode = 0;
  uint8_t linkAge100ms = 255;
  uint8_t rawButtons = 0;
  uint8_t buttonCounts[4] = {0, 0, 0, 0};
  uint8_t outputFlags = 0;
  uint8_t safetyTargetC = 50;
  uint8_t displayedC = 0;
  uint8_t displaySleep = 1;
  uint8_t selectedField = 5;
  uint8_t processResult = 0;
  uint8_t sn8CrcErrors = 0;
  uint8_t sn8FrameAborts = 0;
  uint8_t lastResponse[4] = {0, 0, 0, 0};
  uint8_t lastResponseCrc = 0;
  uint8_t lastComputedCrc = 0;
  bool misoIdleHigh = false;
  uint32_t responseCrcErrors = 0;
  uint32_t sequenceErrors = 0;
  uint32_t transactions = 0;
};

struct Sn8Outputs {
  uint8_t heaterDuty = 0;
  bool fan = false;
  bool backlight = false;
  bool active = false;
  uint16_t ledWord = 0xFFFF;
  uint8_t safetyTargetC = 50;
};

struct Sn8UiModel {
  uint8_t displayedC = 20;
  uint8_t humidityRh = 0;
  uint8_t targetC = 50;
  uint8_t hours = 0;
  uint8_t minutes = 0;
  uint8_t seconds = 0;
  uint8_t material = 0;
  bool fahrenheit = false;
  bool closeMode = false;
  bool displaySleep = true;
  bool targetReached = false;
  uint8_t selectedField = 5;
  uint8_t ledMode = 0;
};

class Sn8Link {
 public:
  static constexpr uint8_t kCsGpio = 10;
  static constexpr uint8_t kClockGpio = 11;
  static constexpr uint8_t kMisoGpio = 12;
  static constexpr uint8_t kMosiGpio = 13;
  static constexpr uint32_t kClockHz = 100000;
  static constexpr size_t kFrameBytes = 32;

  void begin();
  void end();
  bool active() const { return active_; }
  void setOutputs(const Sn8Outputs &outputs) { outputs_ = outputs; }
  void setUi(const Sn8UiModel &ui) { ui_ = ui; }
  bool poll();
  bool beep(uint8_t pulses = 1);
  bool clearFault();
  bool requestStatus() { return poll(); }
  const Sn8Telemetry &telemetry() const { return telemetry_; }

 private:
  void buildProcessImage(uint8_t sequence, uint8_t *frame) const;
  bool consumeResponse(const uint8_t *frame, uint8_t expectedAck,
                       bool requireAcknowledgement);
  static uint8_t crc8(const uint8_t *data, size_t length);

  SPIClass spi_{FSPI};
  Sn8Outputs outputs_;
  Sn8UiModel ui_;
  Sn8Telemetry telemetry_;
  bool active_ = false;
  bool havePreviousSequence_ = false;
  uint8_t nextSequence_ = 0;
  uint8_t previousSequence_ = 0;
  uint8_t beepEventSequence_ = 0;
  uint8_t beepPulses_ = 0;
  uint8_t controlEventSequence_ = 0;
  uint8_t controlFlags_ = 0;
};
