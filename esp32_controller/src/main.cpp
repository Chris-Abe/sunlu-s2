#include <Arduino.h>
#include <ArduinoOTA.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_system.h>
#include <esp_ota_ops.h>
#include <time.h>
#include <lwip/sockets.h>
#include <cerrno>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "network_deadline.h"

#include "black_box.h"
#include "controller.h"
#include "led_patterns.h"
#include "mqtt_manager.h"
#include "ota_recovery.h"
#include "sn8_link.h"
#include "web_ui.h"

// The Arduino core otherwise confirms a new image before setup() runs. Keep
// ESP-IDF's native rollback state pending until the live dryer passes its own
// Wi-Fi, Web, and SN8-link health window.
extern "C" bool verifyRollbackLater() { return true; }

#if __has_include("local_secrets.h")
#include "local_secrets.h"
#endif
#ifndef SUNLU_INITIAL_OTA_PASSWORD
#define SUNLU_INITIAL_OTA_PASSWORD ""
#endif

namespace
{
  constexpr char kHostname[] = "sunlu-s2-s3";
  constexpr char kSetupPrefix[] = "SUNLU-S2-S3-Setup";
  constexpr uint32_t kWifiTimeoutMs = 15000;
  constexpr uint32_t kProcessIntervalMs = 20;
  constexpr uint32_t kSseIntervalMs = 1000;

  Preferences systemPreferences;
  DNSServer dnsServer;
  WebServer webServer(80);
  WiFiServer sseServer(81);
  struct SseConnection {
    WiFiClient client;
    String pending;
    size_t sent = 0;
    uint32_t progressMs = 0;
    uint32_t sendingGeneration = 0;
    uint32_t desiredGeneration = 0;
  };
  constexpr size_t kSseClients = 4;
  SseConnection sseConnections[kSseClients];
  Sn8Link sn8Link;
  DryerController controller;
  MqttManager mqttManager;
  OtaRecovery otaRecovery;
  BlackBoxRecorder blackBoxRecorder;

  String wifiSsid;
  String wifiPassword;
  String otaPassword;
  String apiToken;
  String commandKey;
  char buildId[17]{};
  bool setupPortalActive = false;
  bool otaActive = false;
  bool controlServerReady = false;
  uint32_t bootMs = 0;
  uint32_t lastProcessMs = 0;
  uint32_t lastSseMs = 0;
  String latestSseEvent;
  uint32_t latestSseGeneration = 0;
  WiFiClient sseCandidate;
  network_deadline::RequestHead sseHead;
  uint32_t sseAcceptedConnections = 0;
  uint32_t sseReadTimeouts = 0;
  uint32_t sseWriteTimeouts = 0;
  uint32_t wifiReconnectAttempts = 0;
  uint32_t nextWifiRetryMs = 0;
  uint32_t wifiRetryMs = 5000;
  bool wifiWasConnected = true;
  volatile bool observedWifiConnected = false;
  volatile int16_t observedWifiRssi = -127;

  SemaphoreHandle_t runtimeMutex = nullptr;
  TaskHandle_t controlTaskHandle = nullptr;
  bool controlPaused = false; // Guarded by runtimeMutex, including OTA callbacks.
  uint32_t maxSpiGapMs = 0;
  uint32_t spiGapsOver100Ms = 0;
  uint32_t spiGapsOver250Ms = 0;
  uint32_t spiGapsOver1500Ms = 0;
  uint32_t controlStackFreeBytes = 0;
  Sn8Outputs previousProcessOutputs{};
  bool havePreviousProcessOutputs = false;

  struct RuntimeGuard {
    RuntimeGuard() { xSemaphoreTakeRecursive(runtimeMutex, portMAX_DELAY); }
    ~RuntimeGuard() { xSemaphoreGiveRecursive(runtimeMutex); }
    RuntimeGuard(const RuntimeGuard &) = delete;
    RuntimeGuard &operator=(const RuntimeGuard &) = delete;
  };

  // Only use inside dispatchControllerRequest's single outer guard.
  struct RuntimeRelease {
    RuntimeRelease() { xSemaphoreGiveRecursive(runtimeMutex); }
    ~RuntimeRelease() { xSemaphoreTakeRecursive(runtimeMutex, portMAX_DELAY); }
  };

  // HTTP parsing and socket sends stay on Arduino's network loop. Handlers
  // only hold the controller mutex while taking snapshots/applying commands.
  String responseBody;
  String responseType;
  int responseStatus = 0;
  bool restartAfterResponse = false;

  void dispatchControllerRequest(void (*handler)()) {
    responseBody = String();
    responseType = "application/json";
    responseStatus = 0;
    {
      RuntimeGuard guard;
      handler();
    }
    if (responseStatus) {
      webServer.sendHeader("Cache-Control", "no-store");
      webServer.send(responseStatus, responseType, responseBody);
    }
    responseBody = String();
    if (restartAfterResponse) {
      delay(250);
      RuntimeGuard guard;
      controlPaused = true;
      sn8Link.end();
      ESP.restart();
    }
  }

  String htmlEscape(const String &value)
  {
    String escaped;
    for (const char c : value)
    {
      if (c == '&')
        escaped += F("&amp;");
      else if (c == '<')
        escaped += F("&lt;");
      else if (c == '>')
        escaped += F("&gt;");
      else if (c == '"')
        escaped += F("&quot;");
      else if (c == '\'')
        escaped += F("&#39;");
      else
        escaped += c;
    }
    return escaped;
  }

  String generateToken()
  {
    char token[33];
    for (size_t i = 0; i < 4; ++i)
    {
      snprintf(token + i * 8, 9, "%08lx", static_cast<unsigned long>(esp_random()));
    }
    token[32] = '\0';
    return String(token);
  }

  void sendJson(int status, const String &json)
  {
    responseStatus = status;
    responseType = "application/json";
    responseBody = json;
  }

  struct HttpChunkContext
  {
    explicit HttpChunkContext(const char *type) : contentType(type) {}
    const char *contentType;
    String contentDisposition;
    bool started = false;
  };

  bool sendHttpChunk(void *raw, const String &chunk)
  {
    auto &context = *static_cast<HttpChunkContext *>(raw);
    if (!context.started)
    {
      webServer.setContentLength(CONTENT_LENGTH_UNKNOWN);
      webServer.sendHeader("Cache-Control", "no-store");
      if (!context.contentDisposition.isEmpty())
        webServer.sendHeader("Content-Disposition", context.contentDisposition);
      webServer.send(200, context.contentType, "");
      context.started = true;
    }
    webServer.sendContent(chunk);
    return webServer.client().connected();
  }

  bool sendHttpChunkReleased(void *raw, const String &chunk)
  {
    RuntimeRelease release;
    return sendHttpChunk(raw, chunk);
  }

  bool parseLongArg(const char *name, long minimum, long maximum, long &value)
  {
    if (!webServer.hasArg(name))
      return false;
    const String raw = webServer.arg(name);
    char *end = nullptr;
    const long parsed = strtol(raw.c_str(), &end, 10);
    if (!end || *end != '\0' || parsed < minimum || parsed > maximum)
      return false;
    value = parsed;
    return true;
  }

