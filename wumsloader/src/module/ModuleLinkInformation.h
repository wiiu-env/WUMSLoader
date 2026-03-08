#pragma once

#include "ExportData.h"
#include "FunctionSymbolData.h"
#include "HookData.h"
#include "RelocationData.h"
#include "SectionInfo.h"

#include "utils/HeapMemoryFixedSize.h"

#include <map>
#include <optional>
#include <set>
#include <vector>

namespace WUMSLoader::Modules {

class ModuleLinkInformation {
    static constexpr uint32_t MEMORY_POOL_INDEX_TEXT  = 0;
    static constexpr uint32_t MEMORY_POOL_INDEX_TRAMP = 1;
    static constexpr uint32_t MEMORY_POOL_INDEX_DATA  = 2;

public:
    ModuleLinkInformation(const ModuleLinkInformation &) = delete;

    ModuleLinkInformation(ModuleLinkInformation &&src) noexcept;

    ModuleLinkInformation &operator=(ModuleLinkInformation &&src) noexcept;

    [[nodiscard]] const std::vector<ExportData> &getExportDataList() const;

    [[nodiscard]] const std::vector<HookData> &getHookDataList() const;

    [[nodiscard]] const std::vector<RelocationData> &getRelocationDataList() const;

    [[nodiscard]] const std::map<std::string, SectionInfo> &getSectionInfoList() const;

    [[nodiscard]] std::optional<SectionInfo> getSectionInfo(const std::string &sectionName) const;

    [[nodiscard]] const std::vector<FunctionSymbolData> &getFunctionSymbolDataList() const;

    [[nodiscard]] void *getEntrypoint() const;

    [[nodiscard]] uint32_t getStartAddress() const;

    [[nodiscard]] uint32_t getEndAddress() const;

    [[nodiscard]] const std::set<std::string> &getDependencyList() const;

    [[nodiscard]] std::span<relocation_trampoline_entry_t> getTrampData() const;

    [[nodiscard]] bool hasValidData() const;

    void flushCache() const;

private:
    ModuleLinkInformation();

    void addHookData(HookData hookData);

    void addExportData(ExportData exportData);

    void addRelocationData(RelocationData relocationData);

    void addFunctionSymbolData(FunctionSymbolData symbolData);

    void addSectionInfo(SectionInfo sectionInfo);

    void addDependency(std::string_view dependency);

    void setEntrypoint(void *val);

    std::set<std::string> mDependencies;
    std::vector<HookData> mHookDataList;
    std::vector<RelocationData> mRelocationDataList;
    std::vector<ExportData> mExportDataList;

    std::vector<FunctionSymbolData> mSymbolDataList;
    std::map<std::string, SectionInfo> mSectionInfoList;

    void *mEntrypoint;

    HeapMemoryFixedSizePool mModuleMemoryPool;

    friend class ModuleLinkInformationFactory;
};
} // namespace WUMSLoader::Modules
