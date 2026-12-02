#include "xbox360_pe_loader.h"
#include <cstdio>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "Usage: TU24_XEX_Load_Check <default.xex>\n");
        return 2;
    }
    xbox360::loader::GuestImage image;
    std::string error;
    if (!image.LoadXexImage(argv[1], error)) {
        std::fprintf(stderr, "XEX load failed: %s\n", error.c_str());
        return 1;
    }
    std::printf("XEX image loaded: base=0x%08X span=0x%08X entry=0x%08X\n",
                image.ImageBase(), image.ImageSize(), image.EntryPoint());
    return 0;
}
