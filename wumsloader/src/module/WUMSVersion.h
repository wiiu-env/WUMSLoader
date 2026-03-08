#pragma once

#include <optional>
#include <string>

#include <cstdint>

namespace WUMSLoader::Modules {

class WUMSVersion {
public:
    WUMSVersion(int major, int minor, int revision);

    static std::optional<WUMSVersion> createFromString(const std::string &versionStr);

    std::strong_ordering operator<=>(const WUMSVersion &other) const;

    [[nodiscard]] std::string toString() const;

private:
    uint32_t mMajor;
    uint32_t mMinor;
    uint32_t mRevision;
};

} // namespace WUMSLoader::Modules