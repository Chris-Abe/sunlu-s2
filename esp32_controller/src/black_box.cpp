#include "black_box.h"

#include <cstddef>
#include <cstring>
#include <LittleFS.h>
#include <Preferences.h>

namespace
{
constexpr uint32_t kMagic = 0x53324242;
constexpr uint16_t kVersion = 1;
constexpr uint32_t kContextIntervalMs = 10000;
constexpr uint32_t kPersistIntervalMs = 2000;
constexpr uint32_t kEventCooldownSeconds = 60;
constexpr char kStoragePath[] = "/black-box.bin";
constexpr char kTemporaryPath[] = "/black-box.tmp";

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

}

bool BlackBoxRecorder::rateLimited(black_box::Event event)
{
  switch (event)
  {
  case black_box::Event::ControlGap100:
  case black_box::Event::ControlGap250:
  case black_box::Event::ControlGap1500:
  case black_box::Event::SpiResponseCrc:
  case black_box::Event::SpiSequence:
  case black_box::Event::Sn8Crc:
  case black_box::Event::Sn8FrameAbort:
  case black_box::Event::SseReadTimeout:
  case black_box::Event::SseWriteTimeout:
  case black_box::Event::OutputMismatch:
    return true;
  default:
    return false;
  }
}

uint32_t BlackBoxRecorder::checksum(const StoredRecords &records)
{
  return checksumBytes(reinterpret_cast<const uint8_t *>(&records),
                       offsetof(StoredRecords, checksum));
}

const char *BlackBoxRecorder::eventName(black_box::Event event)
{
  switch (event)
  {
  case black_box::Event::Boot: return "boot";
  case black_box::Event::WifiLost: return "wifi-lost";
  case black_box::Event::WifiRecovered: return "wifi-recovered";
  case black_box::Event::Sn8LinkLost: return "sn8-link-lost";
  case black_box::Event::Sn8LinkRecovered: return "sn8-link-recovered";
  case black_box::Event::Sn8Restart: return "sn8-restart";
  case black_box::Event::ControlGap100: return "control-gap-100ms";
  case black_box::Event::ControlGap250: return "control-gap-250ms";
  case black_box::Event::ControlGap1500: return "control-gap-1500ms";
  case black_box::Event::SpiResponseCrc: return "spi-response-crc";
  case black_box::Event::SpiSequence: return "spi-sequence";
  case black_box::Event::Sn8Crc: return "sn8-crc";
  case black_box::Event::Sn8FrameAbort: return "sn8-frame-abort";
  case black_box::Event::SseReadTimeout: return "sse-read-timeout";
  case black_box::Event::SseWriteTimeout: return "sse-write-timeout";
  case black_box::Event::OutputMismatch: return "output-mismatch";
  case black_box::Event::SafetyWarning: return "safety-warning";
  case black_box::Event::Count: break;
  }
  return "unknown";
}

void BlackBoxRecorder::begin()
{
  queue_ = xQueueCreate(8, sizeof(PendingRecord));
  size_t read = 0;
  bool loadedFromLegacy = false;
  File file = LittleFS.open(kStoragePath, FILE_READ);
  if (file && file.size() == sizeof(stored_))
    read = file.read(reinterpret_cast<uint8_t *>(&stored_), sizeof(stored_));
  if (file) file.close();

  // Migrate the original NVS blob once, then release its space for compact
  // settings, summaries, and session insights.
  Preferences legacy;
  if (read != sizeof(stored_) && legacy.begin("sunlu-blackbox", false))
  {
    read = legacy.getBytes("events", &stored_, sizeof(stored_));
    loadedFromLegacy = read == sizeof(stored_);
    legacy.end();
  }
  if (read == sizeof(stored_) && stored_.magic == kMagic &&
      stored_.version == kVersion && stored_.count <= kRecordCount &&
      stored_.checksum == checksum(stored_))
  {
    if (loadedFromLegacy) persist();
  }
  else
  {
    memset(&stored_, 0, sizeof(stored_));
    stored_.magic = kMagic;
    stored_.version = kVersion;
  }
  File migrated = LittleFS.open(kStoragePath, FILE_READ);
  const bool safelyStored = migrated && migrated.size() == sizeof(stored_);
  if (migrated) migrated.close();
  if (safelyStored && legacy.begin("sunlu-blackbox", false))
  {
    legacy.clear();
    legacy.end();
  }
}

void BlackBoxRecorder::enqueue(black_box::Event event, uint32_t delta,
                               const BlackBoxSnapshot &snapshot)
{
  if (!queue_)
    return;
  const size_t eventIndex = static_cast<size_t>(event);
  const uint32_t mask = black_box::eventMask(event);
  if (rateLimited(event) && (queuedEventMask_ & mask) &&
      snapshot.espUptimeSeconds - lastQueuedUptime_[eventIndex] <
          kEventCooldownSeconds)
    return;
  queuedEventMask_ |= mask;
  lastQueuedUptime_[eventIndex] = snapshot.espUptimeSeconds;
  PendingRecord pending;
  pending.event = event;
  pending.delta = delta;
  pending.snapshot = snapshot;
  pending.contextCount = static_cast<uint8_t>(contextCount_);
  const size_t oldest = contextCount_ == kContextCount ? contextNext_ : 0;
  for (size_t i = 0; i < contextCount_; ++i)
    pending.context[i] = context_[(oldest + i) % kContextCount];
  if (xQueueSend(queue_, &pending, 0) != pdTRUE)
    ++droppedEvents_;
}