  bool parseFloatArg(const char *name, float minimum, float maximum, float &value)
  {
    if (!webServer.hasArg(name))
      return false;
    const String raw = webServer.arg(name);
    char *end = nullptr;
    const float parsed = strtof(raw.c_str(), &end);
    if (!end || *end != '\0' || !isfinite(parsed) || parsed < minimum || parsed > maximum)
      return false;
    value = parsed;
    return true;
  }

  bool parseUint32Arg(const char *name, uint32_t &value)
  {
    if (!webServer.hasArg(name)) return false;
    const String raw = webServer.arg(name);
    char *end = nullptr;
    const unsigned long parsed = strtoul(raw.c_str(), &end, 10);
    if (!end || *end != '\0') return false;
    value = static_cast<uint32_t>(parsed);
    return true;
  }

  bool parseCustomLedFrames(uint16_t (&frames)[kCustomLedFrameCount], uint8_t &count)
  {
    if (!webServer.hasArg("frames")) return false;
    const String raw = webServer.arg("frames");
    count = 0;
    int start = 0;
    while (start <= static_cast<int>(raw.length()))
    {
      if (count >= kCustomLedFrameCount) return false;
      int end = raw.indexOf(',', start);
      if (end < 0) end = raw.length();
      const String token = raw.substring(start, end);
      if (token.isEmpty()) return false;
      char *tail = nullptr;
      const unsigned long value = strtoul(token.c_str(), &tail, 10);
      if (!tail || *tail != '\0' || value > 0xFFFFUL) return false;
      frames[count++] = static_cast<uint16_t>(value);
      if (end == static_cast<int>(raw.length())) break;
      start = end + 1;
    }
    return count > 0;
  }

  const char *resetReasonName()
  {
    switch (esp_reset_reason())
    {
    case ESP_RST_POWERON:
      return "power-on";
    case ESP_RST_SW:
      return "software";
    case ESP_RST_PANIC:
      return "panic";
    case ESP_RST_INT_WDT:
      return "interrupt-watchdog";
    case ESP_RST_TASK_WDT:
      return "task-watchdog";
    case ESP_RST_WDT:
      return "watchdog";
    case ESP_RST_DEEPSLEEP:
      return "deep-sleep";
    case ESP_RST_BROWNOUT:
      return "brownout";
    default:
      return "other";
    }
  }

  const char *controllerModeName(ControllerMode mode)
  {
    switch (mode)
    {
    case ControllerMode::Paused: return "paused";
    case ControllerMode::Standby: return "standby";
    case ControllerMode::Drying: return "drying";
    case ControllerMode::KeepDry: return "keep-dry";
    case ControllerMode::Delayed: return "delayed";
    case ControllerMode::Autotune: return "autotune";
    case ControllerMode::Fault: return "fault";
    }
    return "unknown";
  }

  BlackBoxSnapshot makeBlackBoxSnapshot(uint32_t now, uint32_t epoch,
                                        bool responseValid,
                                        const Sn8Outputs &commanded,
                                        bool compareOutputs)
  {
    const Sn8Telemetry &t = sn8Link.telemetry();
    BlackBoxSnapshot snapshot;
    snapshot.epoch = epoch;
    snapshot.espUptimeSeconds = (now - bootMs) / 1000UL;
    snapshot.spiTransactions = t.transactions;
    snapshot.spiResponseCrcErrors = t.responseCrcErrors;
    snapshot.spiSequenceErrors = t.sequenceErrors;
    snapshot.gapsOver100Ms = spiGapsOver100Ms;
    snapshot.gapsOver250Ms = spiGapsOver250Ms;
    snapshot.gapsOver1500Ms = spiGapsOver1500Ms;
    snapshot.maxSpiGapMs = maxSpiGapMs;
    snapshot.sseReadTimeouts = sseReadTimeouts;
    snapshot.sseWriteTimeouts = sseWriteTimeouts;
    snapshot.wifiReconnectAttempts = wifiReconnectAttempts;
    snapshot.safetySequence = controller.safetyEventSequence();
    snapshot.sn8UptimeSeconds = t.sn8UptimeSeconds;
    snapshot.sn8LinkAgeMs = static_cast<uint16_t>(t.linkAge100ms) * 100U;
    snapshot.ledWord = t.ledWord;
    snapshot.commandedLedWord = commanded.ledWord;
    snapshot.temperatureTenthsC = controller.temperatureTenthsC();
    snapshot.wifiRssi = observedWifiRssi;
    snapshot.humidityRh = controller.humidityRh();
    snapshot.targetC = controller.targetC();
    snapshot.heaterDuty = t.heaterDuty;
    snapshot.commandedHeaterDuty = commanded.heaterDuty;
    snapshot.sn8Fault = t.faultCode;
    snapshot.sn8CrcErrors = t.sn8CrcErrors;
    snapshot.sn8FrameAborts = t.sn8FrameAborts;
    snapshot.mode = static_cast<uint8_t>(controller.mode());
    snapshot.resetReason = static_cast<uint8_t>(esp_reset_reason());
    if (t.online) snapshot.flags |= BlackBoxSn8Online;
    if (observedWifiConnected) snapshot.flags |= BlackBoxWifiConnected;
    if (t.flags & 0x04) snapshot.flags |= BlackBoxFan;
    if (commanded.fan) snapshot.flags |= BlackBoxCommandedFan;
    if (controller.safetyActiveMask()) snapshot.flags |= BlackBoxSafetyWarning;
    if (responseValid) snapshot.flags |= BlackBoxResponseValid;
    if (responseValid && compareOutputs)
    {
      if (t.heaterDuty != commanded.heaterDuty)
        snapshot.outputMismatchMask |= BlackBoxHeaterMismatch;
      if (static_cast<bool>(t.flags & 0x04) != commanded.fan)
        snapshot.outputMismatchMask |= BlackBoxFanMismatch;
      if (t.ledWord != commanded.ledWord)
        snapshot.outputMismatchMask |= BlackBoxLedMismatch;
    }
    return snapshot;
  }

  struct PrometheusSnapshot
  {
    bool online = false;
    bool trendReady = false;
    bool actualFan = false;
    bool commandedFan = false;
    bool safetyWarning = false;
    ControllerMode mode = ControllerMode::Standby;
    int16_t temperatureTenthsC = 0;
    int16_t wifiRssi = -127;
    uint8_t targetC = 0;
    uint8_t humidityRh = 0;
    uint8_t actualHeaterDuty = 0;
    uint8_t commandedHeaterDuty = 0;
    uint8_t sn8Fault = 0;
    uint8_t sn8CrcErrors = 0;
    uint8_t sn8FrameAborts = 0;
    uint16_t ledWord = 0xFFFF;
    uint16_t sn8LinkAgeMs = 0;
    uint16_t sn8UptimeSeconds = 0;
    uint32_t remainingSeconds = 0;
    uint32_t spiTransactions = 0;
    uint32_t spiResponseCrcErrors = 0;
    uint32_t spiSequenceErrors = 0;
    uint32_t maxSpiGapMs = 0;
    uint32_t gapsOver100Ms = 0;
    uint32_t gapsOver250Ms = 0;
    uint32_t gapsOver1500Ms = 0;
    uint32_t wifiReconnectAttempts = 0;
    uint32_t sseReadTimeouts = 0;
    uint32_t sseWriteTimeouts = 0;
    uint32_t freeHeapBytes = 0;
    uint32_t minimumHeapBytes = 0;
    uint32_t controlStackFreeBytes = 0;
    float absoluteHumidity = 0.0f;
    float dewPoint = 0.0f;
    float trend = 0.0f;
  };

