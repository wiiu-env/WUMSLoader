#include "globals.h"

#include "module/ModuleContainer.h"
#include "module/ModuleDataPersistence.h"

MEMHeapHandle gHeapHandle __attribute__((section(".data"))) = nullptr;
uint8_t gInitCalled __attribute__((section(".data")))       = 0;
std::unique_ptr<WUMSLoader::Modules::PersistedModuleData> gModuleInformation __attribute__((section(".data")));
std::vector<WUMSLoader::Modules::ModuleContainer> gLoadedModules __attribute__((section(".data")));
std::unique_ptr<module_information_single_t[]> gModuleDataInfo __attribute__((section(".data")));

std::map<std::string, OSDynLoad_Module, std::less<>> gUsedRPLs __attribute__((section(".data")));
std::vector<void *> gAllocatedAddresses __attribute__((section(".data")));

WUMSRPLAllocatorAllocFn gCustomRPLAllocatorAllocFn __attribute__((section(".data"))) = nullptr;
WUMSRPLAllocatorFreeFn gCustomRPLAllocatorFreeFn __attribute__((section(".data")))   = nullptr;