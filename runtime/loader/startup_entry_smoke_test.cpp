#include "xbox360_pe_loader.h"
#include "ppc_recomp_shared.h"
#include "xbox360_kernel_runtime.h"
#include "vulkan_startup.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <string>
#include <vector>
#if defined(__linux__)
#include <execinfo.h>
#include <signal.h>
#include <unistd.h>
#endif

void __imp__XexCheckExecutablePrivilege(PPCContext&, uint8_t*);
void __imp__XGetAVPack(PPCContext&, uint8_t*);
void __imp__ExGetXConfigSetting(PPCContext&, uint8_t*);

// Probe-only override: the real Xbox process heap is initialized by XAM.
void sub_82346048(PPCContext& ctx, uint8_t* base) {
    const uint32_t address = xbox360::kernel::allocate_guest(base, ctx.r5.u32, 16);
    ctx.r3.u32 = address;
    std::fprintf(stderr, "[bootstrap] heap allocation size=%u -> 0x%08X\n", ctx.r5.u32, address);
}

namespace {
constexpr uint32_t kXexCheckExecutablePrivilegeThunk = 0x8292D764u;
constexpr uint32_t kXGetAVPackThunk = 0x8292D644u;
constexpr uint32_t kExGetXConfigSettingThunk = 0x8292D794u;
constexpr uint32_t kXexHeaderGuestAddress = 0x00010000u;
constexpr uint32_t kStackBase = 0x8FF00000u;
constexpr uint32_t kStackSize = 0x00100000u;
constexpr uint32_t kStackTop = 0x8FFF0000u;
constexpr uint32_t kTlsBase = 0x8FE00000u;
constexpr uint32_t kTlsSize = 0x00020000u;
constexpr uint32_t kThreadData = kTlsBase + 0x1000u;

uint32_t read_be32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
           (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}
void write_be32(uint8_t* p, uint32_t value) {
    p[0] = uint8_t(value >> 24); p[1] = uint8_t(value >> 16);
    p[2] = uint8_t(value >> 8); p[3] = uint8_t(value);
}

bool initialize_title_crt_state(uint8_t* guest) {
    constexpr uint32_t critical_address = 0x82930A70u;
    constexpr uint32_t list_address = 0x82930A8Cu;
    if (!guest) return false;
    uint8_t* list = guest + list_address;
    const uint32_t flink = read_be32(list);
    const uint32_t blink = read_be32(list + 4);
    if (flink == 0 && blink == 0) {
        write_be32(list, list_address);
        write_be32(list + 4, list_address);
    } else if (flink == 0 || blink == 0 || (flink & 3u) != 0 || (blink & 3u) != 0) {
        return false;
    }
    uint8_t* critical = guest + critical_address;
    bool all_zero = true;
    for (size_t i = 0; i < 24; ++i) all_zero = all_zero && critical[i] == 0;
    if (all_zero) {
        write_be32(critical + 0, 0);
        write_be32(critical + 4, 0xFFFFFFFFu);
        write_be32(critical + 8, 0);
        write_be32(critical + 12, 0);
        write_be32(critical + 16, 0);
        write_be32(critical + 20, 0);
    }
    return true;
}

bool map_xex_header(const std::string& path, xbox360::loader::GuestImage& image,
                    std::string& error) {
    std::ifstream file(path, std::ios::binary);
    if (!file) { error = "Cannot open XEX metadata file: " + path; return false; }
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), {});
    if (bytes.size() < 0x18 || std::memcmp(bytes.data(), "XEX2", 4) != 0) {
        error = "The optional metadata file is not a valid XEX2 image"; return false;
    }
    const uint32_t header_size = read_be32(bytes.data() + 8);
    if (header_size < 0x18 || header_size > bytes.size() || header_size > 0x10000) {
        error = "XEX header size is invalid for the startup metadata mapping"; return false;
    }
    if (!image.CommitRange(kXexHeaderGuestAddress, header_size, error)) return false;
    std::memset(static_cast<uint8_t*>(image.Base()) + kXexHeaderGuestAddress, 0, header_size);
    std::memcpy(static_cast<uint8_t*>(image.Base()) + kXexHeaderGuestAddress,
                bytes.data(), header_size);
    return true;
}