  String prometheusMetrics()
  {
    PrometheusSnapshot s;
    {
      RuntimeGuard guard;
      const Sn8Telemetry &t = sn8Link.telemetry();
      const Sn8Outputs commanded = controller.outputs();
      s.online = t.online && millis() - t.receivedAtMs < 2500;
      s.mode = controller.mode();
      s.temperatureTenthsC = controller.temperatureTenthsC();
      s.targetC = controller.targetC();
      s.humidityRh = controller.humidityRh();
      s.absoluteHumidity = controller.absoluteHumidityGm3();
      s.dewPoint = controller.dewPointC();
      s.trendReady = controller.moistureTrendGm3PerHour(s.trend);
      s.remainingSeconds = controller.remainingSeconds();
      s.actualHeaterDuty = t.heaterDuty;
      s.commandedHeaterDuty = commanded.heaterDuty;
      s.actualFan = t.flags & 0x04;
      s.commandedFan = commanded.fan;
      s.ledWord = t.ledWord;
      s.sn8Fault = t.faultCode;
      s.sn8LinkAgeMs = static_cast<uint16_t>(t.linkAge100ms) * 100U;
      s.sn8UptimeSeconds = t.sn8UptimeSeconds;
      s.spiTransactions = t.transactions;
      s.spiResponseCrcErrors = t.responseCrcErrors;
      s.spiSequenceErrors = t.sequenceErrors;
      s.sn8CrcErrors = t.sn8CrcErrors;
      s.sn8FrameAborts = t.sn8FrameAborts;
      s.maxSpiGapMs = maxSpiGapMs;
      s.gapsOver100Ms = spiGapsOver100Ms;
      s.gapsOver250Ms = spiGapsOver250Ms;
      s.gapsOver1500Ms = spiGapsOver1500Ms;
      s.safetyWarning = controller.safetyActiveMask();
      s.wifiRssi = observedWifiRssi;
      s.wifiReconnectAttempts = wifiReconnectAttempts;
      s.sseReadTimeouts = sseReadTimeouts;
      s.sseWriteTimeouts = sseWriteTimeouts;
      s.freeHeapBytes = ESP.getFreeHeap();
      s.minimumHeapBytes = ESP.getMinFreeHeap();
      s.controlStackFreeBytes = controlStackFreeBytes;
    }
    String text;
    text.reserve(6500);
    text += F("# HELP sunlu_s2_info Firmware and reset information.\n# TYPE sunlu_s2_info gauge\n");
    text += F("sunlu_s2_info{firmware=\""); text += kFirmwareVersion;
    text += F("\",reset_reason=\""); text += resetReasonName(); text += F("\"} 1\n");
    text += F("# TYPE sunlu_s2_online gauge\nsunlu_s2_online "); text += s.online ? 1 : 0; text += '\n';
    text += F("# TYPE sunlu_s2_mode gauge\nsunlu_s2_mode "); text += static_cast<uint8_t>(s.mode); text += '\n';
    text += F("# TYPE sunlu_s2_mode_info gauge\nsunlu_s2_mode_info{mode=\"");
    text += controllerModeName(s.mode); text += F("\"} 1\n");
    text += F("# TYPE sunlu_s2_temperature_celsius gauge\nsunlu_s2_temperature_celsius "); text += s.temperatureTenthsC / 10.0f; text += '\n';
    text += F("# TYPE sunlu_s2_target_temperature_celsius gauge\nsunlu_s2_target_temperature_celsius "); text += s.targetC; text += '\n';
    text += F("# TYPE sunlu_s2_humidity_percent gauge\nsunlu_s2_humidity_percent "); text += s.humidityRh; text += '\n';
    text += F("# TYPE sunlu_s2_absolute_humidity_grams_per_cubic_meter gauge\nsunlu_s2_absolute_humidity_grams_per_cubic_meter "); text += String(s.absoluteHumidity, 2); text += '\n';
    text += F("# TYPE sunlu_s2_dew_point_celsius gauge\nsunlu_s2_dew_point_celsius "); text += String(s.dewPoint, 1); text += '\n';
    text += F("# TYPE sunlu_s2_moisture_trend_grams_per_cubic_meter_per_hour gauge\nsunlu_s2_moisture_trend_grams_per_cubic_meter_per_hour "); text += String(s.trend, 2); text += '\n';
    text += F("# TYPE sunlu_s2_moisture_trend_ready gauge\nsunlu_s2_moisture_trend_ready "); text += s.trendReady ? 1 : 0; text += '\n';
    text += F("# TYPE sunlu_s2_remaining_seconds gauge\nsunlu_s2_remaining_seconds "); text += s.remainingSeconds; text += '\n';
    text += F("# TYPE sunlu_s2_heater_duty gauge\nsunlu_s2_heater_duty "); text += s.actualHeaterDuty; text += '\n';
    text += F("# TYPE sunlu_s2_heater_commanded_duty gauge\nsunlu_s2_heater_commanded_duty "); text += s.commandedHeaterDuty; text += '\n';
    text += F("# TYPE sunlu_s2_fan_on gauge\nsunlu_s2_fan_on "); text += s.actualFan ? 1 : 0; text += '\n';
    text += F("# TYPE sunlu_s2_fan_commanded_on gauge\nsunlu_s2_fan_commanded_on "); text += s.commandedFan ? 1 : 0; text += '\n';
    text += F("# TYPE sunlu_s2_led_word gauge\nsunlu_s2_led_word "); text += s.ledWord; text += '\n';
    text += F("# TYPE sunlu_s2_sn8_fault gauge\nsunlu_s2_sn8_fault "); text += s.sn8Fault; text += '\n';
    text += F("# TYPE sunlu_s2_sn8_link_age_milliseconds gauge\nsunlu_s2_sn8_link_age_milliseconds "); text += s.sn8LinkAgeMs; text += '\n';
    text += F("# TYPE sunlu_s2_sn8_uptime_seconds gauge\nsunlu_s2_sn8_uptime_seconds "); text += s.sn8UptimeSeconds; text += '\n';
    text += F("# TYPE sunlu_s2_spi_transactions_total counter\nsunlu_s2_spi_transactions_total "); text += s.spiTransactions; text += '\n';
    text += F("# TYPE sunlu_s2_spi_response_crc_errors_total counter\nsunlu_s2_spi_response_crc_errors_total "); text += s.spiResponseCrcErrors; text += '\n';
    text += F("# TYPE sunlu_s2_spi_sequence_errors_total counter\nsunlu_s2_spi_sequence_errors_total "); text += s.spiSequenceErrors; text += '\n';
    text += F("# TYPE sunlu_s2_sn8_crc_errors gauge\nsunlu_s2_sn8_crc_errors "); text += s.sn8CrcErrors; text += '\n';
    text += F("# TYPE sunlu_s2_sn8_frame_aborts gauge\nsunlu_s2_sn8_frame_aborts "); text += s.sn8FrameAborts; text += '\n';
    text += F("# TYPE sunlu_s2_control_max_spi_gap_milliseconds gauge\nsunlu_s2_control_max_spi_gap_milliseconds "); text += s.maxSpiGapMs; text += '\n';
    text += F("# TYPE sunlu_s2_control_gaps_over_100ms_total counter\nsunlu_s2_control_gaps_over_100ms_total "); text += s.gapsOver100Ms; text += '\n';
    text += F("# TYPE sunlu_s2_control_gaps_over_250ms_total counter\nsunlu_s2_control_gaps_over_250ms_total "); text += s.gapsOver250Ms; text += '\n';
    text += F("# TYPE sunlu_s2_control_gaps_over_1500ms_total counter\nsunlu_s2_control_gaps_over_1500ms_total "); text += s.gapsOver1500Ms; text += '\n';
    text += F("# TYPE sunlu_s2_safety_warning gauge\nsunlu_s2_safety_warning "); text += s.safetyWarning ? 1 : 0; text += '\n';
    text += F("# TYPE sunlu_s2_wifi_rssi_dbm gauge\nsunlu_s2_wifi_rssi_dbm "); text += s.wifiRssi; text += '\n';
    text += F("# TYPE sunlu_s2_wifi_reconnect_attempts_total counter\nsunlu_s2_wifi_reconnect_attempts_total "); text += s.wifiReconnectAttempts; text += '\n';
    text += F("# TYPE sunlu_s2_sse_read_timeouts_total counter\nsunlu_s2_sse_read_timeouts_total "); text += s.sseReadTimeouts; text += '\n';
    text += F("# TYPE sunlu_s2_sse_write_timeouts_total counter\nsunlu_s2_sse_write_timeouts_total "); text += s.sseWriteTimeouts; text += '\n';
    text += F("# TYPE sunlu_s2_free_heap_bytes gauge\nsunlu_s2_free_heap_bytes "); text += s.freeHeapBytes; text += '\n';
    text += F("# TYPE sunlu_s2_minimum_heap_bytes gauge\nsunlu_s2_minimum_heap_bytes "); text += s.minimumHeapBytes; text += '\n';
    text += F("# TYPE sunlu_s2_control_stack_free_bytes gauge\nsunlu_s2_control_stack_free_bytes "); text += s.controlStackFreeBytes; text += '\n';
    blackBoxRecorder.appendPrometheus(text);
    return text;
  }

