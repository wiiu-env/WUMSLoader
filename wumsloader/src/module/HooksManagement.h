#pragma once

#include <wums/hooks.h>

#include <vector>

namespace WUMSLoader::Modules {

class ModuleContainer;

namespace HooksManagement {

void CallHook(const std::vector<ModuleContainer> &modules, wums_hook_type_t type, bool condition);

void CallHook(const std::vector<ModuleContainer> &modules, wums_hook_type_t type);

void CallHook(const ModuleContainer &module, wums_hook_type_t type, bool condition);

void CallHook(const ModuleContainer &module, wums_hook_type_t type);

} // namespace HooksManagement
} // namespace WUMSLoader::Modules