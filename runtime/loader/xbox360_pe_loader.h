#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

struct PPCFuncMapping;

namespace xbox360::loader {

class GuestImage {
public:
    GuestImage() = default;
    ~GuestImage();
    GuestImage(const GuestImage&) = delete;
    GuestImage& operator=(const GuestImage&) = delete;
    GuestImage(GuestImage&& other) noexcept;
    GuestImage& operator=(GuestImage&& other) noexcept;

    bool LoadPeImage(const std::string& path, std::string& error);
    bool LoadXexImage(const std::string& path, std::string& error);
    bool InstallFunctionMappings(const PPCFuncMapping* mappings, std::string& error);
    bool CommitRange(uint32_t address, size_t size, std::string& error);
    void* Base() const noexcept { return base_; }
    uint32_t EntryPoint() const noexcept { return entry_point_; }
    uint32_t ImageBase() const noexcept { return image_base_; }
    uint32_t ImageSize() const noexcept { return image_size_; }

private:
    bool ReserveAddressSpace(std::string& error);
    bool Commit(uint32_t address, size_t size, std::string& error);
    void Release() noexcept;

    void* base_ = nullptr;
    uint32_t entry_point_ = 0;
    uint32_t image_base_ = 0;
    uint32_t image_size_ = 0;
};

} // namespace xbox360::loader
