#pragma once

#include <wums/defines/module_defines.h>

#include <coreinit/dynload.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace WUMSLoader::Modules {
class ModuleContainer;
class PersistedModuleData {
public:
    [[nodiscard]] module_information_t *getModuleInformation();

    void setUsedRPLsList(const std::map<std::string, OSDynLoad_Module, std::less<>> &usedRPls);

    void build(const std::vector<ModuleContainer> &moduleList);

    static std::unique_ptr<PersistedModuleData> create();

private:
    PersistedModuleData() = default;

    void clear();
    void clearModuleInfo();
    void clearRPLInfo();

    // Internal builders
    void buildModuleData(const ModuleContainer &module, module_information_single_t *module_data);
    void buildRelocationData(const ModuleContainer &module, module_information_single_t *module_data);
    void buildExportData(const ModuleContainer &module, module_information_single_t *module_data);
    void buildHookData(const ModuleContainer &module, module_information_single_t *module_data);
    void buildFunctionSymbolData(const ModuleContainer &module, module_information_single_t *module_data);

    module_information_t mRootInfo = {};

    // Pure standard library memory management!
    std::vector<module_information_single_t> mModules;
    std::vector<std::vector<hook_data_t>> mHookDataList;
    std::vector<std::vector<export_data_t>> mExportDataList;
    std::vector<std::vector<module_function_symbol_data_t>> mFunctionSymbolDataList;
    std::vector<std::vector<dyn_linking_relocation_entry_t>> mRelocationDataList;
    std::vector<std::vector<dyn_linking_import_t>> mRplDataList;
};
} // namespace WUMSLoader::Modules