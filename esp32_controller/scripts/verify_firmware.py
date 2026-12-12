#!/usr/bin/env python3
"""Offline architecture and safety checks for the S3 main-brain firmware."""

from __future__ import annotations

import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SN8_ROOT = ROOT.parent / "sn8_firmware"


def require(text: str, *needles: str) -> None:
    for needle in needles:
        assert needle in text, f"missing required firmware feature: {needle}"


def macro_int(text: str, name: str) -> int:
    match = re.search(rf"#define\s+{re.escape(name)}\s+(\d+)u?", text)
    assert match, f"missing integer macro {name}"
    return int(match.group(1))


def verify_protocol(c3_link: str, c3_header: str, sn8: str) -> None:
    assert "constexpr uint8_t kProtocolVersion = 3;" in c3_link
    assert "static constexpr size_t kFrameBytes = 32;" in c3_header
    assert macro_int(sn8, "LINK_VERSION") == 3
    assert macro_int(sn8, "LINK_REQUEST_BYTES") == 32
    assert macro_int(sn8, "LINK_RESPONSE_BYTES") == 32
    require(
        c3_header,
        "kCsGpio = 10",
        "kClockGpio = 11",
        "kMisoGpio = 12",
        "kMosiGpio = 13",
        "kClockHz = 100000",
    )
    require(
        c3_link,
        "SPISettings(kClockHz, MSBFIRST, SPI_MODE0)",
        "delayMicroseconds(30);",
        "spi_.transferBytes(transmit, receive, kFrameBytes)",
        "frame[kFrameBytes - 1] = crc8(frame, kFrameBytes - 1)",
        "(crc << 1) ^ 0x07",
        "previousSequence_",
        "beepEventSequence_",
        "controlEventSequence_",
    )
    for offset in (5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 19, 20, 21, 22, 23,
                   24, 25, 26, 27, 28, 29, 30):
        assert f"response[{offset}]" in c3_link, f"S3 does not consume response byte {offset}"
    assert "telemetry_.buttonCounts[i] = response[15 + i]" in c3_link
    assert "crc8(response, kFrameBytes - 1) != response[kFrameBytes - 1]" in c3_link


