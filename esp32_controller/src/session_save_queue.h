#pragma once

#include <cstddef>
#include <cstdint>

namespace session_save {
// All operations require the controller mutex. A Writing slot belongs solely
// to the storage consumer until finish(), so its payload survives a new run.
template <typename Payload, size_t Capacity> class Queue {
 public:
  enum class State : uint8_t { Free, Reserved, Pending, Writing };
  struct Slot { Payload payload{}; State state = State::Free; uint32_t order = 0; };
  int reserve() {
    for (size_t i = 0; i < Capacity; ++i)
      if (slots_[i].state == State::Free) {
        slots_[i].state = State::Reserved;
        return static_cast<int>(i);
      }
    return -1;
  }
  Payload &payload(int slot) { return slots_[slot].payload; }
  void publish(int slot) {
    slots_[slot].order = nextOrder_++;
    slots_[slot].state = State::Pending;
  }
  int take() {
    int oldest = -1;
    for (size_t i = 0; i < Capacity; ++i)
      if (slots_[i].state == State::Pending &&
          (oldest < 0 || static_cast<int32_t>(slots_[i].order - slots_[oldest].order) < 0))
        oldest = static_cast<int>(i);
    if (oldest >= 0) slots_[oldest].state = State::Writing;
    return oldest;
  }
  void finish(int slot, bool success) {
    slots_[slot].state = success ? State::Free : State::Pending;
  }
  size_t pending() const {
    size_t count = 0;
    for (const auto &slot : slots_)
      if (slot.state == State::Pending || slot.state == State::Writing) ++count;
    return count;
  }
 private:
  Slot slots_[Capacity]{};
  uint32_t nextOrder_ = 0;
};
}
