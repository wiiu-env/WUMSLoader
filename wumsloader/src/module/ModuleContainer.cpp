#include "ModuleContainer.h"

namespace WUMSLoader::Modules {

ModuleContainer::ModuleContainer(ModuleMetaInformation &&metaInformation, ModuleLinkInformation &&linkInformation)
    : mEntrypoint(nullptr),
      mMetaInformation(std::move(metaInformation)),
      mLinkInformation(std::move(linkInformation)) {
    // Abuse this as a stable handle that references itself and survives std::move
    *mHandle = reinterpret_cast<uint32_t>(mHandle.get());
}

const ModuleMetaInformation &ModuleContainer::getMetaInformation() const {
    return this->mMetaInformation;
}

const ModuleLinkInformation &ModuleContainer::getLinkInformation() const {
    return this->mLinkInformation;
}

ModuleLinkInformation &ModuleContainer::getLinkInformation() {
    return this->mLinkInformation;
}

uint32_t ModuleContainer::getHandle() const {
    return *mHandle;
}
bool ModuleContainer::isLinkedAndLoaded() const {
    return mLinkInformation.hasValidData();
}
void ModuleContainer::setLinkInformation(ModuleLinkInformation &&linkInformation) {
    this->mLinkInformation = std::move(linkInformation);
}

} // namespace WUMSLoader::Modules