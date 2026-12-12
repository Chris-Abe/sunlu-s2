#include <cassert>
#include <cstdint>
#include <iostream>

#include "../src/black_box_detector.h"

using black_box::Detector;
using black_box::Event;
using black_box::State;

static bool has(const black_box::Update &update, Event event)
{
  return update.mask & black_box::eventMask(event);
}

int main()
{
  Detector detector;
  State state;
  state.wifiConnected = true;
  state.sn8Online = true;
  state.responseValid = true;
  state.sn8UptimeSeconds = 100;
  assert(has(detector.update(state), Event::Boot));

  state.wifiConnected = false;
  assert(has(detector.update(state), Event::WifiLost));
  state.wifiConnected = true;
  assert(has(detector.update(state), Event::WifiRecovered));
  state.sn8Online = false;
  assert(has(detector.update(state), Event::Sn8LinkLost));
  state.sn8Online = true;
  assert(has(detector.update(state), Event::Sn8LinkRecovered));

  state.sn8UptimeSeconds = 101;
  detector.update(state);
  state.sn8UptimeSeconds = 1;
  assert(has(detector.update(state), Event::Sn8Restart));
  state.sn8UptimeSeconds = 65510;
  detector.update(state);
  state.sn8UptimeSeconds = 4;
  assert(!has(detector.update(state), Event::Sn8Restart));

  state.gapsOver100Ms = 1;
  state.gapsOver250Ms = 1;
  auto update = detector.update(state);
  assert(has(update, Event::ControlGap250));
  assert(!has(update, Event::ControlGap100));
  state.gapsOver100Ms = 2;
  state.gapsOver250Ms = 2;
  state.gapsOver1500Ms = 1;
  update = detector.update(state);
  assert(has(update, Event::ControlGap1500));
  assert(!has(update, Event::ControlGap250));

  state.spiResponseCrcErrors += 3;
  state.spiSequenceErrors += 2;
  state.sn8CrcErrors = 255;
  state.sn8FrameAborts = 254;
  state.sseReadTimeouts += 1;
  state.sseWriteTimeouts += 2;
  state.safetySequence += 1;
  update = detector.update(state);
  assert(update.delta[static_cast<size_t>(Event::SpiResponseCrc)] == 3);
  assert(update.delta[static_cast<size_t>(Event::SpiSequence)] == 2);
  assert(update.delta[static_cast<size_t>(Event::SseReadTimeout)] == 1);
  assert(update.delta[static_cast<size_t>(Event::SseWriteTimeout)] == 2);
  assert(has(update, Event::SafetyWarning));

  state.sn8CrcErrors = 1;
  state.sn8FrameAborts = 1;
  update = detector.update(state);
  assert(update.delta[static_cast<size_t>(Event::Sn8Crc)] == 2);
  assert(update.delta[static_cast<size_t>(Event::Sn8FrameAbort)] == 3);

  state.outputMismatchMask = 0x04;
  for (uint8_t frame = 1; frame < Detector::kOutputMismatchFrames; ++frame)
    assert(!has(detector.update(state), Event::OutputMismatch));
  update = detector.update(state);
  assert(has(update, Event::OutputMismatch));
  assert(update.delta[static_cast<size_t>(Event::OutputMismatch)] == 0x04);
  assert(!has(detector.update(state), Event::OutputMismatch));
  state.outputMismatchMask = 0;
  detector.update(state);
  state.outputMismatchMask = 0x02;
  for (uint8_t frame = 1; frame < Detector::kOutputMismatchFrames; ++frame)
    detector.update(state);
  assert(has(detector.update(state), Event::OutputMismatch));

  std::cout << "Black-box detector tests passed\n";
  return 0;
}