void BlackBoxRecorder::observe(const BlackBoxSnapshot &snapshot)
{
  if (!contextStarted_ || snapshot.espUptimeSeconds * 1000UL - lastContextMs_ >=
                              kContextIntervalMs)
  {
    context_[contextNext_] = snapshot;
    contextNext_ = (contextNext_ + 1) % kContextCount;
    if (contextCount_ < kContextCount)
      ++contextCount_;
    lastContextMs_ = snapshot.espUptimeSeconds * 1000UL;
    contextStarted_ = true;
  }

  black_box::State state;
  state.wifiConnected = snapshot.flags & BlackBoxWifiConnected;
  state.sn8Online = snapshot.flags & BlackBoxSn8Online;
  state.responseValid = snapshot.flags & BlackBoxResponseValid;
  state.sn8UptimeSeconds = snapshot.sn8UptimeSeconds;
  state.gapsOver100Ms = snapshot.gapsOver100Ms;
  state.gapsOver250Ms = snapshot.gapsOver250Ms;
  state.gapsOver1500Ms = snapshot.gapsOver1500Ms;
  state.spiResponseCrcErrors = snapshot.spiResponseCrcErrors;
  state.spiSequenceErrors = snapshot.spiSequenceErrors;
  state.sn8CrcErrors = snapshot.sn8CrcErrors;
  state.sn8FrameAborts = snapshot.sn8FrameAborts;
  state.sseReadTimeouts = snapshot.sseReadTimeouts;
  state.sseWriteTimeouts = snapshot.sseWriteTimeouts;
  state.safetySequence = snapshot.safetySequence;
  state.outputMismatchMask = snapshot.outputMismatchMask;
  const black_box::Update update = detector_.update(state);
  for (size_t i = 0; i < black_box::kEventCount; ++i)
  {
    const auto event = static_cast<black_box::Event>(i);
    if (update.mask & black_box::eventMask(event))
      enqueue(event, update.delta[i], snapshot);
  }
}

void BlackBoxRecorder::add(const PendingRecord &pending)
{
  if (stored_.count)
    memmove(&stored_.records[1], &stored_.records[0],
            min<size_t>(stored_.count, kRecordCount - 1) * sizeof(Record));
  Record &record = stored_.records[0];
  record = Record{};
  record.sequence = ++stored_.sequence;
  record.event = pending.event;
  record.delta = pending.delta;
  record.snapshot = pending.snapshot;
  record.contextCount = pending.contextCount;
  memcpy(record.context, pending.context,
         pending.contextCount * sizeof(BlackBoxSnapshot));
  if (stored_.count < kRecordCount)
    ++stored_.count;
  const size_t index = static_cast<size_t>(pending.event);
  const uint32_t totalDelta = pending.event == black_box::Event::OutputMismatch
                                  ? 1
                                  : pending.delta ? pending.delta : 1;
  stored_.totalEvents[index] += totalDelta;
  dirty_ = true;
}

void BlackBoxRecorder::persist()
{
  stored_.checksum = checksum(stored_);
  LittleFS.remove(kTemporaryPath);
  File file = LittleFS.open(kTemporaryPath, FILE_WRITE);
  const bool written = file &&
      file.write(reinterpret_cast<const uint8_t *>(&stored_), sizeof(stored_)) == sizeof(stored_);
  if (file)
  {
    file.flush();
    file.close();
  }
  if (!written)
  {
    LittleFS.remove(kTemporaryPath);
    return;
  }
  LittleFS.remove(kStoragePath);
  if (LittleFS.rename(kTemporaryPath, kStoragePath)) dirty_ = false;
}

void BlackBoxRecorder::process(uint32_t nowMs)
{
  if (!queue_)
    return;
  PendingRecord pending;
  while (xQueueReceive(queue_, &pending, 0) == pdTRUE)
    add(pending);
  if (dirty_ && (!lastPersistMs_ || nowMs - lastPersistMs_ >= kPersistIntervalMs))
  {
    lastPersistMs_ = nowMs;
    persist();
  }
}

