#include "mqtt_manager.h"

#include <WiFi.h>

namespace
{
  constexpr uint32_t kReconnectDelayMs = 5000;
  constexpr uint32_t kStateIntervalMs = 1000;
  constexpr size_t kCommandQueueDepth = 8;

  bool parseInteger(const char *text, long minimum, long maximum, long &result)
  {
    if (!text || !*text)
      return false;
    char *end = nullptr;
    const long parsed = strtol(text, &end, 10);
    if (!end || *end != '\0' || parsed < minimum || parsed > maximum)
      return false;
    result = parsed;
    return true;
  }
}

MqttManager::MqttManager() = default;

String MqttManager::jsonEscape(const String &value)
{
  String escaped;
  escaped.reserve(value.length() + 8);
  for (size_t i = 0; i < value.length(); ++i)
  {
    const char c = value[i];
    switch (c)
    {
    case '\\': escaped += F("\\\\"); break;
    case '"': escaped += F("\\\""); break;
    case '\n': escaped += F("\\n"); break;
    case '\r': escaped += F("\\r"); break;
    case '\t': escaped += F("\\t"); break;
    default:
      if (static_cast<uint8_t>(c) >= 0x20)
        escaped += c;
      break;
    }
  }
  return escaped;
}

String MqttManager::normalizedTopic(const String &value)
{
  String topic = value;
  topic.trim();
  while (topic.startsWith("/")) topic.remove(0, 1);
  while (topic.endsWith("/")) topic.remove(topic.length() - 1);
  return topic;
}

bool MqttManager::validTopic(const String &value, size_t maximumLength)
{
  return !value.isEmpty() && value.length() <= maximumLength &&
         value.indexOf('#') < 0 && value.indexOf('+') < 0 &&
         value.indexOf('\n') < 0 && value.indexOf('\r') < 0;
}

uint32_t MqttManager::profileSignature(const ControllerSettings &settings)
{
  uint32_t hash = 2166136261u;
  for (size_t p = 0; p < kProfileCount; ++p)
  {
    for (const char *c = settings.profiles[p].name; *c; ++c)
    {
      hash ^= static_cast<uint8_t>(*c);
      hash *= 16777619u;
    }
    hash ^= p;
    hash *= 16777619u;
  }
  return hash;
}

void MqttManager::begin(const String &deviceSuffix)
{
  deviceId_ = "sunlu_s2_" + deviceSuffix;
  deviceId_.toLowerCase();
  clientId_ = "sunlu-s2-" + deviceSuffix.substring(deviceSuffix.length() > 6 ? deviceSuffix.length() - 6 : 0);
  commandQueue_ = xQueueCreate(kCommandQueueDepth, sizeof(MqttCommand));
  preferences_.begin("sunlu-mqtt", false);
  loadConfig();
  if (config_.baseTopic.isEmpty())
  {
    config_.baseTopic = "sunlu_s2/" + deviceSuffix;
    config_.baseTopic.toLowerCase();
    saveConfig();
  }

  client_.onConnect([this](bool sessionPresent) { handleConnect(sessionPresent); });
  client_.onDisconnect([this](espMqttClientTypes::DisconnectReason reason) { handleDisconnect(reason); });
  client_.onMessage([this](const espMqttClientTypes::MessageProperties &, const char *topic,
                           const uint8_t *payload, size_t len, size_t index, size_t total)
                    { handleMessage(topic, payload, len, index, total); });
  client_.setKeepAlive(30).setCleanSession(true).setTimeout(5);
  clientConfigDirty_ = true;
}

void MqttManager::loadConfig()
{
  config_.enabled = preferences_.getBool("enabled", false);
  config_.host = preferences_.getString("host", "");
  config_.port = preferences_.getUShort("port", 1883);
  config_.username = preferences_.getString("user", "");
  config_.password = preferences_.getString("pass", "");
  config_.baseTopic = normalizedTopic(preferences_.getString("base", ""));
  config_.discoveryPrefix = normalizedTopic(preferences_.getString("discovery", "homeassistant"));
  if (!validTopic(config_.discoveryPrefix, 48)) config_.discoveryPrefix = "homeassistant";
  if (!config_.baseTopic.isEmpty() && !validTopic(config_.baseTopic, 80)) config_.baseTopic = "";
  if (config_.port == 0) config_.port = 1883;
  if (config_.host.isEmpty() || config_.host.length() > 96) config_.enabled = false;
}

