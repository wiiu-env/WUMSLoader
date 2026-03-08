#pragma once

#include "ModuleLinkInformation.h"
#include "ModuleMetaInformation.h"

#include <cstdint>
#include <memory>

namespace WUMSLoader::Modules {

class ModuleContainer {
public:
    ModuleContainer(ModuleMetaInformation &&metaInformation, ModuleLinkInformation &&linkInformation);

    ModuleContainer(const ModuleContainer &) = delete;

    ModuleContainer(ModuleContainer &&src) = default;

    ModuleContainer &operator=(ModuleContainer &&src) = default;

    [[nodiscard]] const ModuleMetaInformation &getMetaInformation() const;

    [[nodiscard]] const ModuleLinkInformation &getLinkInformation() const;

    [[nodiscard]] ModuleLinkInformation &getLinkInformation();

    [[nodiscard]] uint32_t getHandle() const;

    [[nodiscard]] bool isLinkedAndLoaded() const;

    void setLinkInformation(ModuleLinkInformation &&linkInformation);

private:
    void *mEntrypoint;
    ModuleMetaInformation mMetaInformation;
    ModuleLinkInformation mLinkInformation;

    std::unique_ptr<uint32_t> mHandle = std::make_unique<uint32_t>();
};

} // namespace WUMSLoader::Modules
