#include "ModuleLinkInformation.h"

#include "utils/logger.h"

#include <coreinit/cache.h>

namespace WUMSLoader::Modules {

ModuleLinkInformation::ModuleLinkInformation() : mEntrypoint(nullptr) {
}

ModuleLinkInformation::ModuleLinkInformation(ModuleLinkInformation &&src) : mDependencies(std::move(src.mDependencies)),
                                                                            mHookDataList(std::move(src.mHookDataList)),
                                                                            mRelocationDataList(std::move(src.mRelocationDataList)),
                                                                            mExportDataList(std::move(src.mExportDataList)),
                                                                            mSymbolDataList(std::move(src.mSymbolDataList)),
                                                                            mSectionInfoList(std::move(src.mSectionInfoList)),
                                                                            mEntrypoint(src.mEntrypoint),
                                                                            mModuleMemoryPool(std::move(src.mModuleMemoryPool)) {

    src.mEntrypoint = nullptr;
}

ModuleLinkInformation &ModuleLinkInformation::operator=(ModuleLinkInformation &&src) noexcept {
    if (this != &src) {
        this->mDependencies       = std::move(src.mDependencies);
        this->mHookDataList       = std::move(src.mHookDataList);
        this->mExportDataList     = std::move(src.mExportDataList);
        this->mRelocationDataList = std::move(src.mRelocationDataList);
        this->mSymbolDataList     = std::move(src.mSymbolDataList);
        this->mSectionInfoList    = std::move(src.mSectionInfoList);
        this->mModuleMemoryPool   = std::move(src.mModuleMemoryPool);
        this->mEntrypoint         = src.mEntrypoint;
        src.mEntrypoint           = nullptr;
    }
    return *this;
}

void ModuleLinkInformation::addHookData(HookData hookData) {
    mHookDataList.push_back(std::move(hookData));
}

const std::vector<HookData> &ModuleLinkInformation::getHookDataList() const {
    return mHookDataList;
}

void ModuleLinkInformation::addExportData(ExportData exportData) {
    mExportDataList.push_back(std::move(exportData));
}

const std::vector<ExportData> &ModuleLinkInformation::getExportDataList() const {
    return mExportDataList;
}

void ModuleLinkInformation::addRelocationData(RelocationData relocationData) {
    mRelocationDataList.push_back(std::move(relocationData));
}

const std::vector<RelocationData> &ModuleLinkInformation::getRelocationDataList() const {
    return mRelocationDataList;
}

void ModuleLinkInformation::addFunctionSymbolData(FunctionSymbolData symbol_data) {
    mSymbolDataList.push_back(std::move(symbol_data));
}

void ModuleLinkInformation::addSectionInfo(SectionInfo sectionInfo) {
    std::string name = sectionInfo.getName();
    mSectionInfoList.emplace(std::move(name), std::move(sectionInfo));
}

void ModuleLinkInformation::addDependency(std::string_view dependency) {
    mDependencies.emplace(dependency);
}

void ModuleLinkInformation::setEntrypoint(void *val) {
    mEntrypoint = val;
}

const std::map<std::string, SectionInfo> &ModuleLinkInformation::getSectionInfoList() const {
    return mSectionInfoList;
}

std::optional<SectionInfo> ModuleLinkInformation::getSectionInfo(const std::string &sectionName) const {
    if (const auto it = mSectionInfoList.find(sectionName); it != mSectionInfoList.end()) {
        return it->second;
    }
    return std::nullopt;
}

const std::vector<FunctionSymbolData> &ModuleLinkInformation::getFunctionSymbolDataList() const {
    return mSymbolDataList;
}

void *ModuleLinkInformation::getEntrypoint() const {
    return mEntrypoint;
}

uint32_t ModuleLinkInformation::getStartAddress() const {
    return reinterpret_cast<uint32_t>(mModuleMemoryPool.dataView().data());
}

uint32_t ModuleLinkInformation::getEndAddress() const {
    return reinterpret_cast<uint32_t>(mModuleMemoryPool.dataView().data()) + mModuleMemoryPool.dataView().size();
}
const std::set<std::string> &ModuleLinkInformation::getDependencyList() const {
    return mDependencies;
}

std::span<relocation_trampoline_entry_t> ModuleLinkInformation::getTrampData() const {
    if (mModuleMemoryPool && mModuleMemoryPool.numberOfSegments() < MEMORY_POOL_INDEX_TRAMP + 1) {
        DEBUG_FUNCTION_LINE_ERR("Failed to return trampoline data. Memory is either not valid or has not enough segments");
        return {};
    }
    const auto &entry = mModuleMemoryPool[MEMORY_POOL_INDEX_TRAMP]; // 1 is tramp data
    return std::span(static_cast<relocation_trampoline_entry_t *>(entry.data()), entry.size() / sizeof(relocation_trampoline_entry_t));
}

bool ModuleLinkInformation::hasValidData() const {
    return mModuleMemoryPool && mModuleMemoryPool.numberOfSegments() >= 3;
}

void ModuleLinkInformation::flushCache() const {
    if (!mModuleMemoryPool) return;
    DCFlushRange((void *) mModuleMemoryPool.dataView().data(), mModuleMemoryPool.dataView().size_bytes());
    ICInvalidateRange((void *) mModuleMemoryPool.dataView().data(), mModuleMemoryPool.dataView().size_bytes());
}

} // namespace WUMSLoader::Modules
