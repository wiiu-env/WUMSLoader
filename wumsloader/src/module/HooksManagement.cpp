#include "HooksManagement.h"

#include "ModuleContainer.h"
#include "ModuleDataPersistence.h"
#include "globals.h"
#include "utils/logger.h"

#include <coreinit/memexpheap.h>


namespace WUMSLoader::Modules::HooksManagement {

namespace {

#ifdef DEBUG
constexpr std::string_view hookNameToStr(wums_hook_type_t hook) {
    switch (hook) {
        case WUMS_HOOK_INIT_WUT_MALLOC:
            return "WUMS_HOOK_INIT_WUT_MALLOC";
        case WUMS_HOOK_FINI_WUT_MALLOC:
            return "WUMS_HOOK_FINI_WUT_MALLOC";
        case WUMS_HOOK_INIT_WUT_NEWLIB:
            return "WUMS_HOOK_INIT_WUT_NEWLIB";
        case WUMS_HOOK_FINI_WUT_NEWLIB:
            return "WUMS_HOOK_FINI_WUT_NEWLIB";
        case WUMS_HOOK_INIT_WUT_STDCPP:
            return "WUMS_HOOK_INIT_WUT_STDCPP";
        case WUMS_HOOK_FINI_WUT_STDCPP:
            return "WUMS_HOOK_FINI_WUT_STDCPP";
        case WUMS_HOOK_INIT_WUT_DEVOPTAB:
            return "WUMS_HOOK_INIT_WUT_DEVOPTAB";
        case WUMS_HOOK_FINI_WUT_DEVOPTAB:
            return "WUMS_HOOK_FINI_WUT_DEVOPTAB";
        case WUMS_HOOK_INIT_WUT_SOCKETS:
            return "WUMS_HOOK_INIT_WUT_SOCKETS";
        case WUMS_HOOK_FINI_WUT_SOCKETS:
            return "WUMS_HOOK_FINI_WUT_SOCKETS";
        case WUMS_HOOK_INIT_WRAPPER:
            return "WUMS_HOOK_INIT_WRAPPER";
        case WUMS_HOOK_FINI_WRAPPER:
            return "WUMS_HOOK_FINI_WRAPPER";
        case WUMS_HOOK_INIT:
            return "WUMS_HOOK_INIT";
        case WUMS_HOOK_APPLICATION_STARTS:
            return "WUMS_HOOK_APPLICATION_STARTS";
        case WUMS_HOOK_APPLICATION_ENDS:
            return "WUMS_HOOK_APPLICATION_ENDS";
        case WUMS_HOOK_RELOCATIONS_DONE:
            return "WUMS_HOOK_RELOCATIONS_DONE";
        case WUMS_HOOK_APPLICATION_REQUESTS_EXIT:
            return "WUMS_HOOK_APPLICATION_REQUESTS_EXIT";
        case WUMS_HOOK_DEINIT:
            return "WUMS_HOOK_DEINIT";
        case WUMS_HOOK_ALL_APPLICATION_STARTS_DONE:
            return "WUMS_HOOK_ALL_APPLICATION_STARTS_DONE";
        case WUMS_HOOK_ALL_APPLICATION_ENDS_DONE:
            return "WUMS_HOOK_ALL_APPLICATION_ENDS_DONE";
        case WUMS_HOOK_ALL_APPLICATION_REQUESTS_EXIT_DONE:
            return "WUMS_HOOK_ALL_APPLICATION_REQUESTS_EXIT_DONE";
        case WUMS_HOOK_GET_CUSTOM_RPL_ALLOCATOR:
            return "WUMS_HOOK_GET_CUSTOM_RPL_ALLOCATOR";
        case WUMS_HOOK_CLEAR_ALLOCATED_RPL_MEMORY:
            return "WUMS_HOOK_CLEAR_ALLOCATED_RPL_MEMORY";
        case WUMS_HOOK_INIT_WUT_THREAD:
            return "WUMS_HOOK_INIT_WUT_THREAD";
    }
    return "";
}
#endif

} // namespace


void CallHook(const std::vector<ModuleContainer> &modules, wums_hook_type_t type, bool condition) {
    if (condition) {
        CallHook(modules, type);
    }
}

void CallHook(const std::vector<ModuleContainer> &modules, wums_hook_type_t type) {
    DEBUG_FUNCTION_LINE_VERBOSE("Calling hook of type %s [%d] for all modules", hookNameToStr(type).data(), type);
    for (auto &curModule : modules) {
        CallHook(curModule, type);
    }
}

void CallHook(const ModuleContainer &module, wums_hook_type_t type, bool condition) {
    if (condition) {
        CallHook(module, type);
    }
}

void CallHook(const ModuleContainer &module, wums_hook_type_t type) {
    if (!module.isLinkedAndLoaded()) {
        return;
    }
    PROFILE_FUNCTION();
#ifdef DEBUG
    bool foundHook = false;
#endif
    for (auto &curHook : module.getLinkInformation().getHookDataList()) {
        auto func_ptr = (uint32_t) curHook.getFunctionPointer();
        if (func_ptr == 0) {
            DEBUG_FUNCTION_LINE_ERR("Module %s: hook ptr was NULL", module.getMetaInformation().getExportName().c_str());
            break;
        }

        if (type == curHook.getType()) {
#ifdef DEBUG
            foundHook = true;
#endif

            if ((type == WUMS_HOOK_APPLICATION_STARTS ||
                 type == WUMS_HOOK_APPLICATION_ENDS ||
                 type == WUMS_HOOK_INIT_WUT_MALLOC ||
                 type == WUMS_HOOK_FINI_WUT_MALLOC ||
                 type == WUMS_HOOK_INIT_WUT_NEWLIB ||
                 type == WUMS_HOOK_FINI_WUT_NEWLIB ||
                 type == WUMS_HOOK_INIT_WUT_STDCPP ||
                 type == WUMS_HOOK_FINI_WUT_STDCPP ||
                 type == WUMS_HOOK_INIT_WUT_DEVOPTAB ||
                 type == WUMS_HOOK_FINI_WUT_DEVOPTAB ||
                 type == WUMS_HOOK_INIT_WUT_SOCKETS ||
                 type == WUMS_HOOK_FINI_WUT_SOCKETS ||
                 type == WUMS_HOOK_INIT_WRAPPER ||
                 type == WUMS_HOOK_FINI_WRAPPER ||
                 type == WUMS_HOOK_DEINIT ||
                 type == WUMS_HOOK_ALL_APPLICATION_STARTS_DONE ||
                 type == WUMS_HOOK_ALL_APPLICATION_ENDS_DONE ||
                 type == WUMS_HOOK_CLEAR_ALLOCATED_RPL_MEMORY ||
                 type == WUMS_HOOK_APPLICATION_REQUESTS_EXIT ||
                 type == WUMS_HOOK_ALL_APPLICATION_REQUESTS_EXIT_DONE ||
                 type == WUMS_HOOK_INIT_WUT_THREAD)) {
                DEBUG_FUNCTION_LINE_VERBOSE("Calling hook of type %s [%d] %d for %s: %p", hookNameToStr(type).data(), type, curHook.getType(), module.getMetaInformation().getExportName().c_str(), curHook.getFunctionPointer());
                ((void (*)())((uint32_t *) func_ptr))();
                break;
            } else if (type == WUMS_HOOK_INIT ||
                       type == WUMS_HOOK_RELOCATIONS_DONE) {
                DEBUG_FUNCTION_LINE_VERBOSE("Calling hook of type %s [%d] %d for %s: %p", hookNameToStr(type).data(), type, curHook.getType(), module.getMetaInformation().getExportName().c_str(), curHook.getFunctionPointer());
                wums_app_init_args_t args;
                args.module_information = gModuleInformation->getModuleInformation();
                ((void (*)(wums_app_init_args_t *))((uint32_t *) func_ptr))(&args);
            } else if (type == WUMS_HOOK_GET_CUSTOM_RPL_ALLOCATOR) {
                DEBUG_FUNCTION_LINE_VERBOSE("Calling hook of type %s [%d] %d for %s: %p", hookNameToStr(type).data(), type, curHook.getType(), module.getMetaInformation().getExportName().c_str(), curHook.getFunctionPointer());

                const auto [allocFn, freeFn] = reinterpret_cast<wums_internal_custom_rpl_allocator_t (*)()>(reinterpret_cast<uint32_t *>(func_ptr))();
                gCustomRPLAllocatorAllocFn   = allocFn;
                gCustomRPLAllocatorFreeFn    = freeFn;

            } else {
                DEBUG_FUNCTION_LINE_ERR("#########################################");
                DEBUG_FUNCTION_LINE_ERR("#########HOOK NOT IMPLEMENTED %d#########", type);
                DEBUG_FUNCTION_LINE_ERR("#########################################");
            }
            break;
        }
    }
#ifdef DEBUG
    if (foundHook && !MEMCheckExpHeap(MEMGetBaseHeapHandle(MEM_BASE_HEAP_MEM2), MEM_EXP_HEAP_CHECK_FLAGS_LOG_ERRORS)) {
        DEBUG_FUNCTION_LINE_ERR("MEM2 default heap is corrupted while calling hook %s for module %s", hookNameToStr(type).data(), module.getMetaInformation().getExportName().c_str());
        OSFatal("WUMSLoader: MEM2 default heap is corrupted. \n Please restart the console.");
    }
#endif
}


} // namespace WUMSLoader::Modules::HooksManagement