  String currentStatusJson()
  {
    RuntimeGuard guard;
    String json = controller.statusJson(sn8Link.telemetry(), WiFi.RSSI(),
                                        (millis() - bootMs) / 1000, resetReasonName());
    if (json.endsWith("}"))
    {
      json.remove(json.length() - 1);
      json += F(",\"build_id\":\""); json += buildId;
      json += F("\",\"command_key_required\":"); json += commandKey.length() ? "true" : "false";
      json += F(",\"mqtt\":");
      json += mqttManager.statusJson();
      json += F(",\"ota_recovery\":");
      json += otaRecovery.statusJson();
      json += F(",\"control_timing\":{\"max_spi_gap_ms\":"); json += maxSpiGapMs;
      json += F(",\"gaps_over_100ms\":"); json += spiGapsOver100Ms;
      json += F(",\"gaps_over_250ms\":"); json += spiGapsOver250Ms;
      json += F(",\"gaps_over_1500ms\":"); json += spiGapsOver1500Ms;
      json += F(",\"stack_free_bytes\":"); json += controlStackFreeBytes;
      json += F(",\"free_heap_bytes\":"); json += ESP.getFreeHeap();
      json += F(",\"minimum_heap_bytes\":"); json += ESP.getMinFreeHeap();
      const Sn8Telemetry &executor = sn8Link.telemetry();
      json += F("},\"executor_outputs\":{\"fan\":"); json += (executor.flags & 0x04) ? "true" : "false";
      json += F(",\"heater_duty\":"); json += executor.heaterDuty;
      json += F(",\"led_word\":"); json += executor.ledWord;
      json += F(",\"link_age_100ms\":"); json += executor.linkAge100ms;
      json += F("},\"network_recovery\":{\"sse_timeout_ms\":"); json += network_deadline::kSseTimeoutMs;
      json += F(",\"sse_write_stall_timeout_ms\":"); json += network_deadline::kSseWriteStallTimeoutMs;
      json += F(",\"sse_read_timeouts\":"); json += sseReadTimeouts;
      json += F(",\"sse_write_timeouts\":"); json += sseWriteTimeouts;
      json += F(",\"sse_connections\":"); json += sseAcceptedConnections;
      json += F(",\"wifi_reconnect_attempts\":"); json += wifiReconnectAttempts;
      json += F("}}");
    }
    return json;
  }

  String currentConfigJson()
  {
    String json = controller.configJson(apiToken);
    if (json.endsWith("}"))
    {
      json.remove(json.length() - 1);
      json += F(",\"mqtt\":");
      json += mqttManager.configJson();
      json += '}';
    }
    return json;
  }

  void handleRoot()
  {
    webServer.send_P(200, "text/html; charset=utf-8", kControlPage);
  }

  void handleStatus()
  {
    sendJson(200, currentStatusJson());
  }

  void handleConfig()
  {
    sendJson(200, currentConfigJson());
  }

  void handleHistory()
  {
    HttpChunkContext context{"application/json"};
    const bool sent = controller.streamHistoryJson(sendHttpChunkReleased, &context);
    if (!sent && !context.started)
      sendJson(500, F("{\"error\":\"History response could not be created\"}"));
  }

  void handleSafetyEvents()
  {
    sendJson(200, controller.safetyEventsJson());
  }

  void handleBlackBox()
  {
    String json;
    {
      RuntimeRelease release;
      json = blackBoxRecorder.json();
    }
    sendJson(200, json);
  }

  void handleMetrics()
  {
    responseStatus = 200;
    responseType = "text/plain; version=0.0.4; charset=utf-8";
    {
      RuntimeRelease release;
      responseBody = prometheusMetrics();
    }
  }

  void handleStoredSession() {
    uint32_t id = 0;
    if (!parseUint32Arg("id", id) || !id) {
      sendJson(404, F("{\"error\":\"Stored session not found\"}"));
      return;
    }
    const auto snapshot = controller.sessionInsightsSnapshot();
    bool found;
    HttpChunkContext context{"application/json"};
    {
      RuntimeRelease release;
      found = controller.streamStoredSessionJson(id, sendHttpChunk, &context, &snapshot);
    }
    if (!found && !context.started)
      sendJson(404, F("{\"error\":\"Stored session not found\"}"));
  }

  void handleSessionCsv()
  {
    uint32_t id = 0;
    bool found = false;
    HttpChunkContext context{"text/csv; charset=utf-8"};
    if (parseUint32Arg("id", id)) {
      context.contentDisposition = String(F("attachment; filename=sunlu-s2-session-")) + id + F(".csv");
      if (id) {
        RuntimeRelease release;
        found = controller.streamSessionCsv(id, sendHttpChunk, &context);
      } else {
        found = controller.streamSessionCsv(id, sendHttpChunkReleased, &context);
      }
    }
    if (!found && !context.started)
    {
      sendJson(404, F("{\"error\":\"Session samples not found\"}"));
      return;
    }
  }