def verify_safety(main: str, controller: str, safety_monitor: str, c3_link: str, sn8: str) -> None:
    output_interval = int(re.search(r"kProcessIntervalMs\s*=\s*(\d+)", main).group(1))
    timeout_ticks = macro_int(sn8, "EXEC_LINK_TIMEOUT_100MS")
    assert output_interval * 2 < timeout_ticks * 100, "actuator heartbeat margin is too small"
    require(
        main,
        "ArduinoOTA.onStart",
        "sn8Link.end();",
        "SPI pins released; executor will fail safe",
        'extern "C" bool verifyRollbackLater() { return true; }',
        'action == "firmware_rollback"',
        'webServer.arg("confirm") != "ROLLBACK"',
    )
    recovery = (ROOT / "src" / "ota_recovery.cpp").read_text()
    require(
        recovery,
        "ESP_OTA_IMG_PENDING_VERIFY",
        "esp_ota_mark_app_valid_cancel_rollback()",
        "esp_ota_mark_app_invalid_rollback_and_reboot()",
        "esp_ota_check_rollback_is_possible()",
        "esp_ota_set_boot_partition(fallback)",
        "telemetry.transactions >= 50",
        "nowMs - telemetry.receivedAtMs <= 500",
    )
    require(
        c3_link,
        "pinMode(kCsGpio, INPUT);",
        "pinMode(kClockGpio, INPUT);",
        "pinMode(kMisoGpio, INPUT);",
        "pinMode(kMosiGpio, INPUT);",
    )
    require(
        sn8,
        "Only a complete, versioned, range-checked and CRC-checked process image",
        "executor_link_age_100ms >= EXEC_LINK_TIMEOUT_100MS",
        "measured_c < 80u",
        "measured_c < (uint8_t)(executor_target_c + 10u)",
        "system_state == STATE_RUNNING && sensor_valid && FAN",
        "executor_cooldown_seconds = EXEC_COOLDOWN_SECONDS",
        "frame_abort:",
    )
    # Status polling must not re-validate an entire OTA image under the control lock.
    status_body = recovery[recovery.index("String OtaRecovery::statusJson() const"):]
    assert "esp_ota_check_rollback_is_possible()" not in status_body
    require(recovery, "void OtaRecovery::refreshFallback()", "fallbackBuildCache_")
    ota_start = main[main.index("void startOta()"):main.index("String mqttDeviceSuffix()")]
    assert re.search(r"if \(otaPassword\.isEmpty\(\)\) \{[^}]*return;", ota_start)
    assert ota_start.index("ArduinoOTA.setPassword(") < ota_start.index("ArduinoOTA.begin()")
    setup_save = main[main.index("void saveSetup()"):main.index("String setupAccessPointName()")]
    require(setup_save, "newOtaPassword.isEmpty() && otaPassword.isEmpty()",
            '"OTA password required"')
    require(main, "xTaskCreatePinnedToCore(controlTask", "RuntimeGuard", "MSG_DONTWAIT",
            "latestSseGeneration", "kSseWriteStallTimeoutMs",
            "streamHistoryJson(sendHttpChunkReleased",
            "streamStoredSessionJson(id, sendHttpChunk")
    assert "candidate.setTimeout(40)" not in main
    sse = main[main.index("void acceptSseClient()"):main.index("void showSetupPage()")]
    assert "readStringUntil" not in sse and ".print(" not in sse
    assert sn8.count("executor_link_age_100ms = 0u;") == 1
    require(controller, "temperatureTenthsC_ >= 780", "mode_ = ControllerMode::Fault")
    require(
        safety_monitor,
        "HeaterNotHeating",
        "TargetUnreachable",
        "UnexpectedHeating",
        "ImplausibleTemperatureChange",
        "SensorOutOfRange",
        "ControllerOvertemperature",
        "Sn8Fault",
        "Sn8LinkLost",
        "kHeaterResponseWindowMs = 5UL * 60UL * 1000UL",
        "kUnreachableWarmupMs = 20UL * 60UL * 1000UL",
        "kUnexpectedHeatingWindowMs = 10UL * 60UL * 1000UL",
    )
    require(
        controller,
        'preferences_.putBytes("safety-events"',
        "StoredSafetyEvents",
        "saveSafetyEvents()",
        "updateSafety(nowMs, epochSeconds)",
        "safetyEventsJson",
    )
    assert "FLASH_WRITE_ENABLED=0" in (SN8_ROOT / "platformio.ini").read_text()


