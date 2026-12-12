#pragma once

#include <cstddef>
#include <cstdint>

namespace black_box
{
enum class Event : uint8_t
{
  Boot = 0,
  WifiLost,
  WifiRecovered,
  Sn8LinkLost,
  Sn8LinkRecovered,
  Sn8Restart,
  ControlGap100,
  ControlGap250,
  ControlGap1500,
  SpiResponseCrc,
  SpiSequence,
  Sn8Crc,
  Sn8FrameAbort,
  SseReadTimeout,
  SseWriteTimeout,
  OutputMismatch,
  SafetyWarning,
  Count
};

constexpr size_t kEventCount = static_cast<size_t>(Event::Count);
static_assert(kEventCount <= 32, "Event mask must fit in 32 bits");

constexpr uint32_t eventMask(Event event)
{
  return 1UL << static_cast<uint8_t>(event);
}

struct State
{
  bool wifiConnected = false;
  bool sn8Online = false;
  bool responseValid = false;
  uint16_t sn8UptimeSeconds = 0;
  uint32_t gapsOver100Ms = 0;
  uint32_t gapsOver250Ms = 0;
  uint32_t gapsOver1500Ms = 0;
  uint32_t spiResponseCrcErrors = 0;
  uint32_t spiSequenceErrors = 0;
  uint8_t sn8CrcErrors = 0;
  uint8_t sn8FrameAborts = 0;
  uint32_t sseReadTimeouts = 0;
  uint32_t sseWriteTimeouts = 0;
  uint32_t safetySequence = 0;
  uint8_t outputMismatchMask = 0;
};

struct Update
{
  uint32_t mask = 0;
  uint32_t delta[kEventCount]{};

  void add(Event event, uint32_t value = 1)
  {
    mask |= eventMask(event);
    delta[static_cast<size_t>(event)] = value;
  }
};

class Detector
{
 public:
  static constexpr uint8_t kOutputMismatchFrames = 5;

  Update update(const State &current)
  {
    Update result;
    if (!initialized_)
    {
      initialized_ = true;
      previous_ = current;
      result.add(Event::Boot);
      return result;
    }

    if (current.wifiConnected != previous_.wifiConnected)
      result.add(current.wifiConnected ? Event::WifiRecovered : Event::WifiLost);
    if (current.sn8Online != previous_.sn8Online)
      result.add(current.sn8Online ? Event::Sn8LinkRecovered : Event::Sn8LinkLost);

    if (current.responseValid && previous_.responseValid && current.sn8Online &&
        previous_.sn8Online && current.sn8UptimeSeconds < previous_.sn8UptimeSeconds)
    {
      const bool normalWrap = previous_.sn8UptimeSeconds > 65000 &&
                              current.sn8UptimeSeconds < 100;
      if (!normalWrap)
        result.add(Event::Sn8Restart);
    }

    const uint32_t gap1500 = current.gapsOver1500Ms - previous_.gapsOver1500Ms;
    const uint32_t gap250 = current.gapsOver250Ms - previous_.gapsOver250Ms;
    const uint32_t gap100 = current.gapsOver100Ms - previous_.gapsOver100Ms;
    if (gap1500)
      result.add(Event::ControlGap1500, gap1500);
    else if (gap250)
      result.add(Event::ControlGap250, gap250);
    else if (gap100)
      result.add(Event::ControlGap100, gap100);

    addCounter(result, Event::SpiResponseCrc, current.spiResponseCrcErrors,
               previous_.spiResponseCrcErrors);
    addCounter(result, Event::SpiSequence, current.spiSequenceErrors,
               previous_.spiSequenceErrors);
    addCounter8(result, Event::Sn8Crc, current.sn8CrcErrors,
                previous_.sn8CrcErrors);
    addCounter8(result, Event::Sn8FrameAbort, current.sn8FrameAborts,
                previous_.sn8FrameAborts);
    addCounter(result, Event::SseReadTimeout, current.sseReadTimeouts,
               previous_.sseReadTimeouts);
    addCounter(result, Event::SseWriteTimeout, current.sseWriteTimeouts,
               previous_.sseWriteTimeouts);
    addCounter(result, Event::SafetyWarning, current.safetySequence,
               previous_.safetySequence);

    if (current.responseValid && current.outputMismatchMask)
    {
      if (mismatchFrames_ < kOutputMismatchFrames)
        ++mismatchFrames_;
      if (mismatchFrames_ == kOutputMismatchFrames && !mismatchLatched_)
      {
        mismatchLatched_ = true;
        result.add(Event::OutputMismatch, current.outputMismatchMask);
      }
    }
    else
    {
      mismatchFrames_ = 0;
      mismatchLatched_ = false;
    }

    previous_ = current;
    return result;
  }

 private:
  static void addCounter(Update &result, Event event, uint32_t current,
                         uint32_t previous)
  {
    const uint32_t delta = current - previous;
    if (delta)
      result.add(event, delta);
  }

  static void addCounter8(Update &result, Event event, uint8_t current,
                          uint8_t previous)
  {
    const uint8_t delta = static_cast<uint8_t>(current - previous);
    if (delta)
      result.add(event, delta);
  }

  bool initialized_ = false;
  bool mismatchLatched_ = false;
  uint8_t mismatchFrames_ = 0;
  State previous_{};
};
}
