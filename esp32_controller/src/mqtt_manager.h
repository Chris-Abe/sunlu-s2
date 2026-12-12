#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <espMqttClient.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include <atomic>

#include "controller.h"

enum class MqttCommandType : uint8_t
{
  Start,
  Stop,
  Profile,
  Target,
  Duration
};

struct MqttCommand
{
  MqttCommandType type;
  int32_t value = 0;
  char text[16]{};
};

class MqttManager
{
public:
  MqttManager();
  void begin(const String &deviceSuffix);
  bool configure(bool enabled, const String &host, uint16_t port,
                 const String &username, const String &password,
                 bool clearPassword, const String &baseTopic,
                 const String &discoveryPrefix);
  bool tick(uint32_t nowMs, const ControllerSettings &settings);
  void publishState(const String &statusJson, const ControllerSettings &settings,
                    uint32_t completionSequence, const char *completionReason);
  bool takeCommand(MqttCommand &command);
  void requestStatePublish() { stateRequested_ = true; }
  String configJson() const;
  String statusJson() const;
  String discoveryJson(const ControllerSettings &settings) const { return buildDiscovery(settings); }

private:
  struct Config
  {
    bool enabled = false;
    String host;
    uint16_t port = 1883;
    String username;
    String password;
    String baseTopic;
    String discoveryPrefix = "homeassistant";
  };

  static String jsonEscape(const String &value);
  static String normalizedTopic(const String &value);
  static bool validTopic(const String &value, size_t maximumLength);
  static uint32_t profileSignature(const ControllerSettings &settings);
  void loadConfig();
  void saveConfig();
  void applyClientConfig();
  void handleConnect(bool sessionPresent);
  void handleDisconnect(espMqttClientTypes::DisconnectReason reason);
  void handleMessage(const char *topic, const uint8_t *payload, size_t length,
                     size_t index, size_t total);
  void publishAvailability(const char *value);
  void publishDiscovery(const ControllerSettings &settings);
  String buildDiscovery(const ControllerSettings &settings) const;
  String stateWithProfile(const String &statusJson,
                          const ControllerSettings &settings) const;
  bool enqueueCommand(const MqttCommand &command);
  String commandTopic(const char *suffix) const;
  String discoveryTopic() const;

  Preferences preferences_;
  Config config_;
  // The MQTT worker is deliberately pinned to Core 0. Dryer control and the
  // SN8 process-image loop remain on Arduino's Core 1 loop task.
  espMqttClient client_{1, 0};
  QueueHandle_t commandQueue_ = nullptr;
  String clientId_;
  String deviceId_;
  String availabilityTopic_;
  String willPayload_ = "offline";
  std::atomic<bool> connected_{false};
  std::atomic<bool> connectEvent_{false};
  std::atomic<bool> disconnectEvent_{false};
  std::atomic<bool> discoveryRequested_{false};
  std::atomic<int> lastDisconnectReason_{0};
  bool clientConfigDirty_ = true;
  bool stateRequested_ = true;
  uint32_t nextConnectMs_ = 0;
  uint32_t lastStatePublishMs_ = 0;
  uint32_t lastProfileSignature_ = 0;
  uint32_t lastCompletionSequence_ = 0;
  bool completionInitialized_ = false;
};