void bootstrap_heap_allocate(PPCContext& ctx, uint8_t* base) {
    const uint32_t address = xbox360::kernel::allocate_guest(base, ctx.r5.u32, 16);
    ctx.r3.u32 = address;
    std::fprintf(stderr, "[bootstrap] heap allocation size=%u -> 0x%08X\n", ctx.r5.u32, address);
}

PPCFunc* find_entry(uint32_t address) {
    for (PPCFuncMapping* p = PPCFuncMappings; p && p->guest; ++p)
        if (p->guest == address) return p->host;
    return nullptr;
}
}

#if defined(__linux__)
static PPCContext* g_crash_context = nullptr;
static void crash_trace(int signal_number, siginfo_t* info, void*) {
    void* frames[64];
    const int count = backtrace(frames, 64);
    std::fprintf(stderr, "\n[host crash] signal %d at %p\n", signal_number, info ? info->si_addr : nullptr);
    if (g_crash_context) {
        const auto& c = *g_crash_context;
        std::fprintf(stderr, "PPC: lr=%08x ctr=%08x r1=%08x r3=%08x r4=%08x r5=%08x r6=%08x r7=%08x r8=%08x r9=%08x r10=%08x r11=%08x r12=%08x r13=%08x r28=%08x r29=%08x r30=%08x r31=%08x\n",
          unsigned(c.lr), unsigned(c.ctr.u32), c.r1.u32, c.r3.u32, c.r4.u32, c.r5.u32, c.r6.u32, c.r7.u32, c.r8.u32, c.r9.u32, c.r10.u32, c.r11.u32, c.r12.u32, c.r13.u32, c.r28.u32, c.r29.u32, c.r30.u32, c.r31.u32);
    }
    backtrace_symbols_fd(frames, count, STDERR_FILENO);
    _exit(128 + signal_number);
}
#endif