void MqttManager::saveConfig()
{
  preferences_.putBool("enabled", config_.enabled);
  preferences_.putString("host", config_.host);
  preferences_.putUShort("port", config_.port);
  preferences_.putString("user", config_.username);
  preferences_.putString("pass", config_.password);
  preferences_.putString("base", config_.baseTopic);
  preferences_.putString("discovery", config_.discoveryPrefix);
}

bool MqttManager::configure(bool enabled, const String &host, uint16_t port,
                            const String &username, const String &password,
                            bool clearPassword, const String &baseTopic,
                            const String &discoveryPrefix)
{
  String cleanHost = host;
  cleanHost.trim();
  String cleanBase = normalizedTopic(baseTopic);
  String cleanDiscovery = normalizedTopic(discoveryPrefix);
  if (cleanHost.length() > 96 || username.length() > 64 || password.length() > 96 ||
      (enabled && cleanHost.isEmpty()) || port == 0 ||
      !validTopic(cleanBase, 80) || !validTopic(cleanDiscovery, 48))
    return false;

  if (client_.connected())
  {
    // Leave the old device unavailable. If its discovery or base topic moves,
    // also delete the obsolete retained discovery document so Home Assistant
    // does not keep a duplicate device after the new config is published.
    if (cleanBase != config_.baseTopic || cleanDiscovery != config_.discoveryPrefix)
      client_.publish(discoveryTopic().c_str(), 1, true, "");
    publishAvailability("offline");
    client_.disconnect(false);
  }
  config_.enabled = enabled;
  config_.host = cleanHost;
  config_.port = port;
  config_.username = username;
  if (clearPassword)
    config_.password = "";
  else if (!password.isEmpty())
    config_.password = password;
  config_.baseTopic = cleanBase;
  config_.discoveryPrefix = cleanDiscovery;
  saveConfig();
  connected_ = false;
  clientConfigDirty_ = true;
  stateRequested_ = true;
  discoveryRequested_ = true;
  nextConnectMs_ = 0;
  return true;
}

void MqttManager::applyClientConfig()
{
  availabilityTopic_ = config_.baseTopic + "/availability";
  client_.setServer(config_.host.c_str(), config_.port)
      .setClientId(clientId_.c_str())
      .setWill(availabilityTopic_.c_str(), 1, true, willPayload_.c_str());
  if (config_.username.isEmpty())
    client_.setCredentials(nullptr, nullptr);
  else
    client_.setCredentials(config_.username.c_str(), config_.password.c_str());
  clientConfigDirty_ = false;
}

void MqttManager::handleConnect(bool)
{
  connected_ = true;
  connectEvent_ = true;
  lastDisconnectReason_ = 0;
}

void MqttManager::handleDisconnect(espMqttClientTypes::DisconnectReason reason)
{
  connected_ = false;
  disconnectEvent_ = true;
  lastDisconnectReason_ = static_cast<int>(reason);
}

String MqttManager::commandTopic(const char *suffix) const
{
  return config_.baseTopic + "/set/" + suffix;
}

String MqttManager::discoveryTopic() const
{
  return config_.discoveryPrefix + "/device/" + deviceId_ + "/config";
}

bool MqttManager::enqueueCommand(const MqttCommand &command)
{
  return commandQueue_ && xQueueSend(commandQueue_, &command, 0) == pdTRUE;
}

