#include <cassert>
#include <cstring>
#include <cstdio>
#include "../src/network_deadline.h"
using namespace network_deadline;
int main() {
  RequestHead h;
  h.begin(1000);
  const char *first="GET /events?token=test HTTP/1.1\r\nHost: dryer\r\n";
  for (const char *p=first;*p;++p) h.append(*p);
  assert(!h.complete && !h.overflow);
  assert(!expired(1099,h.startedMs));
  h.append('\r');h.append('\n');
  assert(h.complete && !h.overflow);
  assert(!std::strcmp(h.bytes,"GET /events?token=test HTTP/1.1\r\nHost: dryer\r\n\r\n"));
  assert(expired(1100,h.startedMs));
  assert(!writeStalled(5999, 1000));
  assert(writeStalled(6000, 1000));
  assert(!writeStalled(4949, UINT32_MAX - 49));
  assert(writeStalled(4950, UINT32_MAX - 49));
  h.begin(UINT32_MAX-49);
  assert(!expired(49,h.startedMs));
  assert(expired(50,h.startedMs));
  for (size_t i=0;i<RequestHead::kCapacity;++i)h.append('x');
  assert(!h.overflow && h.bytes[RequestHead::kCapacity]=='\0');
  h.append('x');assert(h.overflow);
  h.begin(0);h.append('G');h.append('\0');assert(h.overflow);
  h.begin(0);h.append('\n');h.append('\n');assert(h.complete);
  // Starting another candidate clears previous complete/overflow state.
  h.begin(200);assert(!h.complete && !h.overflow && h.size==0 && h.bytes[0]=='\0');
  puts("PASS: fragmented SSE headers, 100ms boundary, millis wrap, oversized/NUL rejection, reset");
}
