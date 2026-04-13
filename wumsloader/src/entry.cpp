#include "entry.h"

#include "defines.h"
#include "globals.h"
#include "module/HooksManagement.h"
#include "module/ModuleDataPersistence.h"
#include "module/ModuleManagement.h"
#include "version.h"

#include "module/RelocationUtils.h"
#include "utils/SegmentedTimer.h"
#include "utils/dynamic.h"
#include "utils/logger.h"
#include "utils/memory.h"
#include "utils/reent.h"

#include <coreinit/debug.h>
#include <coreinit/interrupts.h>
#include <coreinit/kernel.h>
#include <coreinit/memexpheap.h>
#include <coreinit/thread.h>

#include <string>

#include <cstdint>

#define VERSION "v0.3.0"

void wipeStack(void *stackEnd) {
    volatile char current_stack_marker = 0;
    volatile char *wipePtr             = static_cast<volatile char *>(stackEnd) + 16;
    const char *safeLimit              = reinterpret_cast<char *>(reinterpret_cast<uintptr_t>(&current_stack_marker) - 256);

    if (wipePtr >= safeLimit) {
        return;
    }

    const auto state = OSDisableInterrupts();
    while (const_cast<char *>(wipePtr) < safeLimit) {
        *wipePtr = 0;
        wipePtr++;
    }

    OSRestoreInterrupts(state);
}


// We need to wrap it to make sure the main function is called AFTER our code.
// The compiler tries to optimize this otherwise and calling the main function earlier
extern "C" int _start(int argc, char **argv) {
    InitFunctionPointers();

    static uint8_t ucSetupRequired = 1;
    if (ucSetupRequired) {
        const auto heapSpan = getMemoryForHeap();
        gHeapHandle         = MEMCreateExpHeapEx(heapSpan.data(), heapSpan.size_bytes(), MEM_HEAP_FLAG_USE_LOCK);
        if (!gHeapHandle) {
            OSFatal("Failed to alloc heap");
        }

        __init();
        ucSetupRequired = 0;
    }

    uint32_t upid = OSGetUPID();
    if (upid == 2 || upid == 15) {
        doStart(argc, argv);
    }

    // Some games like TNT Racers (00050000-10142800) have parts of the games state on the stack with uninitialized fields.
    // Usually the stack is completely empty when booting into a game, but our modules/plugins run on the same thread, leaving "garbage"" on the (unused) stack.
    // To make sure the stack is as clean as possible, we want to clear it
    wipeStack(OSGetCurrentThread()->stackEnd);

    KernelInfo0 kernelInfo0;
    __KernelGetInfo0(&kernelInfo0, 0);
    asm(
            "mr 13,%0\n"
            "mr 2,%1\n" ::"r"(kernelInfo0.sdaBase),
            "r"(kernelInfo0.sda2Base)
            :);

    OSCheckActiveThreads();
    if (argc == WUMS_LOADER_SETUP_MAGIC_WORD) {
        DEBUG_FUNCTION_LINE("Skip calling the real main function because we just want to setup WUMS");
        return 0;
    }
    return ((int (*)(int, char **))(*(unsigned int *) 0x1005E040))(argc, argv);
}

extern "C" uint32_t OSGetBootPMFlags(void);

void doStart(int argc, char **argv) {
    using namespace WUMSLoader;
    uint32_t bootFlags = OSGetBootPMFlags();
    /*
     * Bit 13 - OS relaunch (OSForceFullRelaunch()).
       See more https://wiiubrew.org/wiki/Boot1#PowerFlags */
    if ((bootFlags & 0x00002000) != 0 && argc == WUMS_LOADER_SETUP_MAGIC_WORD) {
        OSReport("OSForceFullRelaunch detected, skipping WUMS\n");
        return;
    }
    init_wut();
    initLogging();

    // We must be 100% sure we never call this more than once per application cycle
    ClearDanglingReentPtr();

    OSReport("Running WUMSLoader " VERSION VERSION_EXTRA "\n");

#ifdef WUMS_ENABLE_PROFILING
    Utils::SegmentedTimer mainTimer("WUMSLoader Main");
    Utils::SegmentedTimer::globalTimer = &mainTimer;
#endif

    gUsedRPLs.clear();
    // If an allocated rpl was not released properly (e.g. if something else calls OSDynload_Acquire without releasing it)
    // memory gets leaked. Let's clean this up!
    for (auto &addr : gAllocatedAddresses) {
        DEBUG_FUNCTION_LINE_WARN("Memory allocated by OSDynload was not freed properly, let's clean it up! (%p)", addr);
        free((void *) addr);
    }
    gAllocatedAddresses.clear();

    if (!gInitCalled) {
        PROFILE_BLOCK("Init modules");
        gInitCalled        = 1;
        gModuleInformation = Modules::PersistedModuleData::create();

        std::string modulesBasePath = std::string(getEnvironmentStringBuffer().data()) + "/modules";
        DEBUG_FUNCTION_LINE("Trying to load module from: %s", modulesBasePath.c_str());
        gLoadedModules = Modules::ModuleManagement::loadAndLinkModules(modulesBasePath, gUsedRPLs, gHeapHandle, *gModuleInformation);
    } else {
        PROFILE_BLOCK("Relocate modules");
        DEBUG_FUNCTION_LINE("Resolve relocations and load unloaded rpls functions");

        Modules::HooksManagement::CallHook(gLoadedModules, WUMS_HOOK_CLEAR_ALLOCATED_RPL_MEMORY);
        Modules::RelocationUtils::ResolveRelocations(gLoadedModules, Modules::RelocationUtils::ExternalRPLLoadingStrategy::LOAD_EXTERNAL_RPLS, gUsedRPLs);
        Modules::HooksManagement::CallHook(gLoadedModules, WUMS_HOOK_RELOCATIONS_DONE);
    }

    DEBUG_FUNCTION_LINE_VERBOSE("MEMGetTotalFreeSizeForExpHeap(gHeapHandle):          %f KiB", MEMGetTotalFreeSizeForExpHeap(gHeapHandle) / 1024.0);
    DEBUG_FUNCTION_LINE_VERBOSE("MEMGetAllocatableSizeForExpHeapEx(gHeapHandle,0x40): %f KiB", MEMGetAllocatableSizeForExpHeapEx(gHeapHandle, 0x40) / 1024.0);

    gModuleInformation->setUsedRPLsList(gUsedRPLs);

    Modules::HooksManagement::CallHook(gLoadedModules, WUMS_HOOK_INIT_WUT_DEVOPTAB);
    Modules::HooksManagement::CallHook(gLoadedModules, WUMS_HOOK_INIT_WUT_SOCKETS);
    Modules::HooksManagement::CallHook(gLoadedModules, WUMS_HOOK_APPLICATION_STARTS);
    Modules::HooksManagement::CallHook(gLoadedModules, WUMS_HOOK_ALL_APPLICATION_STARTS_DONE);

    Memory_CheckHeaps();

    deinitLogging();
    fini_wut();
}
