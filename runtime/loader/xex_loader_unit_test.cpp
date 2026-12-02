#include "xbox360_pe_loader.h"
#include "ppc_config.h"

#include <algorithm>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {
void be32(std::vector<uint8_t>& b, size_t o, uint32_t v) {
    b[o] = uint8_t(v >> 24); b[o + 1] = uint8_t(v >> 16);
    b[o + 2] = uint8_t(v >> 8); b[o + 3] = uint8_t(v);
}
void le16(std::vector<uint8_t>& b, size_t o, uint16_t v) {
    b[o] = uint8_t(v); b[o + 1] = uint8_t(v >> 8);
}
void le32(std::vector<uint8_t>& b, size_t o, uint32_t v) {
    b[o] = uint8_t(v); b[o + 1] = uint8_t(v >> 8);
    b[o + 2] = uint8_t(v >> 16); b[o + 3] = uint8_t(v >> 24);
}
}

int main() {
    constexpr size_t data_offset = 0x5000;
    constexpr size_t payload_size = 0x4000;
    constexpr uint32_t entry_rva = 0x1000;
    std::vector<uint8_t> xex(data_offset + payload_size, 0);

    std::memcpy(xex.data(), "XEX2", 4);
    be32(xex, 8, uint32_t(data_offset));
    be32(xex, 16, 0x110);
    be32(xex, 20, 2);
    be32(xex, 24, 0x00010100);
    be32(xex, 28, uint32_t(PPC_IMAGE_BASE + entry_rva));
    be32(xex, 32, 0x00010201);
    be32(xex, 36, uint32_t(PPC_IMAGE_BASE));
    be32(xex, 0x110, 0x18);
    be32(xex, 0x114, uint32_t(PPC_IMAGE_SIZE));

    auto* image = xex.data() + data_offset;
    image[0] = 'M'; image[1] = 'Z';
    le32(xex, data_offset + 0x3C, 0x80);
    std::memcpy(image + 0x80, "PE\0\0", 4);
    le16(xex, data_offset + 0x84, 0x01F2);
    le16(xex, data_offset + 0x86, 1);
    le16(xex, data_offset + 0x94, 0xE0);
    le16(xex, data_offset + 0x98, 0x010B);
    le32(xex, data_offset + 0x98 + 16, entry_rva);
    le32(xex, data_offset + 0x98 + 28, uint32_t(PPC_IMAGE_BASE));
    le32(xex, data_offset + 0x98 + 56, 0x4000);

    // The basefile contains bytes in the .data BSS tail, but PE semantics
    // require that VirtualSize beyond SizeOfRawData be zero-filled.
    const size_t section = data_offset + 0x80 + 24 + 0xE0;
    le32(xex, section + 8, 0x1000);   // VirtualSize
    le32(xex, section + 12, 0x2000); // VirtualAddress
    le32(xex, section + 16, 0x0200); // SizeOfRawData
    le32(xex, section + 20, 0x2000); // flat-image RVA marker, not used as source
    std::fill(image + 0x2000, image + 0x3000, uint8_t(0xCC));

    // This marker is at a guest RVA. A PE raw-section loader would place it
    // somewhere else; a correct XEX flat-image loader preserves the RVA.
    xex[data_offset + 0x1234] = 0xA5;
    const auto path = std::filesystem::temp_directory_path() / "tu24_xex_loader_unit_test.xex";
    {
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(xex.data()), std::streamsize(xex.size()));
        if (!out) { std::fprintf(stderr, "could not write synthetic XEX\n"); return 1; }
    }

    xbox360::loader::GuestImage loaded;
    std::string error;
    const bool ok = loaded.LoadXexImage(path.string(), error);
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    if (!ok) { std::fprintf(stderr, "LoadXexImage failed: %s\n", error.c_str()); return 2; }

    const auto* guest = static_cast<const uint8_t*>(loaded.Base());
    if (loaded.ImageBase() != PPC_IMAGE_BASE ||
        loaded.ImageSize() != PPC_IMAGE_SIZE ||
        loaded.EntryPoint() != PPC_IMAGE_BASE + entry_rva ||
        guest[PPC_IMAGE_BASE + 0x1234] != 0xA5 ||
        guest[PPC_IMAGE_BASE + 0x2000] != 0xCC ||
        guest[PPC_IMAGE_BASE + 0x21FF] != 0xCC ||
        guest[PPC_IMAGE_BASE + 0x2200] != 0 ||
        guest[PPC_IMAGE_BASE + 0x2FFF] != 0 ||
        guest[PPC_IMAGE_BASE + payload_size + 0x100] != 0) {
        std::fprintf(stderr, "XEX flat-image mapping verification failed\n");
        return 3;
    }
    std::puts("XEX flat-image loader test passed.");
    return 0;
}
