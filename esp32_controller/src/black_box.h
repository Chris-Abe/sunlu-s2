#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "black_box_detector.h"

struct BlackBoxSnapshot
{
  uint32_t epoch = 0;
  uint32_t espUptimeSeconds = 0;
  uint32_t spiTransactions = 0;
  uint32_t spiResponseCrcErrors = 0;
  uint32_t spiSequenceErrors = 0;
  uint32_t gapsOver100Ms = 0;
  uint32_t gapsOver250Ms = 0;
  uint32_t gapsOver1500Ms = 0;
  uint32_t maxSpiGapMs = 0;
  uint32_t sseReadTimeouts = 0;
  uint32_t sseWriteTimeouts = 0;
  uint32_t wifiReconnectAttempts = 0;
  uint32_t safetySequence = 0;
  uint16_t sn8UptimeSeconds = 0;
  uint16_t sn8LinkAgeMs = 0;
  uint16_t ledWord = 0xFFFF;
  uint16_t commandedLedWord = 0xFFFF;
  int16_t temperatureTenthsC = 0;
  int16_t wifiRssi = -127;
  uint8_t humidityRh = 0;
  uint8_t targetC = 0;
  uint8_t heaterDuty = 0;
  uint8_t commandedHeaterDuty = 0;
  uint8_t sn8Fault = 0;
  uint8_t sn8CrcErrors = 0;
  uint8_t sn8FrameAborts = 0;
  uint8_t mode = 0;
  uint8_t flags = 0;
  uint8_t outputMismatchMask = 0;
  uint8_t resetReason = 0;
};

enum BlackBoxSnapshotFlag : uint8_t
{
  BlackBoxSn8Online = 0x01,
  BlackBoxWifiConnected = 0x02,
  BlackBoxFan = 0x04,
  BlackBoxCommandedFan = 0x08,
  BlackBoxSafetyWarning = 0x10,
  BlackBoxResponseValid = 0x20
};

enum BlackBoxOutputMismatch : uint8_t
{
  BlackBoxHeaterMismatch = 0x01,
  BlackBoxFanMismatch = 0x02,
  BlackBoxLedMismatch = 0x04
};

class BlackBoxRecorder
{
 public:
  static constexpr size_t kContextCount = 4;
  static constexpr size_t kRecordCount = 16;

  void begin();
  void observe(const BlackBoxSnapshot &snapshot);
  void process(uint32_t nowMs);
  String json() const;
  void appendPrometheus(String &text) const;

  static const char *eventName(black_box::Event event);

 private:
  struct PendingRecord
  {
    black_box::Event event = black_box::Event::Boot;
    uint32_t delta = 0;
    BlackBoxSnapshot snapshot{};
    BlackBoxSnapshot context[kContextCount]{};
    uint8_t contextCount = 0;
  };

  struct Record
  {
    uint32_t sequence = 0;
    black_box::Event event = black_box::Event::Boot;
    uint8_t contextCount = 0;
    uint16_t reserved = 0;
    uint32_t delta = 0;
    BlackBoxSnapshot snapshot{};
    BlackBoxSnapshot context[kContextCount]{};
  };

  struct StoredRecords
  {
    uint32_t magic = 0;
    uint16_t version = 0;
    uint16_t count = 0;
    uint32_t sequence = 0;
    uint32_t totalEvents[black_box::kEventCount]{};
    Record records[kRecordCount]{};
    uint32_t checksum = 0;
  };

  void enqueue(black_box::Event event, uint32_t delta,
               const BlackBoxSnapshot &snapshot);
  void add(const PendingRecord &pending);
  void persist();
  static void appendSnapshotJson(String &json, const BlackBoxSnapshot &snapshot);
  static uint32_t checksum(const StoredRecords &records);
  static bool rateLimited(black_box::Event event);

  QueueHandle_t queue_ = nullptr;
  black_box::Detector detector_;
  StoredRecords stored_{};
  BlackBoxSnapshot context_[kContextCount]{};
  size_t contextCount_ = 0;
  size_t contextNext_ = 0;
  uint32_t lastContextMs_ = 0;
  bool contextStarted_ = false;
  uint32_t lastPersistMs_ = 0;
  uint32_t lastQueuedUptime_[black_box::kEventCount]{};
  uint32_t queuedEventMask_ = 0;
  volatile uint32_t droppedEvents_ = 0;
  bool dirty_ = false;
};