void BlackBoxRecorder::appendSnapshotJson(String &json,
                                          const BlackBoxSnapshot &snapshot)
{
  json += F("{\"epoch\":"); json += snapshot.epoch;
  json += F(",\"esp_uptime_s\":"); json += snapshot.espUptimeSeconds;
  json += F(",\"temperature_c\":"); json += snapshot.temperatureTenthsC / 10.0f;
  json += F(",\"humidity_rh\":"); json += snapshot.humidityRh;
  json += F(",\"target_c\":"); json += snapshot.targetC;
  json += F(",\"mode\":"); json += snapshot.mode;
  json += F(",\"wifi_connected\":"); json += (snapshot.flags & BlackBoxWifiConnected) ? "true" : "false";
  json += F(",\"wifi_rssi\":"); json += snapshot.wifiRssi;
  json += F(",\"sn8_online\":"); json += (snapshot.flags & BlackBoxSn8Online) ? "true" : "false";
  json += F(",\"sn8_uptime_s\":"); json += snapshot.sn8UptimeSeconds;
  json += F(",\"sn8_link_age_ms\":"); json += snapshot.sn8LinkAgeMs;
  json += F(",\"sn8_fault\":"); json += snapshot.sn8Fault;
  json += F(",\"heater_duty\":"); json += snapshot.heaterDuty;
  json += F(",\"commanded_heater_duty\":"); json += snapshot.commandedHeaterDuty;
  json += F(",\"fan\":"); json += (snapshot.flags & BlackBoxFan) ? "true" : "false";
  json += F(",\"commanded_fan\":"); json += (snapshot.flags & BlackBoxCommandedFan) ? "true" : "false";
  json += F(",\"led_word\":"); json += snapshot.ledWord;
  json += F(",\"commanded_led_word\":"); json += snapshot.commandedLedWord;
  json += F(",\"output_mismatch_mask\":"); json += snapshot.outputMismatchMask;
  json += F(",\"spi_transactions\":"); json += snapshot.spiTransactions;
  json += F(",\"spi_response_crc_errors\":"); json += snapshot.spiResponseCrcErrors;
  json += F(",\"spi_sequence_errors\":"); json += snapshot.spiSequenceErrors;
  json += F(",\"sn8_crc_errors\":"); json += snapshot.sn8CrcErrors;
  json += F(",\"sn8_frame_aborts\":"); json += snapshot.sn8FrameAborts;
  json += F(",\"max_spi_gap_ms\":"); json += snapshot.maxSpiGapMs;
  json += F(",\"gaps_over_100ms\":"); json += snapshot.gapsOver100Ms;
  json += F(",\"gaps_over_250ms\":"); json += snapshot.gapsOver250Ms;
  json += F(",\"gaps_over_1500ms\":"); json += snapshot.gapsOver1500Ms;
  json += F(",\"sse_read_timeouts\":"); json += snapshot.sseReadTimeouts;
  json += F(",\"sse_write_timeouts\":"); json += snapshot.sseWriteTimeouts;
  json += F(",\"wifi_reconnect_attempts\":"); json += snapshot.wifiReconnectAttempts;
  json += F(",\"safety_warning\":"); json += (snapshot.flags & BlackBoxSafetyWarning) ? "true" : "false";
  json += F(",\"safety_sequence\":"); json += snapshot.safetySequence;
  json += F(",\"reset_reason\":"); json += snapshot.resetReason;
  json += '}';
}

String BlackBoxRecorder::json() const
{
  String json;
  json.reserve(1024 + stored_.count * 1200);
  json += F("{\"version\":1,\"capacity\":"); json += kRecordCount;
  json += F(",\"sequence\":"); json += stored_.sequence;
  json += F(",\"dropped_events\":"); json += droppedEvents_;
  json += F(",\"totals\":{");
  for (size_t i = 0; i < black_box::kEventCount; ++i)
  {
    if (i) json += ',';
    json += '"'; json += eventName(static_cast<black_box::Event>(i)); json += F("\":");
    json += stored_.totalEvents[i];
  }
  json += F("},\"events\":[");
  for (size_t i = 0; i < stored_.count; ++i)
  {
    if (i) json += ',';
    const Record &record = stored_.records[i];
    json += F("{\"sequence\":"); json += record.sequence;
    json += F(",\"event\":\""); json += eventName(record.event); json += '"';
    json += F(",\"delta\":"); json += record.delta;
    json += F(",\"snapshot\":"); appendSnapshotJson(json, record.snapshot);
    json += F(",\"context\":[");
    for (size_t c = 0; c < record.contextCount; ++c)
    {
      if (c) json += ',';
      appendSnapshotJson(json, record.context[c]);
    }
    json += F("]}");
  }
  json += F("]}");
  return json;
}

void BlackBoxRecorder::appendPrometheus(String &text) const
{
  text += F("# HELP sunlu_s2_black_box_events_total Persistent black-box events by type.\n");
  text += F("# TYPE sunlu_s2_black_box_events_total counter\n");
  for (size_t i = 0; i < black_box::kEventCount; ++i)
  {
    text += F("sunlu_s2_black_box_events_total{event=\"");
    text += eventName(static_cast<black_box::Event>(i));
    text += F("\"} "); text += stored_.totalEvents[i]; text += '\n';
  }
  text += F("# TYPE sunlu_s2_black_box_records gauge\n");
  text += F("sunlu_s2_black_box_records "); text += stored_.count; text += '\n';
  text += F("# TYPE sunlu_s2_black_box_dropped_events_total counter\n");
  text += F("sunlu_s2_black_box_dropped_events_total "); text += droppedEvents_; text += '\n';
}
