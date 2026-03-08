#pragma once

#include "module/ModuleContainer.h"
#include "utils/SegmentedTimer.h"

#include <wums/hooks.h>

#include <coreinit/dynload.h>
#include <coreinit/memheap.h>

#include <map>
#include <memory>
#include <vector>

#include <cstdint>

namespace WUMSLoader::Modules {
class PersistedModuleData;
}

extern uint8_t gInitCalled;
extern MEMHeapHandle gHeapHandle;
extern std::unique_ptr<WUMSLoader::Modules::PersistedModuleData> gModuleInformation;
extern std::vector<WUMSLoader::Modules::ModuleContainer> gLoadedModules;
extern std::unique_ptr<module_information_single_t[]> gModuleDataInfo;
extern std::map<std::string, OSDynLoad_Module, std::less<>> gUsedRPLs;
extern std::vector<void *> gAllocatedAddresses;

extern WUMSRPLAllocatorAllocFn gCustomRPLAllocatorAllocFn;
extern WUMSRPLAllocatorFreeFn gCustomRPLAllocatorFreeFn;