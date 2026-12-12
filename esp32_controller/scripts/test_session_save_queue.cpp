#include "../src/session_save_queue.h"
#include <cassert>
#include <array>
#include <iostream>

struct Payload { std::array<int,720> samples{}; unsigned sequence = 0; };
int main() {
  session_save::Queue<Payload,2> q;
  const int first = q.reserve();
  assert(first >= 0 && q.pending() == 0 && q.take() == -1);
  for (int i=0; i<720; ++i) q.payload(first).samples[i] = i;
  q.payload(first).sequence = 1;
  q.publish(first);
  assert(q.pending() == 1);
  const int writing = q.take();
  assert(writing == first && q.pending() == 1);
  const int second = q.reserve();
  assert(second >= 0 && second != first && q.reserve() == -1);
  q.payload(second).samples.fill(999);
  q.payload(second).sequence = 2;
  q.publish(second);
  for (int i=0; i<720; ++i) assert(q.payload(writing).samples[i] == i);
  q.finish(writing,false);
  assert(q.pending() == 2 && q.take() == first); // Retry older save first.
  q.finish(first,true);
  assert(q.pending() == 1 && q.take() == second);
  q.finish(second,true);
  assert(q.pending() == 0 && q.take() == -1 && q.reserve() >= 0);
  std::cout << "PASS: reservation, bounded backpressure, immutable 720-sample payload, FIFO retries, slot reuse\n";
}