  void handleMqttDiscovery()
  {
    sendJson(200, mqttManager.discoveryJson(controller.settings()));
  }

  void badArgument() { sendJson(400, F("{\"error\":\"Invalid or missing argument\"}")); }

  void handleCommand()
  {
    const String action = webServer.arg("action");
    if (action != "stop" && commandKey.length() && webServer.header("X-Dryer-Key") != commandKey)
      return sendJson(403, F("{\"error\":\"Enter the command key in Dryer settings\"}"));
    if (webServer.hasArg("restore") && (controller.mode() != ControllerMode::Standby || controller.hasRecovery()))
      return sendJson(409, F("{\"error\":\"Restore requires standby\"}"));
    long a = 0, b = 0, c = 0, d = 0;
    bool ok = true;

    if (action == "pause") ok = controller.pauseDrying();
    else if (action == "resume") ok = controller.resumeDrying();
    else if (action == "recover") ok = controller.recoverDrying();
    else if (action == "discard") ok = controller.discardRecovery();
    else if (action == "start")
    {
      if (webServer.hasArg("at_target") && !parseLongArg("at_target", 0, 1, a))
        return badArgument();
      ok = controller.start(a == 1);
    }
    else if (action == "extend")
    {
      if (!parseLongArg("value", 15, 60, a)) return badArgument();
      ok = controller.extendTimer(a);
    }
    else if (action == "stop")
      controller.stop();
    else if (action == "profile")
    {
      if (!parseLongArg("value", 0, kProfileCount - 1, a))
        return badArgument();
      ok = controller.setActiveProfile(a);
    }
    else if (action == "program")
    {
      if (!parseLongArg("target", 35, 70, a) || !parseLongArg("duration", 0, 99, b) ||
          !parseLongArg("led", 0, led_patterns::kMaximumMode, c))
        return badArgument();
      ok = controller.setTarget(a) && controller.setDuration(b) && controller.setLedMode(c);
    }
    else if (action == "save_profile")
    {
      if (!parseLongArg("index", 0, kProfileCount - 1, a) ||
          !parseLongArg("target", 35, 70, b) || !parseLongArg("duration", 0, 99, c) ||
          !parseLongArg("led", 0, led_patterns::kMaximumMode, d) || !webServer.hasArg("name"))
        return badArgument();
      ok = controller.updateProfile(a, webServer.arg("name"), b, c, d);
    }
    else if (action == "profile_behavior")
    {
      long enabled, minimumHours, stableMinutes, keepDry, cooldownMode;
      long cooldownMinutes, cooldownTemperature, cooldownMaxMinutes;
      if (!parseLongArg("index", 0, kProfileCount - 1, a) ||
          !parseLongArg("smart", 0, 1, enabled) ||
          !parseLongArg("minimum_hours", 0, 24, minimumHours) ||
          !parseLongArg("stable_minutes", 5, 120, stableMinutes) ||
          !parseLongArg("keep_dry", 0, 1, keepDry) ||
          !parseLongArg("cooldown_mode", 0, 1, cooldownMode) ||
          !parseLongArg("cooldown_minutes", 0, 60, cooldownMinutes) ||
          !parseLongArg("cooldown_temp", 25, 60, cooldownTemperature) ||
          !parseLongArg("cooldown_max_minutes", 1, 60, cooldownMaxMinutes))
        return badArgument();
      ok = controller.updateProfileBehavior(
          a, enabled, minimumHours, stableMinutes, keepDry, cooldownMode,
          cooldownMinutes, cooldownTemperature, cooldownMaxMinutes);
    }
    else if (action == "schedule")
    {
      if (!parseLongArg("value", 1, 2147483647L, a))
        return badArgument();
      long profile = -1;
      if (webServer.hasArg("index") && !parseLongArg("index", 0, kProfileCount - 1, profile))
        return badArgument();
      const time_t now = time(nullptr);
      if (now < 1700000000 || a <= now)
        return sendJson(409, F("{\"error\":\"Wait for clock sync and choose a future start time\"}"));
      ok = controller.setSchedule(a, profile);
    }
    else if (action == "cancel_schedule")
      ok = controller.setSchedule(0);
    else if (action == "keep_dry")
    {
      if (!parseLongArg("enabled", 0, 1, a) || !parseLongArg("rh", 5, 80, b) ||
          !parseLongArg("temp", 35, 60, c))
        return badArgument();
      controller.setKeepDry(a, b, c);
    }
    else if (action == "keep_dry_limits")
    {
      if (!parseLongArg("rh", 5, 80, b) || !parseLongArg("temp", 35, 60, c))
        return badArgument();
      controller.setKeepDryLimits(b, c);
    }
    else if (action == "smart_dry")
    {
      if (!parseLongArg("enabled", 0, 1, a) ||
          !parseLongArg("minimum_hours", 0, 24, b) ||
          !parseLongArg("stable_minutes", 5, 120, c))
        return badArgument();
      ok = controller.setSmartDry(a, b, c);
    }
    else if (action == "fan_cooldown")
    {
      if (!parseLongArg("mode", 0, 1, a) || !parseLongArg("minutes", 0, 60, b) ||
          !parseLongArg("temp", 25, 60, c) || !parseLongArg("max_minutes", 1, 60, d))
        return badArgument();
      ok = controller.setFanCooldown(a, b, c, d);
    }
    else if (action == "mqtt")
    {
      if (!parseLongArg("enabled", 0, 1, a) ||
          !parseLongArg("port", 1, 65535, b) ||
          !parseLongArg("clear_password", 0, 1, c) ||
          !webServer.hasArg("host") || !webServer.hasArg("username") ||
          !webServer.hasArg("password") || !webServer.hasArg("base_topic") ||
          !webServer.hasArg("discovery_prefix"))
        return badArgument();
      xSemaphoreGiveRecursive(runtimeMutex); // MQTT/DNS/network work must not stall control.
      ok = mqttManager.configure(a, webServer.arg("host"), b,
                                 webServer.arg("username"), webServer.arg("password"), c,
                                 webServer.arg("base_topic"), webServer.arg("discovery_prefix"));
      xSemaphoreTakeRecursive(runtimeMutex, portMAX_DELAY);
    }
    else if (action == "pid")
    {
      float kp, ki, kd;
      if (!parseFloatArg("kp", 0, 100, kp) || !parseFloatArg("ki", 0, 5, ki) ||
          !parseFloatArg("kd", 0, 60, kd))
        return badArgument();
      ok = controller.setPid(kp, ki, kd);
    }
    else if (action == "calibration")
    {
      float temperatureOffset, humidityOffset;
      if (!parseFloatArg("temperature", -5, 5, temperatureOffset) ||
          !parseFloatArg("humidity", -20, 20, humidityOffset))
        return badArgument();
      ok = controller.setCalibration(temperatureOffset, humidityOffset);
    }
    else if (action == "firmware_rollback")
    {
      if (!webServer.hasArg("confirm") || webServer.arg("confirm") != "ROLLBACK")
        return badArgument();
      if (controller.running() || controller.heaterDuty() != 0 ||
          otaRecovery.pendingValidation() || !otaRecovery.prepareManualRollback())
      {
        sendJson(409, F("{\"error\":\"Previous firmware is unavailable or the dryer is busy\"}"));
        return;
      }
      sendJson(202, F("{\"accepted\":true,\"message\":\"Restarting previous firmware\"}"));
      controlPaused = true;
      sn8Link.end();
      restartAfterResponse = true;
      return;
    }
    else if (action == "preview_led")
    {
      if (!parseLongArg("value", 0, led_patterns::kMaximumMode, a))
        return badArgument();
      ok = controller.previewLedMode(a);
    }
    else if (action == "custom_led")
    {
      uint16_t frames[kCustomLedFrameCount]{};
      uint8_t frameCount = 0;
      if (!parseLongArg("duration_ms", 50, 2000, a) ||
          !parseCustomLedFrames(frames, frameCount))
        return badArgument();
      ok = controller.setCustomLedAnimation(frames, frameCount,
                                            static_cast<uint16_t>(a));
    }
    else if (action == "preview_custom_led")
    {
      uint16_t frames[kCustomLedFrameCount]{};
      uint8_t frameCount = 0;
      if (!parseLongArg("duration_ms", 50, 2000, a) ||
          !parseCustomLedFrames(frames, frameCount))
        return badArgument();
      ok = controller.previewCustomLedAnimation(frames, frameCount,
                                                static_cast<uint16_t>(a));
    }
    else if (action == "autotune")
    {
      if (!parseLongArg("value", 40, 65, a))
        return badArgument();
      ok = controller.startAutotune(a);
    }
    else if (action == "abort_autotune")
      controller.abortAutotune();
    else if (action == "accept_autotune")
      ok = controller.acceptAutotuneProposal();
    else if (action == "reject_autotune")
      ok = controller.rejectAutotuneProposal();
    else if (action == "clear_fault")
    {
      ok = sn8Link.clearFault();
    }
    else
    {
      sendJson(400, F("{\"error\":\"Unknown action\"}"));
      return;
    }
    if (!ok)
    {
      sendJson(409, F("{\"error\":\"Command rejected in the current state\"}"));
      return;
    }
    sendJson(200, currentStatusJson());
  }