void MqttManager::handleMessage(const char *topic, const uint8_t *payload,
                                size_t length, size_t index, size_t total)
{
  if (!topic || index != 0 || length != total || total > 31)
    return;
  char value[32];
  memcpy(value, payload, length);
  value[length] = '\0';

  const String receivedTopic(topic);
  if (receivedTopic == config_.discoveryPrefix + "/status")
  {
    if (!strcmp(value, "online")) discoveryRequested_ = true;
    return;
  }

  MqttCommand command{};
  if (receivedTopic == commandTopic("start"))
    command.type = MqttCommandType::Start;
  else if (receivedTopic == commandTopic("stop"))
    command.type = MqttCommandType::Stop;
  else if (receivedTopic == commandTopic("profile"))
  {
    command.type = MqttCommandType::Profile;
    strncpy(command.text, value, sizeof(command.text) - 1);
  }
  else if (receivedTopic == commandTopic("target"))
  {
    long parsed;
    if (!parseInteger(value, 35, 70, parsed)) return;
    command.type = MqttCommandType::Target;
    command.value = parsed;
  }
  else if (receivedTopic == commandTopic("duration"))
  {
    long parsed;
    if (!parseInteger(value, 0, 99, parsed)) return;
    command.type = MqttCommandType::Duration;
    command.value = parsed;
  }
  else
    return;
  enqueueCommand(command);
}

bool MqttManager::takeCommand(MqttCommand &command)
{
  return commandQueue_ && xQueueReceive(commandQueue_, &command, 0) == pdTRUE;
}

void MqttManager::publishAvailability(const char *value)
{
  if (client_.connected())
    client_.publish(availabilityTopic_.c_str(), 1, true, value);
}