def verify_features(main: str, controller: str, header: str, page: str) -> None:
    require(
        main,
        'WebServer webServer(80)',
        'WiFiServer sseServer(81)',
        'webServer.on("/api/status"',
        'webServer.on("/api/config"',
        'webServer.on("/api/history"',
        'webServer.on("/api/history/session"',
        'webServer.on("/api/history/csv"',
        'webServer.on("/api/safety/events"',
        'webServer.on("/api/black-box"',
        'webServer.on("/metrics"',
        'webServer.on("/api/command"',
        'action == "schedule"',
        'action == "keep_dry"',
        'action == "keep_dry_limits"',
        'action == "fan_cooldown"',
        'action == "mqtt"',
        'action == "autotune"',
        'action == "accept_autotune"',
        'action == "reject_autotune"',
        'action == "preview_led"',
    )
    assert 'webServer.authenticate(' not in main
    assert 'requestAuthentication(' not in main
    assert 'webPassword' not in main
    metrics_handler = main[main.index("void handleBlackBox()"):
                           main.index("void handleStoredSession()")]
    assert metrics_handler.count("RuntimeRelease release;") == 2, \
        "large metrics and black-box responses must be built outside the control lock"
    metrics_builder = main[main.index("String prometheusMetrics()"):
                           main.index("String currentStatusJson()")]
    metrics_formatting = metrics_builder[metrics_builder.index("String text;"):]
    assert "controller." not in metrics_formatting and "sn8Link." not in metrics_formatting, \
        "Prometheus response formatting must use the bounded scalar snapshot"
    require(
        header,
        "constexpr size_t kProfileCount = 8",
        "constexpr size_t kHistorySamples = 720",
        "constexpr size_t kSessionSummaryCount = 12",
        "constexpr size_t kSafetyEventCount = 32",
        "scheduledStartEpoch",
        "PidSettings",
        "AutotuneState",
        "acceptAutotuneProposal",
        "rejectAutotuneProposal",
        "fanCooldownMode",
    )
    black_box = (ROOT / "src" / "black_box.cpp").read_text()
    detector = (ROOT / "src" / "black_box_detector.h").read_text()
    require(
        black_box,
        'LittleFS.open(kStoragePath, FILE_READ)',
        'LittleFS.rename(kTemporaryPath, kStoragePath)',
        'legacy.begin("sunlu-blackbox", false)',
        "xQueueSend(queue_",
        "xQueueReceive(queue_",
        "kContextIntervalMs = 10000",
        "kEventCooldownSeconds = 60",
        "sunlu_s2_black_box_events_total",
    )
    require(
        detector,
        "ControlGap1500",
        "OutputMismatch",
        "kOutputMismatchFrames = 5",
        "normalWrap",
    )
    require(
        controller,
        'preferences_.begin("sunlu-control", false)',
        'preferences_.putBytes("settings"',
        'storage.putBytes("summaries"',
        "kSettingsVersion = kControllerSettingsSchema",
        "keepDryHysteresisRh",
        "keepDryHeating_ = true",
        "mode_ = ControllerMode::KeepDry;",
        "completeDrying(0, 1, epochSeconds)",
        "updateSmartDry(nowMs, epochSeconds)",
        "smartDryEligible",
        "completionReasonName",
        "setCalibration",
        'preferences_.putShort("cal-temp"',
        'preferences_.putShort("cal-rh"',
        "kAutotuneTestSeconds = 45UL * 60UL",
        "kAutotuneSettleSeconds = 5UL * 60UL",
        "kAutotuneMaximumStartC = 35",
        "temperatureTenthsC_ > maximumStartTenths",
        "sTune::NoOvershoot_PI",
        "pidTuner_.Configure",
        "calculateConservativeImcPi",
        "temperaturePi_.update(error, settings_.pid.kp, settings_.pid.ki)",
        "temperaturePi_.reset()",
        "integral_duty",
        "holding_bias_learned",
        "if (!tuned.valid)",
        "autotune_.proposedKp = tuned.kp",
        "autotune_.proposalAvailable = true",
        "autotune_.proposalAvailable ||",
        "acceptAutotuneProposal",
        "rejectAutotuneProposal",
        "proposal_available",
        "proposed_kp",
        "j += String(settings_.pid.ki, 4)",
        "j += String(autotune_.processGain, 5)",
        "temperatureFromRaw",
        "humidityFromRaw",
        "kDisplayTemperatureHysteresisTenths = 11",
        "kDisplayTemperatureDwellMs = 5000",
        "LittleFS.begin(true)",
        "kStoredSessionSlots = 5",
        "header.samplesChecksum",
        "header.headerChecksum",
        "persistSession(summary)",
        "storedSessionJson",
        "streamStoredSessionJson",
        "streamHistoryJson",
        "sessionCsv",
        "streamSessionCsv",
        "candidate.startedEpoch == summary.startedEpoch",
        "lcd_temperature_c",
        "telemetry.localHumidityRh",
        "beginFanCooldown",
        "deltas[i] > 3",
        "raw_temperature_adc",
        "sn8_local_humidity_rh",
        "button_counts",
        "reset_reason",
        "led_patterns::pattern",
        "led_patterns::lcdMode",
    )
    assert not re.search(r"j \\+= [^;]+, [0-9]+;", controller), \
        "comma expressions silently discard requested JSON float precision"
    update_tune = controller[controller.index("void DryerController::updateAutotune"):
                             controller.index("void DryerController::updatePid")]
    assert "saveSettings()" not in update_tune, \
        "model identification must not persist proposed gains automatically"
    assert "settings_.pid" not in update_tune, \
        "model identification must not overwrite the active PI gains"
    require(
        page,
        "new EventSource",
        "Drying graph",
        "programRows",
        "Unsaved preset changes",
        "Save changes",
        "startProgram",
        "scheduledProfileIndex",
        "Delayed start",
        "Global keep-dry limits",
        "Temperature control",
        "Temperature autotune",
        "Tuning target °C",
        "Start autotune",
        "updateAutotuneStart",
        "0 hours = run without a timer.",
        "program-schedule-label",
        "Accept proposed gains",
        "Reject proposal",
        "Autotune output",
        "accept_autotune",
        "reject_autotune",
        "Diagnostics and history",
        "Session history",
        "Safety events",
        "refreshSafetyEvents",
        "All checks OK",
        "Graph session",
        "Compare with",
        "Download CSV",
        "loadGraphSessions",
        "renderProgramRows",
        "previewLed",
        "Reverse orbit",
        "Heat-up progress",
        "Time remaining",
        "Alternating halves",
        "Custom animation",
        "Auto</button>",
        "Light</button>",
        "Dark</button>",
        "previewCustomLed",
        "saveCustomLed",
        "spi_response_crc_errors",
        "sn8_frame_aborts",
        "saveKeepDryLimits",
        "saveMqtt",
        "MQTT and Home Assistant",
        "streamHealthy",
    )
    assert "setInterval(()=>{if(lastStreamMessage" in page, "SSE health watchdog missing"
    assert "setInterval(api" not in page and "setInterval(fetch" not in page, \
        "control page must use its live SSE stream, not polling"