int main(int argc, char** argv) {
#if defined(__linux__)
    struct sigaction action{};
    action.sa_sigaction = crash_trace;
    action.sa_flags = SA_SIGINFO;
    sigemptyset(&action.sa_mask);
    sigaction(SIGSEGV, &action, nullptr);
    sigaction(SIGABRT, &action, nullptr);
#endif
    if (argc != 2) {
        std::fprintf(stderr,
            "Usage: TU24_Startup_Entry_Check.exe <default.xex>\n"
            "Loads the XEX flat basefile and invokes the generated TU24 _xstart entry point.\n");
        return 2;
    }

    xenos::vk::VulkanStartup renderer;
    if (!renderer.Initialize()) {
        std::fprintf(stderr, "Vulkan startup failed: %s\n", renderer.LastError().c_str());
        return 11;
    }
    xenos::VulkanRenderBackend render_backend(renderer);
    xenos::XenosRenderBridge render_bridge(render_backend);
    xbox360::kernel::set_graphics_callbacks(render_bridge.MakeCallbacks());

    xbox360::loader::GuestImage image;
    std::string error;
    if (!image.LoadXexImage(argv[1], error)) {
        std::fprintf(stderr, "XEX load failed: %s\n", error.c_str());
        return 3;
    }
    if (!image.InstallFunctionMappings(PPCFuncMappings, error)) {
        std::fprintf(stderr, "PPC function map failed: %s\n", error.c_str());
        return 4;
    }
    auto* guest = static_cast<uint8_t*>(image.Base());
    // This .data BSS global contained 0x111F0DFE in the raw flat payload.
    // The PE VirtualSize tail must be zero-filled before title startup.
    constexpr uint32_t kResourceRegistryGlobal = 0x829D56CCu;
    const uint32_t bss_value = read_be32(guest + kResourceRegistryGlobal);
    std::printf("XEX BSS check [0x%08X] = 0x%08X\n", kResourceRegistryGlobal, bss_value);
    if (bss_value != 0) {
        std::fprintf(stderr, "XEX loader did not zero-fill the observed .data BSS pointer\n");
        return 10;
    }
    write_be32(guest + 0x829E59D4u, 0x90000000u);
    const uint64_t heap_alloc_slot = uint64_t(PPC_IMAGE_BASE) + PPC_IMAGE_SIZE +
        (uint64_t(0x82346048u - PPC_CODE_BASE) * 2u);
    *reinterpret_cast<PPCFunc**>(guest + heap_alloc_slot) = &bootstrap_heap_allocate;
    if (!map_xex_header(argv[1], image, error)) {
        std::fprintf(stderr, "XEX header mapping failed: %s\n", error.c_str());
        return 5;
    }
    if (!initialize_title_crt_state(guest)) {
        std::fprintf(stderr, "TU24 CRT callback registry is invalid or partially initialized\n");
        return 9;
    }
    if (!image.CommitRange(kStackBase, kStackSize, error) ||
        !image.CommitRange(kTlsBase, kTlsSize, error) ||
        !image.CommitRange(0x67000000u, 0x10000u, error)) {
        std::fprintf(stderr, "Startup memory setup failed: %s\n", error.c_str());
        return 6;
    }

    std::memset(guest + kStackBase, 0, kStackSize);
    std::memset(guest + kTlsBase, 0, kTlsSize);
    std::memset(guest + 0x67000000u, 0, 0x10000u);

    PPCContext ctx{};
    ctx.r1.u32 = kStackTop;
    ctx.r2.u32 = 0;
    ctx.r13.u32 = kTlsBase;
    ctx.lr = 0;
    write_be32(guest + kTlsBase + 256, kThreadData);
    write_be32(guest + kStackTop, 0);

    const bool imports_connected =
        find_entry(kXexCheckExecutablePrivilegeThunk) == &__imp__XexCheckExecutablePrivilege &&
        find_entry(kXGetAVPackThunk) == &__imp__XGetAVPack &&
        find_entry(kExGetXConfigSettingThunk) == &__imp__ExGetXConfigSetting;
    if (!imports_connected) {
        std::fprintf(stderr, "One or more TU24 startup import thunks are not bound to the expected handlers\n");
        return 7;
    }

    PPCFunc* entry = find_entry(image.EntryPoint());
    if (!entry) {
        std::fprintf(stderr, "No generated PPC function is registered for entry 0x%08X\n", image.EntryPoint());
        return 8;
    }

    std::printf("Startup import bindings verified (3/3).\n");
    std::printf("Calling TU24 entry point _xstart at 0x%08X\n", image.EntryPoint());
    size_t mapping_count = 0;
    for (PPCFuncMapping* p = PPCFuncMappings; p && p->guest; ++p) ++mapping_count;
    std::printf("Guest stack: 0x%08X; TLS: 0x%08X; PPC functions: %zu\n",
                kStackTop, kTlsBase, mapping_count);
    std::fflush(stdout);
#if defined(__linux__)
    g_crash_context = &ctx;
#endif
    entry(ctx, guest);
    std::printf("_xstart returned to the host. r3=0x%08X, r1=0x%08X\n", ctx.r3.u32, ctx.r1.u32);
    const auto draws = renderer.CapturedXenosDraws();
    std::printf("Captured Xenos draw packets: %zu (dropped: %llu)\n",
                draws.size(), static_cast<unsigned long long>(renderer.DroppedXenosDrawCount()));
    std::ofstream capture("tu24_xenos_draws.txt", std::ios::trunc);
    for (const auto& draw : draws) {
        capture << "sequence=" << draw.sequence << " opcode=0x" << std::hex
                << draw.pm4_opcode << std::dec << " dwords=" << draw.payload.size() << "\n";
        for (uint32_t word : draw.payload)
            capture << std::hex << std::setw(8) << std::setfill('0') << word << ' ';
        capture << std::dec << "\n";
    }
    std::puts("Probe ended; inspect tu24_import_trace.log and tu24_xenos_draws.txt. This is not a playable game build.");
    renderer.Shutdown();
    return 0;
}