String MqttManager::buildDiscovery(const ControllerSettings &settings) const
{
  String j;
  j.reserve(8500);
  const String id = jsonEscape(deviceId_);
  j += F("{\"dev\":{\"ids\":[\""); j += id;
  j += F("\"],\"name\":\"SUNLU S2 Dryer\",\"mf\":\"SUNLU\",\"mdl\":\"FilaDryer S2 · ESP32-S3 controller\",\"sw\":\"");
  j += ::kFirmwareVersion;
  j += F("\"},\"o\":{\"name\":\"SUNLU S2 controller\",\"sw\":\"");
  j += ::kFirmwareVersion;
  j += F("\"},\"state_topic\":\""); j += jsonEscape(config_.baseTopic + "/state");
  j += F("\",\"availability_topic\":\""); j += jsonEscape(config_.baseTopic + "/availability");
  j += F("\",\"qos\":0,\"cmps\":{");

  auto component = [&](const char *key, const char *platform, const char *name)
  {
    j += '"'; j += key; j += F("\":{\"p\":\""); j += platform;
    j += F("\",\"name\":\""); j += name;
    j += F("\",\"unique_id\":\""); j += id; j += '_'; j += key; j += '"';
  };

  component("temperature", "sensor", "Temperature");
  j += F(",\"device_class\":\"temperature\",\"unit_of_measurement\":\"°C\",\"state_class\":\"measurement\",\"value_template\":\"{{ value_json.temperature_c }}\"},");
  component("humidity", "sensor", "Humidity");
  j += F(",\"device_class\":\"humidity\",\"unit_of_measurement\":\"%\",\"state_class\":\"measurement\",\"value_template\":\"{{ value_json.humidity_rh }}\"},");
  component("absolute_humidity", "sensor", "Absolute humidity");
  j += F(",\"unit_of_measurement\":\"g/m³\",\"state_class\":\"measurement\",\"value_template\":\"{{ value_json.absolute_humidity_g_m3 }}\"},");
  component("dew_point", "sensor", "Dew point");
  j += F(",\"device_class\":\"temperature\",\"unit_of_measurement\":\"°C\",\"state_class\":\"measurement\",\"value_template\":\"{{ value_json.dew_point_c }}\"},");
  component("moisture_trend", "sensor", "Moisture trend");
  j += F(",\"unit_of_measurement\":\"g/m³/h\",\"state_class\":\"measurement\",\"value_template\":\"{{ value_json.moisture_trend_g_m3_h if value_json.moisture_trend_ready else none }}\"},");
  component("drying_state", "sensor", "Drying state");
  j += F(",\"value_template\":\"{{ value_json.drying_state }}\"},");
  component("last_completion", "sensor", "Last completion");
  j += F(",\"value_template\":\"{{ value_json.completion.reason }}\"},");
  component("drying_complete", "event", "Drying complete");
  j += F(",\"event_topic\":\""); j += jsonEscape(config_.baseTopic + "/event/completion");
  j += F("\",\"event_types\":[\"timer\",\"moisture-stable\",\"manual-stop\",\"fault\"],\"value_template\":\"{{ value_json.event_type }}\"},");
  component("heater", "sensor", "Heater duty");
  j += F(",\"unit_of_measurement\":\"%\",\"state_class\":\"measurement\",\"value_template\":\"{{ (value_json.heater_duty * 100 / 255) | round(0) }}\"},");
  component("remaining", "sensor", "Remaining");
  j += F(",\"device_class\":\"duration\",\"unit_of_measurement\":\"s\",\"value_template\":\"{{ value_json.remaining_s }}\"},");
  component("mode", "sensor", "Mode");
  j += F(",\"value_template\":\"{{ value_json.mode }}\"},");
  component("fan", "binary_sensor", "Fan");
  j += F(",\"value_template\":\"{{ 'ON' if value_json.fan else 'OFF' }}\"},");
  component("cooldown", "binary_sensor", "Fan cooldown");
  j += F(",\"value_template\":\"{{ 'ON' if value_json.fan_cooldown_active else 'OFF' }}\"},");
  component("fault", "binary_sensor", "Fault");
  j += F(",\"device_class\":\"problem\",\"value_template\":\"{{ 'ON' if value_json.sn8_fault != 0 else 'OFF' }}\"},");
  component("safety_warning", "binary_sensor", "Safety warning");
  j += F(",\"device_class\":\"problem\",\"value_template\":\"{{ 'ON' if value_json.safety.warning else 'OFF' }}\"},");
  component("safety_last_event", "sensor", "Last safety event");
  j += F(",\"value_template\":\"{{ value_json.safety.last_event }}\"},");
  component("profile", "select", "Profile");
  j += F(",\"command_topic\":\""); j += jsonEscape(commandTopic("profile"));
  j += F("\",\"value_template\":\"{{ value_json.active_profile_name }}\",\"options\":[");
  for (size_t i = 0; i < kProfileCount; ++i)
  {
    if (i) j += ',';
    j += '"'; j += jsonEscape(settings.profiles[i].name); j += '"';
  }
  j += F("]},");
  component("target", "number", "Target temperature");
  j += F(",\"device_class\":\"temperature\",\"unit_of_measurement\":\"°C\",\"min\":35,\"max\":70,\"step\":1,\"mode\":\"box\",\"command_topic\":\"");
  j += jsonEscape(commandTopic("target"));
  j += F("\",\"value_template\":\"{{ value_json.target_c }}\"},");
  component("duration", "number", "Duration");
  j += F(",\"unit_of_measurement\":\"h\",\"min\":0,\"max\":99,\"step\":1,\"mode\":\"box\",\"command_topic\":\"");
  j += jsonEscape(commandTopic("duration"));
  j += F("\",\"value_template\":\"{{ value_json.duration_h }}\"},");
  component("start", "button", "Start drying");
  j += F(",\"command_topic\":\""); j += jsonEscape(commandTopic("start"));
  j += F("\",\"payload_press\":\"PRESS\"},");
  component("stop", "button", "Stop drying");
  j += F(",\"command_topic\":\""); j += jsonEscape(commandTopic("stop"));
  j += F("\",\"payload_press\":\"PRESS\"}}}");
  return j;
}

void MqttManager::publishDiscovery(const ControllerSettings &settings)
{
  if (!client_.connected()) return;
  const String payload = buildDiscovery(settings);
  client_.publish(discoveryTopic().c_str(), 1, true,
                  reinterpret_cast<const uint8_t *>(payload.c_str()), payload.length());
  lastProfileSignature_ = profileSignature(settings);
}