def verify_led_presets(main: str, patterns: str) -> None:
    require(
        main,
        'parseLongArg("led", 0, led_patterns::kMaximumMode',
        'parseLongArg("value", 0, led_patterns::kMaximumMode',
    )
    require(
        patterns,
        "kMaximumMode = kCustom",
        "case kBounce:",
        "case kOrbit:",
        "case kReverseOrbit:",
        "case kComet:",
        "case kHeatProgress:",
        "case kTimeRemaining:",
        "case kAlternatingHalves:",
        "case kSolid:",
        "inline uint16_t customPattern",
        "inline uint8_t lcdMode",
    )
    require(
        main,
        'action == "custom_led"',
        'action == "preview_custom_led"',
        "parseCustomLedFrames",
    )


def verify_mqtt(main: str, header: str, source: str, page: str, platformio: str) -> None:
    require(
        platformio,
        "bertmelis/espMqttClient@1.7.3",
    )
    require(
        header,
        "espMqttClient client_{1, 0}",
        "QueueHandle_t commandQueue_",
        "std::atomic<bool> connected_",
        "MqttCommandType",
    )
    require(
        source,
        'preferences_.begin("sunlu-mqtt", false)',
        'xQueueCreate(kCommandQueueDepth, sizeof(MqttCommand))',
        'xQueueSend(commandQueue_',
        'xQueueReceive(commandQueue_',
        'setWill(availabilityTopic_.c_str(), 1, true',
        'client_.subscribe(commandTopic("#").c_str(), 1)',
        'config_.discoveryPrefix + "/status"',
        '"/device/" + deviceId_ + "/config"',
        'jsonEscape(config_.baseTopic + "/state")',
        'jsonEscape(config_.baseTopic + "/availability")',
        'component("temperature", "sensor"',
        'component("fan", "binary_sensor"',
        'component("safety_warning", "binary_sensor"',
        'component("safety_last_event", "sensor"',
        'component("profile", "select"',
        'component("target", "number"',
        'component("start", "button"',
        'commandTopic("start")',
        'commandTopic("stop")',
        'commandTopic("profile")',
        'commandTopic("target")',
        'commandTopic("duration")',
        '\\"password_set\\"',
    )
    assert '\\"~\\":' not in source, \
        "Home Assistant device discovery rejects a root-level base-topic abbreviation"
    config_json = source[source.index("String MqttManager::configJson"):
                         source.index("String MqttManager::statusJson")]
    assert "jsonEscape(config_.password)" not in config_json, \
        "MQTT password must never be returned by the configuration API"
    message_handler = source[source.index("void MqttManager::handleMessage"):
                             source.index("bool MqttManager::takeCommand")]
    assert "controller." not in message_handler, \
        "MQTT worker callback must queue commands instead of mutating the controller"
    require(
        main,
        'webServer.on("/api/mqtt/discovery"',
        "processMqttCommands()",
        "mqttManager.tick(now, settingsSnapshot)",
        "settingsSnapshot = controller.settings();",
    )
    require(
        page,
        'id="mqttPassword" type="password"',
        "Passwords are stored locally and never returned by the API",
        "clear_password",
    )


