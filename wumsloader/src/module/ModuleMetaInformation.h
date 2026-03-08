#pragma once

#include "WUMSVersion.h"

#include <set>
#include <string>

namespace WUMSLoader::Modules {

class ModuleMetaInformation {
public:
    [[nodiscard]] const std::string &getExportName() const;
    [[nodiscard]] const WUMSVersion &getWUMSVersion() const;
    [[nodiscard]] bool isInitBeforeRelocationDoneHook() const;
    [[nodiscard]] bool isSkipInitFini() const;
    [[nodiscard]] const std::set<std::string> &getDependencyList() const;

private:
    friend class ModuleMetaInformationFactory;
    friend class ModuleLinkInformationFactory;
    friend class ModuleManagement;
    ModuleMetaInformation() = default;

    void setExportName(std::string exportName);
    void addDependency(std::string dependency);
    void setWUMSVersion(uint16_t major, uint16_t minor, uint16_t revision);
    void setWUMSVersion(const WUMSVersion &wumsVersion);
    void setInitBeforeRelocationDoneHook(bool value);
    void setSkipInitFini(bool value);
    void setSize(size_t size);

    std::string mExportName;
    std::set<std::string> mDependencyList;
    WUMSVersion mWUMSVersion           = WUMSVersion(0, 0, 0);
    bool mInitBeforeRelocationDoneHook = false;
    bool mSkipInitFini                 = false;
    size_t mSize                       = 0;
};

} // namespace WUMSLoader::Modules