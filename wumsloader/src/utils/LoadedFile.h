#pragma once

#include <optional>
#include <string>

#include <cstdint>

namespace WUMSLoader::Utils {

class LoadedFile {
public:
    LoadedFile(uint8_t *buffer, uint32_t size);
    ~LoadedFile();

    LoadedFile(const LoadedFile &) = delete;
    LoadedFile &operator=(const LoadedFile &) = delete;

    LoadedFile(LoadedFile &&other) noexcept;
    LoadedFile &operator=(LoadedFile &&other) noexcept;

    [[nodiscard]] uint8_t *data();             // Added non-const version
    [[nodiscard]] const uint8_t *data() const; // Added const version
    [[nodiscard]] uint32_t size() const;

private:
    uint8_t *mBuffer = nullptr;
    uint32_t mSize   = 0;
};

[[nodiscard]] std::optional<LoadedFile> LoadFileToMem(const std::string &filepath);

} // namespace WUMSLoader::Utils