def verify_temperature_table(controller: str) -> None:
    match = re.search(r"kTemperatureThresholds\[61\]\s*=\s*\{([^}]+)\}", controller, re.S)
    assert match
    values = [int(value) for value in re.findall(r"\d+", match.group(1))]
    assert len(values) == 61
    assert all(a > b for a, b in zip(values, values[1:])), "NTC table must be strictly monotonic"
    assert values[0] == 3532 and values[-1] == 1558


def main() -> None:
    main_cpp = (ROOT / "src" / "main.cpp").read_text()
    controller_cpp = (ROOT / "src" / "controller.cpp").read_text()
    controller_h = (ROOT / "src" / "controller.h").read_text()
    led_patterns = (ROOT / "src" / "led_patterns.h").read_text()
    safety_monitor = (ROOT / "src" / "safety_monitor.h").read_text()
    link_cpp = (ROOT / "src" / "sn8_link.cpp").read_text()
    link_h = (ROOT / "src" / "sn8_link.h").read_text()
    page = (ROOT / "src" / "web_ui.h").read_text()
    mqtt_header = (ROOT / "src" / "mqtt_manager.h").read_text()
    mqtt_source = (ROOT / "src" / "mqtt_manager.cpp").read_text()
    platformio = (ROOT / "platformio.ini").read_text()
    sn8 = (SN8_ROOT / "src" / "main.c").read_text()

    verify_protocol(link_cpp, link_h, sn8)
    verify_safety(main_cpp, controller_cpp, safety_monitor, link_cpp, sn8)
    verify_features(main_cpp, controller_cpp, controller_h, page)
    verify_led_presets(main_cpp, led_patterns)
    verify_mqtt(main_cpp, mqtt_header, mqtt_source, page, platformio)
    # Finished runs only snapshot RAM; flash writes belong to the unlocked loop consumer.
    finish = controller_cpp[controller_cpp.index("void DryerController::finishSession"):
                            controller_cpp.index("const char *DryerController::completionReasonName")]
    enqueue = controller_cpp[controller_cpp.index("void DryerController::persistSession"):
                             controller_cpp.index("void DryerController::processPersistence")]
    completion = controller_cpp[controller_cpp.index("void DryerController::recordCompletion"):
                                controller_cpp.index("void DryerController::completeDrying")]
    for body in (finish, enqueue, completion):
        assert "preferences_.put" not in body and "LittleFS." not in body
    require(main_cpp, "controller.processPersistence(runtimeMutex);")
    require(controller_cpp, "sessionSaves.reserve()", "sessionSaves.publish(sessionSaveSlot_)",
            "sessionSaves.finish(slot, ok)", "completionSequence_ == completion")
    verify_temperature_table(controller_cpp)
    assert 'preferences_.getBytes("hold-duty"' not in controller_cpp
    assert 'preferences_.putBytes("hold-duty"' not in controller_cpp
    assert "pidController_" not in controller_cpp
    print("Verification passed: SPI-v3 safety, persistent safety/black-box diagnostics, Prometheus/Grafana monitoring, session history/CSV, Web/SSE features, LED presets, PI/autotune, queued MQTT control, secret-safe configuration, and Home Assistant device discovery.")


if __name__ == "__main__":
    main()
