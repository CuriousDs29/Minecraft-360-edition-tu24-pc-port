#include "xbox360_pe_loader.h"

#include "ppc_config.h"
#include "ppc_context.h"

#include <algorithm>
#ifdef max
#undef max
#endif
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#endif

namespace xbox360::loader {
namespace {
constexpr uint64_t kGuestAddressSpace = 0x100000000ull;
constexpr uint16_t kPowerPcMachine = 0x01F2;
constexpr uint16_t kPe32Magic = 0x010B;

uint16_t Read16(const std::vector<uint8_t>& b, size_t o) {
    return static_cast<uint16_t>(b[o] | (uint16_t(b[o + 1]) << 8));
}
uint32_t Read32(const std::vector<uint8_t>& b, size_t o) {
    return uint32_t(b[o]) | (uint32_t(b[o + 1]) << 8) |
           (uint32_t(b[o + 2]) << 16) | (uint32_t(b[o + 3]) << 24);
}
uint32_t ReadBe32(const std::vector<uint8_t>& b, size_t o) {
    return (uint32_t(b[o]) << 24) | (uint32_t(b[o + 1]) << 16) |
           (uint32_t(b[o + 2]) << 8) | uint32_t(b[o + 3]);
}
bool RangeFits(size_t offset, size_t length, size_t total) {
    return offset <= total && length <= total - offset;
}
}

GuestImage::~GuestImage() { Release(); }
GuestImage::GuestImage(GuestImage&& other) noexcept { *this = std::move(other); }
GuestImage& GuestImage::operator=(GuestImage&& other) noexcept {
    if (this != &other) {
        Release();
        base_ = other.base_; other.base_ = nullptr;
        entry_point_ = other.entry_point_; other.entry_point_ = 0;
        image_base_ = other.image_base_; other.image_base_ = 0;
        image_size_ = other.image_size_; other.image_size_ = 0;
    }
    return *this;
}

bool GuestImage::ReserveAddressSpace(std::string& error) {
    if (base_) return true;
#ifdef _WIN32
    base_ = VirtualAlloc(nullptr, static_cast<SIZE_T>(kGuestAddressSpace), MEM_RESERVE, PAGE_NOACCESS);
#else
    void* p = mmap(nullptr, static_cast<size_t>(kGuestAddressSpace), PROT_NONE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p != MAP_FAILED) base_ = p;
#endif
    if (!base_) {
        error = "Could not reserve a 4 GiB guest address space";
        return false;
    }
    return true;
}

bool GuestImage::Commit(uint32_t address, size_t size, std::string& error) {
    if (!size) return true;
    const uint64_t end = uint64_t(address) + size;
    if (end > kGuestAddressSpace) {
        error = "Guest memory range exceeds the 32-bit address space";
        return false;
    }
#ifdef _WIN32
    SYSTEM_INFO si{}; GetSystemInfo(&si);
    const uint64_t page = si.dwPageSize;
#else
    const uint64_t page = static_cast<uint64_t>(sysconf(_SC_PAGESIZE));
#endif
    const uint64_t begin_aligned = uint64_t(address) & ~(page - 1);
    const uint64_t end_aligned = (end + page - 1) & ~(page - 1);
#ifdef _WIN32
    void* result = VirtualAlloc(static_cast<uint8_t*>(base_) + begin_aligned,
                                static_cast<SIZE_T>(end_aligned - begin_aligned),
                                MEM_COMMIT, PAGE_READWRITE);
    if (!result) {
        error = "Could not commit guest memory at address " + std::to_string(address);
        return false;
    }
#else
    void* result = mmap(static_cast<uint8_t*>(base_) + begin_aligned,
                        static_cast<size_t>(end_aligned - begin_aligned),
                        PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED,
                        -1, 0);
    if (result == MAP_FAILED) {
        error = "Could not commit guest memory at address " + std::to_string(address);
        return false;
    }
#endif
    return true;
}

void GuestImage::Release() noexcept {
    if (!base_) return;
#ifdef _WIN32
    VirtualFree(base_, 0, MEM_RELEASE);
#else
    munmap(base_, static_cast<size_t>(kGuestAddressSpace));
#endif
    base_ = nullptr;
    entry_point_ = image_base_ = image_size_ = 0;
}

bool GuestImage::LoadPeImage(const std::string& path, std::string& error) {
    Release();
    std::ifstream file(path, std::ios::binary);
    if (!file) { error = "Cannot open extracted title image: " + path; return false; }
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), {});
    if (bytes.size() < 0x100 || bytes[0] != 'M' || bytes[1] != 'Z') {
        error = "Input is not a valid DOS/PE image"; return false;
    }
    const uint32_t pe = Read32(bytes, 0x3C);
    if (!RangeFits(pe, 24, bytes.size()) || bytes[pe] != 'P' || bytes[pe + 1] != 'E' ||
        bytes[pe + 2] != 0 || bytes[pe + 3] != 0) {
        error = "Invalid PE signature or truncated COFF header"; return false;
    }
    const uint16_t machine = Read16(bytes, pe + 4);
    const uint16_t section_count = Read16(bytes, pe + 6);
    const uint16_t optional_size = Read16(bytes, pe + 20);
    const size_t optional = size_t(pe) + 24;
    if (machine != kPowerPcMachine) {
        error = "Unexpected PE machine type; expected Xbox 360 PowerPC (0x01F2)"; return false;
    }
    if (!RangeFits(optional, optional_size, bytes.size()) || optional_size < 64 ||
        Read16(bytes, optional) != kPe32Magic) {
        error = "Unsupported or truncated PE optional header"; return false;
    }
    const uint32_t entry_rva = Read32(bytes, optional + 16);
    const uint32_t image_base = Read32(bytes, optional + 28);
    const uint32_t section_alignment = Read32(bytes, optional + 32);
    const uint32_t image_size = Read32(bytes, optional + 56);
    const uint32_t headers_size = Read32(bytes, optional + 60);
    if (image_base != static_cast<uint32_t>(PPC_IMAGE_BASE)) {
        error = "PE preferred image base does not match PPC_IMAGE_BASE"; return false;
    }
    if (!section_alignment || image_size == 0 ||
        uint64_t(image_base) + image_size > kGuestAddressSpace || entry_rva >= image_size) {
        error = "PE image layout is outside the supported guest address range"; return false;
    }
    const size_t section_table = optional + optional_size;
    if (!RangeFits(section_table, size_t(section_count) * 40, bytes.size()) ||
        headers_size > bytes.size()) {
        error = "Truncated PE section table or headers"; return false;
    }
    const uint64_t configured_span = static_cast<uint64_t>(PPC_IMAGE_SIZE);
    if (configured_span < image_size || configured_span > kGuestAddressSpace - image_base) {
        error = "Configured PPC image span is smaller than the PE image or exceeds guest memory";
        return false;
    }
    if (!ReserveAddressSpace(error) || !Commit(image_base, static_cast<size_t>(configured_span), error)) {
        Release(); return false;
    }
    auto* guest = static_cast<uint8_t*>(base_);
    std::memset(guest + image_base, 0, image_size);
    std::memcpy(guest + image_base, bytes.data(), headers_size);
    for (uint16_t i = 0; i < section_count; ++i) {
        const size_t s = section_table + size_t(i) * 40;
        const uint32_t virtual_size = Read32(bytes, s + 8);
        const uint32_t virtual_address = Read32(bytes, s + 12);
        const uint32_t raw_size = Read32(bytes, s + 16);
        const uint32_t raw_offset = Read32(bytes, s + 20);
        const uint32_t copy_size = std::max(virtual_size, raw_size);
        const uint64_t destination = uint64_t(image_base) + virtual_address;
        if (destination + copy_size > uint64_t(image_base) + image_size ||
            !RangeFits(raw_offset, raw_size, bytes.size())) {
            error = "PE section has an invalid virtual or raw-data range";
            Release(); return false;
        }
        if (raw_size) std::memcpy(guest + destination, bytes.data() + raw_offset, raw_size);
        if (copy_size > raw_size)
            std::memset(guest + destination + raw_size, 0, copy_size - raw_size);
    }
    image_base_ = image_base;
    image_size_ = image_size;
    entry_point_ = image_base + entry_rva;
    return true;
}

