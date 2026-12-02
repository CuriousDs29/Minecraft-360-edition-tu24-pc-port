#include "xenos_render_backend.h"

#include <array>
#include <cstdio>
#include <string>
#include <vector>

namespace {
class MockBackend final : public xenos::XenosRenderBackend {
 public:
  bool BeginFrame() override { calls.push_back("begin"); return true; }
  bool Draw(const xenos::XenosPipelineState& state,
            const xenos::XenosDrawPacket& draw) override {
    calls.push_back("draw");
    last_state = state;
    last_opcode = draw.pm4_opcode;
    last_payload.assign(draw.payload.begin(), draw.payload.end());
    return true;
  }
  bool Present() override { calls.push_back("present"); return true; }

  std::vector<std::string> calls;
  xenos::XenosPipelineState last_state{};
  uint32_t last_opcode = 0;
  std::vector<uint32_t> last_payload;
};
}

int main() {
  MockBackend backend;
  xenos::XenosRenderBridge bridge(backend);
  auto callbacks = bridge.MakeCallbacks();

  // Set the VGT draw initiator snapshot to a six-index triangle list.
  bridge.RegisterStatePtr()->Write(0x21FC, 3u | (1u << 11) | (6u << 16));
  const std::array<uint32_t, 2> payload{0x11223344u, 0x55667788u};

  if (!callbacks.draw || !callbacks.swap) return 1;
  if (!callbacks.draw(0x36, payload)) return 2;
  if (backend.calls.size() != 2 || backend.calls[0] != "begin" ||
      backend.calls[1] != "draw") return 3;
  if (backend.last_opcode != 0x36 || backend.last_payload.size() != 2 ||
      backend.last_payload[1] != 0x55667788u) return 4;
  if (backend.last_state.primitive_type != 3 ||
      !backend.last_state.indexed || backend.last_state.index_count != 6) return 5;

  if (!callbacks.swap()) return 6;
  if (backend.calls.size() != 3 || backend.calls[2] != "present") return 7;

  // A swap without a preceding draw still begins and presents a valid frame.
  if (!callbacks.swap()) return 8;
  if (backend.calls.size() != 5 || backend.calls[3] != "begin" ||
      backend.calls[4] != "present") return 9;

  std::puts("Xenos render bridge lifecycle test passed.");
  return 0;
}
