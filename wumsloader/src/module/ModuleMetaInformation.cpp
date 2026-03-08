#include "ModuleMetaInformation.h"
#include "WUMSVersion.h"

#include <set>
#include <string>

#include <cstdint>

namespace WUMSLoader::Modules {

const std::string &ModuleMetaInformation::getExportName() const {
    return mExportName;
}

const WUMSVersion &ModuleMetaInformation::getWUMSVersion() const {
    return mWUMSVersion;
}

bool ModuleMetaInformation::isInitBeforeRelocationDoneHook() const {
    return this->mInitBeforeRelocationDoneHook;
}

bool ModuleMetaInformation::isSkipInitFini() const {
    return this->mSkipInitFini;
}

void ModuleMetaInformation::setExportName(std::string exportName) {
    mExportName = std::move(exportName);
}

void ModuleMetaInformation::setWUMSVersion(const uint16_t major, const uint16_t minor, const uint16_t revision) {
    mWUMSVersion = WUMSVersion(major, minor, revision);
}

void ModuleMetaInformation::setWUMSVersion(const WUMSVersion &wumsVersion) {
    mWUMSVersion = wumsVersion;
}

void ModuleMetaInformation::setInitBeforeRelocationDoneHook(const bool value) {
    this->mInitBeforeRelocationDoneHook = value;
}

void ModuleMetaInformation::setSkipInitFini(const bool value) {
    this->mSkipInitFini = value;
}

void ModuleMetaInformation::setSize(size_t size) {
    mSize = size;
}

void ModuleMetaInformation::addDependency(std::string dependency) {
    mDependencyList.emplace(std::move(dependency));
}

const std::set<std::string> &ModuleMetaInformation::getDependencyList() const {
    return mDependencyList;
}

} // namespace WUMSLoader::Modules