bool GuestImage::LoadXexImage(const std::string& path, std::string& error) {
    Release();
    std::ifstream file(path, std::ios::binary);
    if (!file) { error = "Cannot open TU24 XEX image: " + path; return false; }
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), {});
    if (bytes.size() < 0x200 || std::memcmp(bytes.data(), "XEX2", 4) != 0) {
        error = "Input is not a valid XEX2 image"; return false;
    }
    const uint32_t data_offset = ReadBe32(bytes, 8);
    const uint32_t security_offset = ReadBe32(bytes, 16);
    const uint32_t optional_count = ReadBe32(bytes, 20);
    if (data_offset < 0x200 || data_offset > bytes.size() ||
        !RangeFits(security_offset, 8, bytes.size()) ||
        !RangeFits(24, size_t(optional_count) * 8, data_offset)) {
        error = "XEX header, security header, or optional-header table is truncated";
        return false;
    }
    uint32_t entry_point = 0;
    uint32_t image_base = 0;
    bool have_entry = false;
    bool have_base = false;
    for (uint32_t i = 0; i < optional_count; ++i) {
        const size_t item = 24 + size_t(i) * 8;
        const uint32_t key = ReadBe32(bytes, item);
        const uint32_t value = ReadBe32(bytes, item + 4);
        if (key == 0x00010100u) { entry_point = value; have_entry = true; }
        if (key == 0x00010201u) { image_base = value; have_base = true; }
    }
    const uint32_t security_size = ReadBe32(bytes, security_offset);
    const uint32_t image_size = ReadBe32(bytes, security_offset + 4);
    if (security_size < 0x18 || !have_entry || !have_base ||
        image_base != static_cast<uint32_t>(PPC_IMAGE_BASE) ||
        image_size != static_cast<uint32_t>(PPC_IMAGE_SIZE) ||
        uint64_t(image_base) + image_size > kGuestAddressSpace ||
        bytes.size() < data_offset + 0x100) {
        error = "XEX image base/size/entry metadata does not match this generated TU24 build";
        return false;
    }
    const size_t basefile_offset = data_offset;
    if (bytes[basefile_offset] != 'M' || bytes[basefile_offset + 1] != 'Z') {
        error = "XEX basefile is not an unencrypted, uncompressed flat PE payload";
        return false;
    }
    const uint32_t pe_offset = Read32(bytes, basefile_offset + 0x3C);
    const size_t pe = basefile_offset + pe_offset;
    if (!RangeFits(pe, 24, bytes.size()) || bytes[pe] != 'P' || bytes[pe + 1] != 'E' ||
        bytes[pe + 2] != 0 || bytes[pe + 3] != 0 ||
        Read16(bytes, pe + 4) != kPowerPcMachine) {
        error = "XEX basefile does not contain the expected Xbox 360 PowerPC PE header";
        return false;
    }
    const uint16_t section_count = Read16(bytes, pe + 6);
    const uint16_t optional_size = Read16(bytes, pe + 20);
    const size_t optional = pe + 24;
    if (!RangeFits(optional, optional_size, bytes.size()) || optional_size < 64 ||
        Read16(bytes, optional) != kPe32Magic) {
        error = "XEX basefile PE optional header is truncated or unsupported";
        return false;
    }
    const size_t section_table = optional + optional_size;
    if (!RangeFits(section_table, size_t(section_count) * 40, bytes.size())) {
        error = "XEX basefile PE section table is truncated";
        return false;
    }
    const uint32_t entry_rva = Read32(bytes, optional + 16);
    const uint32_t pe_image_base = Read32(bytes, optional + 28);
    const uint32_t pe_image_size = Read32(bytes, optional + 56);
    if (pe_image_base != image_base || image_base + entry_rva != entry_point ||
        pe_image_size == 0 || pe_image_size > image_size || entry_rva >= pe_image_size) {
        error = "XEX execution metadata does not agree with its embedded PE header";
        return false;
    }
    const size_t basefile_bytes = bytes.size() - basefile_offset;
    if (basefile_bytes > image_size) {
        error = "XEX basefile is larger than the declared guest image span";
        return false;
    }
    if (!ReserveAddressSpace(error) || !Commit(image_base, image_size, error)) {
        Release(); return false;
    }
    auto* guest = static_cast<uint8_t*>(base_);
    std::memset(guest + image_base, 0, image_size);
    std::memcpy(guest + image_base, bytes.data() + basefile_offset, basefile_bytes);

    // XEX basefiles are mapped by guest RVA, not by the embedded PE's stale
    // raw-file offsets. Keep those initialized bytes, but zero each section's
    // VirtualSize tail when it exceeds SizeOfRawData. In TU24's .data section
    // this is the BSS range containing zero-initialized global pointers and
    // counters; copying trailing payload bytes there makes CRT startup treat
    // unrelated data as live pointers.
    for (uint16_t i = 0; i < section_count; ++i) {
        const size_t section = section_table + size_t(i) * 40;
        const uint32_t virtual_size = Read32(bytes, section + 8);
        const uint32_t virtual_address = Read32(bytes, section + 12);
        const uint32_t raw_size = Read32(bytes, section + 16);
        if (virtual_size == 0 || virtual_size <= raw_size) continue;
        const uint64_t section_end = uint64_t(virtual_address) + virtual_size;
        if (section_end > pe_image_size) {
            error = "XEX section virtual range exceeds the embedded PE image size";
            Release();
            return false;
        }
        std::memset(guest + image_base + virtual_address + raw_size, 0,
                    virtual_size - raw_size);
    }

    image_base_ = image_base;
    image_size_ = image_size;
    entry_point_ = entry_point;
    return true;
}