  void configureControlServer()
  {
    const char *headers[] = {"X-Dryer-Key"};
    webServer.collectHeaders(headers, 1);
    webServer.on("/", HTTP_GET, handleRoot);
    webServer.on("/api/status", HTTP_GET, [] { dispatchControllerRequest(handleStatus); });
    webServer.on("/api/config", HTTP_GET, [] { dispatchControllerRequest(handleConfig); });
    webServer.on("/api/history", HTTP_GET, [] { dispatchControllerRequest(handleHistory); });
    webServer.on("/api/safety/events", HTTP_GET, [] { dispatchControllerRequest(handleSafetyEvents); });
    webServer.on("/api/black-box", HTTP_GET, [] { dispatchControllerRequest(handleBlackBox); });
    webServer.on("/metrics", HTTP_GET, [] { dispatchControllerRequest(handleMetrics); });
    webServer.on("/api/history/session", HTTP_GET, [] { dispatchControllerRequest(handleStoredSession); });
    webServer.on("/api/history/csv", HTTP_GET, [] { dispatchControllerRequest(handleSessionCsv); });
    webServer.on("/api/mqtt/discovery", HTTP_GET, [] { dispatchControllerRequest(handleMqttDiscovery); });
    webServer.on("/api/command", HTTP_POST, [] { dispatchControllerRequest(handleCommand); });
    webServer.onNotFound([]
                         { webServer.send(404, "text/plain", "Not found"); });
    webServer.begin();
    sseServer.begin();
    sseServer.setNoDelay(true);
    controlServerReady = true;
  }

  String queryToken(const String &requestLine)
  {
    const int start = requestLine.indexOf("token=");
    if (start < 0)
      return String();
    int end = requestLine.indexOf('&', start);
    const int space = requestLine.indexOf(' ', start);
    if (end < 0 || (space >= 0 && space < end))
      end = space;
    if (end < 0)
      end = requestLine.length();
    return requestLine.substring(start + 6, end);
  }

  void closeSse(SseConnection &stream) {
    stream.client.stop();
    stream.pending = String();
    stream.sent = 0;
    stream.sendingGeneration = 0;
    stream.desiredGeneration = 0;
  }

  void closeAllSse() {
    for (auto &stream : sseConnections) closeSse(stream);
  }

  void queueSse(SseConnection &stream, const String &bytes, uint32_t generation = 0) {
    stream.pending = bytes;
    stream.sent = 0;
    stream.progressMs = millis();
    stream.sendingGeneration = generation;
  }

  void flushSse(SseConnection &stream) {
    if (stream.pending.isEmpty()) return;
    if (!stream.client || !stream.client.connected()) { closeSse(stream); return; }
    if (network_deadline::writeStalled(millis(), stream.progressMs)) {
      ++sseWriteTimeouts;
      closeSse(stream);
      return;
    }
    const size_t remaining = stream.pending.length() - stream.sent;
    const size_t chunk = min<size_t>(remaining, 1460);
    // WiFiClient::write has its own select/retry loop; bypass it explicitly.
    const int sent = ::send(stream.client.fd(), stream.pending.c_str() + stream.sent, chunk, MSG_DONTWAIT);
    if (sent > 0) {
      stream.sent += sent;
      stream.progressMs = millis();
      if (stream.sent == stream.pending.length()) {
        stream.pending = String();
        stream.sent = 0;
        if (stream.desiredGeneration != stream.sendingGeneration &&
            stream.desiredGeneration == latestSseGeneration)
          queueSse(stream, latestSseEvent, stream.desiredGeneration);
      }
    } else if (sent == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
      closeSse(stream);
    }
  }

  void acceptSseClient() {
    if (!sseCandidate) {
      sseCandidate = sseServer.available();
      if (!sseCandidate) return;
      sseHead.begin(millis());
    }
    if (network_deadline::expired(millis(), sseHead.startedMs)) {
      ++sseReadTimeouts;
      sseCandidate.stop();
      return;
    }
    unsigned budget = 256;
    while (budget-- && sseCandidate.available() && !sseHead.complete && !sseHead.overflow) {
      const int c = sseCandidate.read();
      if (c < 0) break;
      sseHead.append(static_cast<char>(c));
    }
    if (sseHead.overflow) { sseCandidate.stop(); return; }
    if (!sseHead.complete) return;
    const String head(sseHead.bytes);
    const String requestLine = head.substring(0, head.indexOf('\n'));
    if (!requestLine.startsWith("GET /events?") || queryToken(requestLine) != apiToken) {
      static const char rejected[] = "HTTP/1.1 401 Unauthorized\r\nConnection: close\r\n\r\n";
      ::send(sseCandidate.fd(), rejected, sizeof(rejected) - 1, MSG_DONTWAIT);
      sseCandidate.stop();
      return;
    }
    // Several browser tabs may watch concurrently. Never evict a healthy stream.
    for (auto &stream : sseConnections) {
      if (stream.client && stream.client.connected()) continue;
      closeSse(stream);
      stream.client = sseCandidate;
      sseCandidate = WiFiClient();
      stream.client.setNoDelay(true);
      queueSse(stream, F("HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-cache\r\nAccess-Control-Allow-Origin: *\r\nConnection: keep-alive\r\n\r\nretry: 1500\n\n"));
      ++sseAcceptedConnections;
      return;
    }
    static const char busy[] = "HTTP/1.1 503 Service Unavailable\r\nConnection: close\r\nRetry-After: 2\r\n\r\n";
    ::send(sseCandidate.fd(), busy, sizeof(busy) - 1, MSG_DONTWAIT);
    sseCandidate.stop();
  }

