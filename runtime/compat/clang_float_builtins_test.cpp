#include <cstdint>
#include <cstdio>

extern "C" float roundevenf(float);
extern "C" uint16_t __truncsfhf2(float);

int main() {
#if defined(_WIN32)
    if (roundevenf(2.5f) != 2.0f || roundevenf(3.5f) != 4.0f ||
        roundevenf(-2.5f) != -2.0f || roundevenf(-3.5f) != -4.0f) return 1;
    if (__truncsfhf2(1.0f) != 0x3C00u) return 2;
    if (__truncsfhf2(-2.0f) != 0xC000u) return 3;
    if (__truncsfhf2(65504.0f) != 0x7BFFu) return 4;
    if (__truncsfhf2(65520.0f) != 0x7C00u) return 5;
    if (__truncsfhf2(0x1p-24f) != 0x0001u) return 6;
    if (__truncsfhf2(0x1p-25f) != 0x0000u) return 7;
    if (__truncsfhf2(1.00048828125f) != 0x3C00u) return 8;
    if (__truncsfhf2(1.00146484375f) != 0x3C02u) return 9;
#endif
    std::puts("Windows Clang float builtin compatibility test passed.");
    return 0;
}
