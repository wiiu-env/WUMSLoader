#pragma once

#include "utils/HeapMemoryFixedSize.h"

#include <coreinit/memheap.h>

#include <optional>

namespace WUMSLoader::Modules {
class ModuleContainer;
struct ModuleAllocator {
    HeapMemoryFixedSizePool::AllocFunc alloc;
    HeapMemoryFixedSizePool::FreeFunc free;

    [[nodiscard]] bool isValid() const;

    static ModuleAllocator FromExpHeap(MEMHeapHandle handle);
    static std::optional<ModuleAllocator> FromMappedMemory(const std::vector<ModuleContainer> &modules);
};
} // namespace WUMSLoader::Modules