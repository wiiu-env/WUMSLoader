#include "ModuleDataPersistence.h"

#include "ImportRPLInformation.h"
#include "ModuleContainer.h"
#include "globals.h"

#include "utils/logger.h"
#include "utils/utils.h"

#include <algorithm>
#include <coreinit/cache.h>

#include <map>

namespace WUMSLoader::Modules {

module_information_t *PersistedModuleData::getModuleInformation() {
    return &mRootInfo;
}
void PersistedModuleData::setUsedRPLsList(const std::map<std::string, OSDynLoad_Module, std::less<>> &usedRPls) {
    PROFILE_FUNCTION();
    // free previous allocations.
    if (mRootInfo.acquired_rpls) {
        free(mRootInfo.acquired_rpls);
        mRootInfo.acquired_rpls = nullptr;
    }
    mRootInfo.number_acquired_rpls = usedRPls.size();

    if (usedRPls.empty()) {
        mRootInfo.acquired_rpls = nullptr;
        return;
    }

    mRootInfo.acquired_rpls = static_cast<uint32_t *>(malloc(usedRPls.size() * sizeof(uint32_t)));
    if (!mRootInfo.acquired_rpls) {
        DEBUG_FUNCTION_LINE_ERR("Failed to allocate memory for mRootInfo.acquired_rpls");
        OSFatal("Failed to allocate memory");
    }
    uint32_t i = 0;
    for (auto &rpl : usedRPls) {
        mRootInfo.acquired_rpls[i] = reinterpret_cast<uint32_t>(rpl.second);
        ++i;
    }
}
void PersistedModuleData::build(const std::vector<ModuleContainer> &moduleList) {
    PROFILE_FUNCTION();
    clearModuleInfo();
    if (moduleList.empty()) {
        return;
    }

    // Pre-allocate the exact number of modules needed
    mModules.resize(moduleList.size());

    for (size_t i = 0; i < moduleList.size(); ++i) {
        buildModuleData(moduleList[i], &mModules[i]);
    }

    // Wire up the root info AFTER the vector is fully populated
    // to ensure the .data() pointer doesn't invalidate.
    mRootInfo.modules        = mModules.data();
    mRootInfo.number_modules = mModules.size();

    OSMemoryBarrier();
}

std::unique_ptr<PersistedModuleData> PersistedModuleData::create() {
    auto persistedData = std::unique_ptr<PersistedModuleData>(new PersistedModuleData());
    persistedData->clear();
    return persistedData;
}

void PersistedModuleData::clearModuleInfo() {
    mRootInfo.number_modules = 0;
    mRootInfo.modules        = nullptr;
    mModules.clear();
    mHookDataList.clear();
    mExportDataList.clear();
    mFunctionSymbolDataList.clear();
    mRelocationDataList.clear();
    mRplDataList.clear();
}

void PersistedModuleData::clearRPLInfo() {
    mRootInfo.number_acquired_rpls = 0;
    if (mRootInfo.acquired_rpls) {
        free(mRootInfo.acquired_rpls);
    }
    mRootInfo.acquired_rpls = nullptr;
}

void PersistedModuleData::clear() {
    mRootInfo.version = MODULE_INFORMATION_VERSION;
    clearModuleInfo();
    clearRPLInfo();
}

void PersistedModuleData::buildModuleData(const ModuleContainer &module, module_information_single_t *module_data) {
    if (!module_data) {
        return;
    }
    *module_data = {}; // Zero out

    buildRelocationData(module, module_data);
    buildHookData(module, module_data);
    buildExportData(module, module_data);
    buildFunctionSymbolData(module, module_data);

    const auto &metaInfo = module.getMetaInformation();
    const auto &linkInfo = module.getLinkInformation();

    module_data->module_export_name           = const_cast<char *>(metaInfo.getExportName().c_str());
    module_data->bssAddr                      = 0;
    module_data->bssSize                      = 0;
    module_data->sbssAddr                     = 0;
    module_data->sbssSize                     = 0;
    module_data->startAddress                 = linkInfo.getStartAddress();
    module_data->endAddress                   = linkInfo.getEndAddress();
    module_data->entrypoint                   = reinterpret_cast<uint32_t>(linkInfo.getEntrypoint());
    module_data->skipInitFini                 = metaInfo.isSkipInitFini();
    module_data->initBeforeRelocationDoneHook = metaInfo.isInitBeforeRelocationDoneHook();
}

void PersistedModuleData::buildFunctionSymbolData(const ModuleContainer &module, module_information_single_t *module_data) {
    const auto &symList = module.getLinkInformation().getFunctionSymbolDataList();
    if (symList.empty()) return;

    std::vector<module_function_symbol_data_t> data;
    data.reserve(symList.size());

    for (const auto &sym : symList) {
        data.push_back({const_cast<char *>(sym.getName().c_str()), sym.getAddress(), sym.getSize()});
    }
    std::ranges::sort(data, [](const auto &a, const auto &b) {
        return a.address < b.address;
    });

    mFunctionSymbolDataList.push_back(std::move(data));
    module_data->function_symbol_entries = mFunctionSymbolDataList.back().data();
    module_data->number_function_symbols = mFunctionSymbolDataList.back().size();
}

void PersistedModuleData::buildExportData(const ModuleContainer &module, module_information_single_t *module_data) {
    const auto &exportList = module.getLinkInformation().getExportDataList();
    if (exportList.empty()) return;

    std::vector<export_data_t> data;
    data.reserve(exportList.size());

    for (const auto &exp : exportList) {
        data.push_back({static_cast<uint32_t>(exp.getType()), exp.getName().c_str(), reinterpret_cast<uint32_t>(exp.getAddress())});
    }

    mExportDataList.push_back(std::move(data));
    module_data->export_entries        = mExportDataList.back().data();
    module_data->number_export_entries = mExportDataList.back().size();
}

void PersistedModuleData::buildHookData(const ModuleContainer &module, module_information_single_t *module_data) {
    const auto &hookList = module.getLinkInformation().getHookDataList();
    if (hookList.empty()) return;

    std::vector<hook_data_t> data;
    data.reserve(hookList.size());

    for (const auto &hook : hookList) {
        data.push_back({.type   = static_cast<uint32_t>(hook.getType()),
                        .target = reinterpret_cast<uint32_t>(hook.getFunctionPointer())});
    }

    mHookDataList.push_back(std::move(data));
    module_data->hook_entries        = mHookDataList.back().data();
    module_data->number_hook_entries = mHookDataList.back().size();
}

void PersistedModuleData::buildRelocationData(const ModuleContainer &module, module_information_single_t *module_data) {
    const auto &relocList = module.getLinkInformation().getRelocationDataList();
    if (relocList.empty()) return;

    // we need string_view and ImportRPLInformation* here to use the persistent string inside the ModuleContainer
    std::map<std::string_view, const ImportRPLInformation *> uniqueRpls;
    for (const auto &reloc : relocList) {
        const auto &rplInfo = reloc.getImportRPLInformation();
        uniqueRpls.try_emplace(rplInfo.getName(), &rplInfo);
    }

    std::vector<dyn_linking_import_t> rplData;
    rplData.reserve(uniqueRpls.size());

    // Map string to INDEX
    std::map<std::string_view, size_t> rplIndexMap;

    for (const auto &[name, info] : uniqueRpls) {
        rplData.push_back({.importName = name.data(),
                           .isData     = info->isData()});
        rplIndexMap[name] = rplData.size() - 1;
    }

    mRplDataList.push_back(std::move(rplData));

    // Build the Relocation data array
    std::vector<dyn_linking_relocation_entry_t> relocData;
    relocData.reserve(relocList.size());

    for (const auto &reloc : relocList) {
        const size_t targetIndex = rplIndexMap[reloc.getImportRPLInformation().getName()];
        relocData.push_back({
                .functionName = reloc.getName().c_str(),
                .importEntry  = &mRplDataList.back()[targetIndex],
                .destination  = const_cast<void *>(reloc.getDestination()),
                .type         = reloc.getType(),
                .offset       = reloc.getOffset(),
                .addend       = reloc.getAddend(),
        });
    }

    mRelocationDataList.push_back(std::move(relocData));

    // Only do this after the push_back to make sure .data() is valid!
    module_data->linking_entries        = mRelocationDataList.back().data();
    module_data->number_linking_entries = mRelocationDataList.back().size();
}

} // namespace WUMSLoader::Modules