  void sendSse() {
    bool connected = false;
    for (auto &stream : sseConnections) {
      flushSse(stream);
      if (stream.client && stream.client.connected()) connected = true;
    }
    if (!connected) return;
    const uint32_t now = millis();
    if (now - lastSseMs < kSseIntervalMs) return;
    lastSseMs = now;
    latestSseEvent = String();
    latestSseEvent.reserve(4096);
    latestSseEvent += F("data: {\"status\":");
    latestSseEvent += currentStatusJson();
    {
      RuntimeGuard guard;
      const String sample = controller.latestSampleJson();
      if (controller.sampleCount()) {
        latestSseEvent += F(",\"sample\":");
        latestSseEvent += sample;
      }
    }
    latestSseEvent += F("}\n\n");
    if (++latestSseGeneration == 0) ++latestSseGeneration;
    for (auto &stream : sseConnections) {
      if (!stream.client || !stream.client.connected()) continue;
      stream.desiredGeneration = latestSseGeneration;
      if (stream.pending.isEmpty())
        queueSse(stream, latestSseEvent, latestSseGeneration);
      flushSse(stream);
    }
  }

  void maintainWifi() {
    if (WiFi.status() == WL_CONNECTED) {
      observedWifiConnected = true;
      observedWifiRssi = static_cast<int16_t>(WiFi.RSSI());
      wifiWasConnected = true;
      wifiRetryMs = 5000;
      nextWifiRetryMs = millis() + wifiRetryMs;
      return;
    }
    observedWifiConnected = false;
    if (wifiWasConnected) {
      wifiWasConnected = false;
      closeAllSse();
      sseCandidate.stop();
    }
    if (static_cast<int32_t>(millis() - nextWifiRetryMs) >= 0) {
      ++wifiReconnectAttempts;
      WiFi.reconnect(); // Schedules association; never wait here for the AP.
      nextWifiRetryMs = millis() + wifiRetryMs;
      wifiRetryMs = min<uint32_t>(wifiRetryMs * 2, 30000);
    }
  }

  void showSetupPage()
  {
    String page;
    page.reserve(1600);
    page += F("<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'><style>body{font-family:system-ui;max-width:34rem;margin:3rem auto;padding:0 1rem}input{box-sizing:border-box;width:100%;padding:.75rem;margin:.3rem 0 1rem}button{padding:.8rem}</style></head><body><h1>SUNLU S2 S3 setup</h1><form method='post' action='/save'><label>Wi-Fi SSID</label><input name='ssid' required value='");
    page += htmlEscape(wifiSsid);
    page += F("'><label>Wi-Fi password</label><input name='wifi_password' type='password'><label>OTA password</label><input name='ota_password' type='password'");
    page += otaPassword.isEmpty() ? F(" required") : F(" placeholder='Leave blank to keep current password'");
    page += F("><label>Optional command key (16–64 letters, digits, _ or -)</label><input type='password' name='command_key' minlength='16' maxlength='64' pattern='[A-Za-z0-9_\\-]{16,64}' placeholder='Blank keeps current setting'><button>Save and restart</button></form></body></html>");
    webServer.send(200, "text/html; charset=utf-8", page);
  }

  void saveSetup()
  {
    const String ssid = webServer.arg("ssid");
    if (ssid.isEmpty())
      return webServer.send(400, "text/plain", "SSID required");
    const String newOtaPassword = webServer.arg("ota_password");
    if (newOtaPassword.isEmpty() && otaPassword.isEmpty())
      return webServer.send(400, "text/plain", "OTA password required");
    const String key = webServer.arg("command_key");
    if (key.length()) {
      if (key.length() < 16 || key.length() > 64 ||
          strspn(key.c_str(), "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != key.length())
        return webServer.send(400, "text/plain", "Invalid command key");
      if (!systemPreferences.putString("command-key", key))
        return webServer.send(500, "text/plain", "Could not store command key");
    }
    if (!newOtaPassword.isEmpty())
      systemPreferences.putString("ota-pass", newOtaPassword);
    systemPreferences.putString("ssid", ssid);
    systemPreferences.putString("wifi-pass", webServer.arg("wifi_password"));
    webServer.send(200, "text/html", "<h1>Saved</h1><p>Restarting…</p>");
    delay(500);
    ESP.restart();
  }

  String setupAccessPointName()
  {
    char suffix[9];
    snprintf(suffix, sizeof(suffix), "%06llX",
             static_cast<unsigned long long>(ESP.getEfuseMac() & 0xFFFFFFULL));
    return String(kSetupPrefix) + '-' + suffix;
  }

  void startSetupPortal()
  {
    sn8Link.end();
    WiFi.mode(WIFI_AP_STA);
    const String name = setupAccessPointName();
    WiFi.softAP(name.c_str());
    dnsServer.start(53, "*", WiFi.softAPIP());
    webServer.on("/", HTTP_GET, showSetupPage);
    webServer.on("/save", HTTP_POST, saveSetup);
    webServer.onNotFound([]
                         {
    webServer.sendHeader("Location", "http://192.168.4.1/", true);
    webServer.send(302, "text/plain", ""); });
    webServer.begin();
    setupPortalActive = true;
    Serial.printf("Setup AP: %s\n", name.c_str());
  }

  bool connectWifi()
  {
    if (wifiSsid.isEmpty())
      return false;
    WiFi.setHostname(kHostname);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false); // Mains-powered controller: avoid beacon-sleep latency on the 100 ms SSE deadline.
    WiFi.setAutoReconnect(true);
    WiFi.begin(wifiSsid.c_str(), wifiPassword.c_str());
    const uint32_t started = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - started < kWifiTimeoutMs)
    {
      delay(250);
      Serial.print('.');
    }
    Serial.println();
    return WiFi.status() == WL_CONNECTED;
  }

  void startOta()
  {
    if (otaPassword.isEmpty()) {
      Serial.println("OTA disabled: configure a password before enabling uploads.");
      MDNS.begin(kHostname);
      return;
    }
    ArduinoOTA.setHostname(kHostname);
    ArduinoOTA.setPassword(otaPassword.c_str());
    ArduinoOTA.onStart([]
                       {
    RuntimeGuard guard;
    controlPaused = true;
    sn8Link.end();
    Serial.println("OTA: SN8 SPI pins released; executor will fail safe."); });
    ArduinoOTA.onEnd([]
                     { Serial.println("\nOTA complete"); });
    ArduinoOTA.onError([](ota_error_t error)
                       {
    Serial.printf("OTA error %u; restoring SN8 link\n", static_cast<unsigned>(error));
    otaRecovery.refreshFallback();
    RuntimeGuard guard;
    sn8Link.begin();
    lastProcessMs = 0;
    havePreviousProcessOutputs = false;
    controlPaused = false; });
    ArduinoOTA.begin();
    otaActive = true;
  }

