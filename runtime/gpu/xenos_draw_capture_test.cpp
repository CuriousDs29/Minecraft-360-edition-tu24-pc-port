#include "xenos_draw_capture.h"

#include <array>
#include <cstdio>

int main() {
  xenos::XenosDrawCapture capture(2);
  xenos::XenosPipelineState state{};
  state.register_revision = 17;
  state.primitive_type = 3;
  state.indexed = true;
  state.index_count = 6;

  std::array<uint32_t, 3> payload{0x1234, 0x5678, 0x9ABC};
  xenos::XenosDrawPacket packet{};
  packet.pm4_opcode = 0x36;
  packet.payload = payload;
  if (!capture.Record(state, packet)) return 1;
  const auto first_snapshot = capture.Snapshot();
  if (first_snapshot.size() != 1 || first_snapshot[0].payload[0] != 0x1234) return 10;
  payload[0] = 0xFFFFFFFF;

  packet.pm4_opcode = 0x37;
  if (!capture.Record(state, packet)) return 2;
  packet.pm4_opcode = 0x38;
  if (!capture.Record(state, packet)) return 3;

  const auto snapshot = capture.Snapshot();
  if (snapshot.size() != 2 || capture.Size() != 2 || capture.DroppedCount() != 1) return 4;
  if (snapshot[0].sequence != 2 || snapshot[0].pm4_opcode != 0x37) return 5;
  if (snapshot[1].sequence != 3 || snapshot[1].pm4_opcode != 0x38) return 6;
  if (snapshot[0].payload.empty() || snapshot[0].payload[0] != 0xFFFFFFFF) return 7;
  if (snapshot[0].state.register_revision != 17 || snapshot[0].state.index_count != 6) return 8;

  capture.Clear();
  if (capture.Size() != 0 || capture.DroppedCount() != 0) return 9;
  std::puts("Xenos draw capture test passed.");
  return 0;
}
