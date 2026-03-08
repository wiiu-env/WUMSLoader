#include "ModuleAllocator.h"

#include "module/ModuleContainer.h"
#include "module/ModuleDataPersistence.h"
#include "utils/logger.h"

#include <coreinit/memdefaultheap.h>
#include <coreinit/memexpheap.h>
#include <optional>

namespace WUMSLoader::Modules {

bool ModuleAllocator::isValid() const {
    return alloc != nullptr && free != nullptr;
}

ModuleAllocator ModuleAllocator::FromExpHeap(MEMHeapHandle handle) {
    return ModuleAllocator{
            [handle](size_t size, int32_t align) { return MEMAllocFromExpHeapEx(handle, size, align); },
            [handle](void *ptr) { MEMFreeToExpHeap(handle, ptr); }};
}

std::optional<ModuleAllocator> ModuleAllocator::FromMappedMemory(const std::vector<ModuleContainer> &modules) {
    MEMAllocFromDefaultHeapExFn *allocExPtr = nullptr;
    MEMFreeToDefaultHeapFn *freePtr         = nullptr;
    for (const auto &module : modules) {
        if (!module.isLinkedAndLoaded()) {
            continue;
        }
        if (module.getMetaInformation().getExportName() != "homebrew_memorymapping") {
            continue;
        }

        for (const auto &exportData : module.getLinkInformation().getExportDataList()) {
            if (exportData.getType() != WUMS_DATA_EXPORT) {
                continue;
            }
            if (exportData.getName() == "MEMAllocFromMappedMemoryEx") {
                allocExPtr = (MEMAllocFromDefaultHeapExFn *) exportData.getAddress();
            } else if (exportData.getName() == "MEMFreeToMappedMemory") {
                freePtr = (MEMFreeToDefaultHeapFn *) exportData.getAddress();
            }
        }
        break;
    }
    if (allocExPtr && freePtr) {
        const auto allocExFunc = *allocExPtr;
        const auto freeFunc    = *freePtr;
        return ModuleAllocator{
                [allocExFunc](size_t size, int32_t align) -> void * {
                    return allocExFunc(size, align);
                },
                [freeFunc](void *ptr) {
                    freeFunc(ptr);
                }};
    }
    return std::nullopt;
}

} // namespace WUMSLoader::Modules