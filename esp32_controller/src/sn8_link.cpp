#include "sn8_link.h"

namespace {
constexpr uint8_t kRequestSync = 0xA5;
constexpr uint8_t kResponseSync = 0x5A;
constexpr uint8_t kProtocolVersion = 3;
constexpr uint8_t kOutputFan = 0x01;
constexpr uint8_t kOutputBacklight = 0x02;
constexpr uint8_t kOutputActive = 0x04;
constexpr uint8_t kControlClearFault = 0x01;
}

void Sn8Link::begin() {
  end();
  // Preload idle levels before enabling the output drivers. Enabling CS with
  // its reset-default low latch can otherwise look like a short transaction
  // and increment the executor's frame-abort counter once during S3 boot.
  digitalWrite(kCsGpio, HIGH);
  pinMode(kCsGpio, OUTPUT);
  digitalWrite(kClockGpio, LOW);
  pinMode(kClockGpio, OUTPUT);
  digitalWrite(kMosiGpio, LOW);
  pinMode(kMosiGpio, OUTPUT);
  pinMode(kMisoGpio, INPUT);
  spi_.begin(kClockGpio, kMisoGpio, kMosiGpio, kCsGpio);
  havePreviousSequence_ = false;
  telemetry_.online = false;
  active_ = true;
}

void Sn8Link::end() {
  if (active_) spi_.end();
  pinMode(kCsGpio, INPUT);
  pinMode(kClockGpio, INPUT);
  pinMode(kMisoGpio, INPUT);
  pinMode(kMosiGpio, INPUT);
  active_ = false;
  telemetry_.online = false;
  havePreviousSequence_ = false;
}

uint8_t Sn8Link::crc8(const uint8_t *data, size_t length) {
  uint8_t crc = 0;
  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x07)
                         : static_cast<uint8_t>(crc << 1);
    }
  }
  return crc;
}

void Sn8Link::buildProcessImage(uint8_t sequence, uint8_t *frame) const {
  memset(frame, 0, kFrameBytes);
  frame[0] = kRequestSync;
  frame[1] = kProtocolVersion;
  frame[2] = sequence;
  frame[3] = 0;
  frame[4] = outputs_.heaterDuty;
  frame[5] = static_cast<uint8_t>((outputs_.fan ? kOutputFan : 0) |
                                  (outputs_.backlight ? kOutputBacklight : 0) |
                                  (outputs_.active ? kOutputActive : 0));
  frame[6] = static_cast<uint8_t>(outputs_.ledWord);
  frame[7] = static_cast<uint8_t>(outputs_.ledWord >> 8);
  frame[8] = outputs_.safetyTargetC;
  frame[9] = ui_.displayedC;
  frame[10] = ui_.humidityRh;
  frame[11] = ui_.targetC;
  frame[12] = ui_.hours;
  frame[13] = ui_.minutes;
  frame[14] = ui_.seconds;
  frame[15] = ui_.material;
  frame[16] = static_cast<uint8_t>((ui_.fahrenheit ? 0x01 : 0) |
                                   (ui_.closeMode ? 0x02 : 0) |
                                   (ui_.displaySleep ? 0x04 : 0) |
                                   (ui_.targetReached ? 0x08 : 0));
  frame[17] = ui_.selectedField;
  frame[18] = beepEventSequence_;
  frame[19] = beepPulses_;
  frame[20] = controlEventSequence_;
  frame[21] = controlFlags_;
  frame[22] = ui_.ledMode;
  frame[kFrameBytes - 1] = crc8(frame, kFrameBytes - 1);
}

bool Sn8Link::consumeResponse(const uint8_t *response, uint8_t expectedAck,
                              bool requireAcknowledgement) {
  if (response[0] != kResponseSync || response[1] != kProtocolVersion ||
      crc8(response, kFrameBytes - 1) != response[kFrameBytes - 1]) {
    ++telemetry_.responseCrcErrors;
    return false;
  }
  if (requireAcknowledgement && response[2] != expectedAck) {
    ++telemetry_.sequenceErrors;
    return false;
  }

  telemetry_.online = requireAcknowledgement;
  telemetry_.receivedAtMs = millis();
  telemetry_.state = response[3];
  telemetry_.flags = response[4];
  telemetry_.rawTemperatureAdc = static_cast<uint16_t>(response[5]) |
                                 (static_cast<uint16_t>(response[6]) << 8);
  telemetry_.rawHumidityAdc = static_cast<uint16_t>(response[7]) |
                              (static_cast<uint16_t>(response[8]) << 8);
  telemetry_.safetyTemperatureC = response[9];
  telemetry_.localHumidityRh = response[10];
  telemetry_.heaterDuty = response[11];
  telemetry_.faultCode = response[12];
  telemetry_.linkAge100ms = response[13];
  telemetry_.rawButtons = response[14];
  for (size_t i = 0; i < 4; ++i) telemetry_.buttonCounts[i] = response[15 + i];
  telemetry_.outputFlags = response[19];
  telemetry_.ledWord = static_cast<uint16_t>(response[20]) |
                       (static_cast<uint16_t>(response[21]) << 8);
  telemetry_.sn8UptimeSeconds = static_cast<uint16_t>(response[22]) |
                                (static_cast<uint16_t>(response[23]) << 8);
  telemetry_.safetyTargetC = response[24];
  telemetry_.displayedC = response[25];
  telemetry_.displaySleep = response[26];
  telemetry_.selectedField = response[27];
  telemetry_.processResult = response[28];
  telemetry_.sn8CrcErrors = response[29];
  telemetry_.sn8FrameAborts = response[30];
  return true;
}

bool Sn8Link::poll() {
  if (!active_) return false;
  uint8_t transmit[kFrameBytes];
  uint8_t receive[kFrameBytes] = {};
  const uint8_t sequence = ++nextSequence_;
  buildProcessImage(sequence, transmit);
  telemetry_.misoIdleHigh = digitalRead(kMisoGpio) != LOW;

  spi_.beginTransaction(SPISettings(kClockHz, MSBFIRST, SPI_MODE0));
  digitalWrite(kCsGpio, LOW);
  delayMicroseconds(30);  // Give the SN8 INT1 ISR time to present response bit 7.
  spi_.transferBytes(transmit, receive, kFrameBytes);
  delayMicroseconds(2);
  digitalWrite(kCsGpio, HIGH);
  spi_.endTransaction();
  ++telemetry_.transactions;
  for (size_t i = 0; i < 4; ++i) telemetry_.lastResponse[i] = receive[i];
  telemetry_.lastResponseCrc = receive[kFrameBytes - 1];
  telemetry_.lastComputedCrc = crc8(receive, kFrameBytes - 1);

  const bool valid = consumeResponse(receive, previousSequence_, havePreviousSequence_);
  previousSequence_ = sequence;
  havePreviousSequence_ = true;
  if (!valid && millis() - telemetry_.receivedAtMs > 250) telemetry_.online = false;
  return valid && telemetry_.online;
}

bool Sn8Link::beep(uint8_t pulses) {
  if (!active_ || pulses == 0 || pulses > 6) return false;
  beepPulses_ = pulses;
  ++beepEventSequence_;
  return true;
}

bool Sn8Link::clearFault() {
  if (!active_) return false;
  controlFlags_ = kControlClearFault;
  ++controlEventSequence_;
  return true;
}