String MqttManager::stateWithProfile(const String &statusJson,
                                     const ControllerSettings &settings) const
{
  if (!statusJson.endsWith("}")) return statusJson;
  String state = statusJson;
  state.remove(state.length() - 1);
  state += F(",\"active_profile_name\":\"");
  state += jsonEscape(settings.profiles[min<uint8_t>(settings.activeProfile, kProfileCount - 1)].name);
  state += F("\"}");
  return state;
}

void MqttManager::publishState(const String &statusJson,
                               const ControllerSettings &settings,
                               uint32_t completionSequence,
                               const char *completionReason)
{
  if (!client_.connected()) return;
  const String topic = config_.baseTopic + "/state";
  const String state = stateWithProfile(statusJson, settings);
  client_.publish(topic.c_str(), 0, true,
                  reinterpret_cast<const uint8_t *>(state.c_str()), state.length());
  if (!completionInitialized_)
  {
    lastCompletionSequence_ = completionSequence;
    completionInitialized_ = true;
  }
  else if (completionSequence && completionSequence != lastCompletionSequence_)
  {
    String event = F("{\"event_type\":\"");
    event += jsonEscape(completionReason ? completionReason : "unknown");
    event += F("\",\"sequence\":"); event += completionSequence; event += '}';
    client_.publish((config_.baseTopic + "/event/completion").c_str(), 1, false,
                    reinterpret_cast<const uint8_t *>(event.c_str()), event.length());
    lastCompletionSequence_ = completionSequence;
  }
  lastStatePublishMs_ = millis();
  stateRequested_ = false;
}

bool MqttManager::tick(uint32_t nowMs, const ControllerSettings &settings)
{
  if (disconnectEvent_.exchange(false)) nextConnectMs_ = nowMs + kReconnectDelayMs;
  if (!config_.enabled || WiFi.status() != WL_CONNECTED)
  {
    if (client_.connected())
    {
      publishAvailability("offline");
      client_.disconnect(false);
    }
    return false;
  }

  if (client_.disconnected() && static_cast<int32_t>(nowMs - nextConnectMs_) >= 0)
  {
    if (clientConfigDirty_) applyClientConfig();
    nextConnectMs_ = nowMs + kReconnectDelayMs;
    client_.connect();
  }

  if (connectEvent_.exchange(false))
  {
    client_.subscribe(commandTopic("#").c_str(), 1);
    client_.subscribe((config_.discoveryPrefix + "/status").c_str(), 0);
    publishAvailability("online");
    discoveryRequested_ = true;
    stateRequested_ = true;
  }

  const uint32_t signature = profileSignature(settings);
  if (signature != lastProfileSignature_) discoveryRequested_ = true;
  if (connected_ && discoveryRequested_.exchange(false)) publishDiscovery(settings);
  return connected_ && (stateRequested_ || nowMs - lastStatePublishMs_ >= kStateIntervalMs);
}

String MqttManager::configJson() const
{
  String j;
  j.reserve(500);
  j += F("{\"enabled\":"); j += config_.enabled ? "true" : "false";
  j += F(",\"host\":\""); j += jsonEscape(config_.host);
  j += F("\",\"port\":"); j += config_.port;
  j += F(",\"username\":\""); j += jsonEscape(config_.username);
  j += F("\",\"password_set\":"); j += config_.password.isEmpty() ? "false" : "true";
  j += F(",\"base_topic\":\""); j += jsonEscape(config_.baseTopic);
  j += F("\",\"discovery_prefix\":\""); j += jsonEscape(config_.discoveryPrefix);
  j += F("\",\"connected\":"); j += connected_ ? "true" : "false";
  j += F("}");
  return j;
}

String MqttManager::statusJson() const
{
  String j;
  j.reserve(120);
  j += F("{\"enabled\":"); j += config_.enabled ? "true" : "false";
  j += F(",\"connected\":"); j += connected_ ? "true" : "false";
  j += F(",\"disconnect_reason\":"); j += lastDisconnectReason_.load();
  j += F("}");
  return j;
}