bool GuestImage::CommitRange(uint32_t address, size_t size, std::string& error) {
    if (!base_) { error = "Guest address space has not been reserved"; return false; }
    return Commit(address, size, error);
}

bool GuestImage::InstallFunctionMappings(const PPCFuncMapping* mappings, std::string& error) {
    if (!base_ || !mappings) { error = "Guest image or PPC function map is not available"; return false; }
    uint32_t max_offset = 0;
    for (const PPCFuncMapping* p = mappings; p->guest != 0; ++p) {
        if (p->guest < PPC_CODE_BASE || p->guest >= uint64_t(PPC_CODE_BASE) + PPC_CODE_SIZE || !p->host) {
            error = "PPC function map contains an invalid guest address or host function";
            return false;
        }
        max_offset = std::max(max_offset, static_cast<uint32_t>(p->guest - PPC_CODE_BASE));
    }
    const uint64_t table_base = PPC_IMAGE_BASE + PPC_IMAGE_SIZE;
    const uint64_t table_end = table_base + uint64_t(max_offset) * 2 + sizeof(PPCFunc*);
    if (table_end > kGuestAddressSpace) { error = "PPC function lookup table exceeds guest address space"; return false; }
    if (!Commit(static_cast<uint32_t>(table_base), static_cast<size_t>(table_end - table_base), error)) return false;
    auto* guest = static_cast<uint8_t*>(base_);
    for (const PPCFuncMapping* p = mappings; p->guest != 0; ++p) {
        const uint64_t slot = table_base + (uint64_t(p->guest - PPC_CODE_BASE) * 2);
        *reinterpret_cast<PPCFunc**>(guest + slot) = p->host;
    }
    return true;
}

} // namespace xbox360::loader