  String mqttDeviceSuffix()
  {
    char suffix[13];
    snprintf(suffix, sizeof(suffix), "%012llX",
             static_cast<unsigned long long>(ESP.getEfuseMac() & 0xFFFFFFFFFFFFULL));
    return String(suffix);
  }

  void processMqttCommands()
  {
    RuntimeGuard guard;
    MqttCommand command;
    uint8_t processed = 0;
    while (processed++ < 8 && mqttManager.takeCommand(command))
    {
      bool accepted = true;
      switch (command.type)
      {
      case MqttCommandType::Start:
        accepted = controller.start();
        break;
      case MqttCommandType::Stop:
        controller.stop();
        break;
      case MqttCommandType::Profile:
      {
        accepted = false;
        const ControllerSettings &settings = controller.settings();
        for (uint8_t i = 0; i < kProfileCount; ++i)
        {
          if (!strcmp(settings.profiles[i].name, command.text))
          {
            accepted = controller.setActiveProfile(i);
            break;
          }
        }
        break;
      }
      case MqttCommandType::Target:
        accepted = controller.setTarget(command.value);
        break;
      case MqttCommandType::Duration:
        accepted = controller.setDuration(command.value);
        break;
      }
      if (accepted)
        mqttManager.requestStatePublish();
    }
  }
  void controlTask(void *) {
    for (;;) {
      {
        RuntimeGuard guard;
        if (!controlPaused) {
          controller.tick(millis(), static_cast<uint32_t>(time(nullptr)));
          const uint32_t now = millis();
          if (sn8Link.active() && (!lastProcessMs || now - lastProcessMs >= kProcessIntervalMs)) {
            if (lastProcessMs) {
              const uint32_t gap = now - lastProcessMs;
              maxSpiGapMs = max(maxSpiGapMs, gap);
              if (gap > 100) ++spiGapsOver100Ms;
              if (gap > 250) ++spiGapsOver250Ms;
              if (gap >= 1500) ++spiGapsOver1500Ms;
            }
            lastProcessMs = now;
            const Sn8Outputs requestedOutputs = controller.outputs();
            const Sn8Outputs expectedOutputs = havePreviousProcessOutputs
                                                  ? previousProcessOutputs
                                                  : requestedOutputs;
            sn8Link.setOutputs(requestedOutputs);
            sn8Link.setUi(controller.uiModel());
            uint8_t pulses;
            if (controller.takeBeepRequest(pulses)) sn8Link.beep(pulses);
            if (controller.clearFaultRequested() && sn8Link.clearFault())
              controller.clearFaultRequestHandled();
            const bool responseValid = sn8Link.poll();
            if (responseValid) controller.onTelemetry(sn8Link.telemetry());
            blackBoxRecorder.observe(makeBlackBoxSnapshot(
                now, static_cast<uint32_t>(time(nullptr)), responseValid,
                expectedOutputs, havePreviousProcessOutputs));
            previousProcessOutputs = requestedOutputs;
            havePreviousProcessOutputs = true;
          }
          controlStackFreeBytes = uxTaskGetStackHighWaterMark(nullptr);
        }
      }
      vTaskDelay(pdMS_TO_TICKS(1));
    }
  }

}

void setup()
{
  runtimeMutex = xSemaphoreCreateRecursiveMutex();
  configASSERT(runtimeMutex);
  bootMs = millis();
  pinMode(Sn8Link::kCsGpio, INPUT);
  pinMode(Sn8Link::kClockGpio, INPUT);
  pinMode(Sn8Link::kMisoGpio, INPUT);
  pinMode(Sn8Link::kMosiGpio, INPUT);
  Serial.begin(115200);
  delay(500);
  Serial.println("\nSUNLU S2 S3 main-brain controller");
  otaRecovery.begin();

  systemPreferences.begin("sunlu-ota", false);
  wifiSsid = systemPreferences.getString("ssid", "");
  wifiPassword = systemPreferences.getString("wifi-pass", "");
  otaPassword = systemPreferences.getString("ota-pass", "");
  if (otaPassword.isEmpty() && strlen(SUNLU_INITIAL_OTA_PASSWORD))
  {
    otaPassword = SUNLU_INITIAL_OTA_PASSWORD;
    systemPreferences.putString("ota-pass", otaPassword);
  }
  commandKey = systemPreferences.getString("command-key", "");
  const auto *app = esp_ota_get_app_description();
  for (unsigned i=0; i<8; ++i) snprintf(buildId+2*i, 3, "%02x", app->app_elf_sha256[i]);
  apiToken = systemPreferences.getString("api-token", "");
  if (apiToken.length() != 32)
  {
    apiToken = generateToken();
    systemPreferences.putString("api-token", apiToken);
  }

  controller.begin();
  blackBoxRecorder.begin();
  mqttManager.begin(mqttDeviceSuffix());
  if (!connectWifi())
  {
    startSetupPortal();
    return;
  }
  configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
  observedWifiConnected = true;
  observedWifiRssi = static_cast<int16_t>(WiFi.RSSI());
  startOta();
  sn8Link.begin();
  configureControlServer();
  const BaseType_t created = xTaskCreatePinnedToCore(controlTask, "sunlu-control", 12288,
                                                    nullptr, 2, &controlTaskHandle, 1);
  if (created != pdPASS) {
    sn8Link.end();
    Serial.println("Control task could not start; outputs remain fail-safe");
    return;
  }
  Serial.printf("Control: http://%s.local/\n", kHostname);
}

void loop()
{
  if (otaActive)
    ArduinoOTA.handle();
  if (setupPortalActive)
  {
    dnsServer.processNextRequest();
    webServer.handleClient();
    otaRecovery.tick(millis(), false, false, sn8Link.telemetry());
    delay(1);
    return;
  }
  maintainWifi();
  controller.checkpoint(runtimeMutex);
  controller.processPersistence(runtimeMutex);
  blackBoxRecorder.process(millis());
  webServer.handleClient();
  acceptSseClient();
  processMqttCommands();
  ControllerSettings settingsSnapshot;
  uint32_t completionSequence;
  const char *completionReason;
  Sn8Telemetry telemetrySnapshot;
  {
    RuntimeGuard guard;
    telemetrySnapshot = sn8Link.telemetry();
    settingsSnapshot = controller.settings();
    completionSequence = controller.completionSequence();
    completionReason = controller.completionReason();
  }
  otaRecovery.tick(millis(), WiFi.status() == WL_CONNECTED, controlServerReady,
                   telemetrySnapshot);
  const uint32_t now = millis();
  if (mqttManager.tick(now, settingsSnapshot))
    mqttManager.publishState(currentStatusJson(), settingsSnapshot,
                             completionSequence, completionReason);
  sendSse();
  delay(1);
}
