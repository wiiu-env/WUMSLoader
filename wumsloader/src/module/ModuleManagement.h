#pragma once

#include <coreinit/dynload.h>
#include <coreinit/memheap.h>

#include <map>
#include <string>
#include <vector>

namespace WUMSLoader::Modules {
class PersistedModuleData;
class ModuleContainer;

class ModuleManagement {
public:
    static std::vector<ModuleContainer> loadAndLinkModules(const std::string &basePath, std::map<std::string, OSDynLoad_Module, std::less<>> &usedRPls, MEMHeapHandle defaultHeapHandle, PersistedModuleData &persistedData);
};
} // namespace WUMSLoader::Modules
