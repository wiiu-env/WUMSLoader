/****************************************************************************
 * Copyright (C) 2022 Maschell
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 ****************************************************************************/

#include "ModuleLinkInformationFactory.h"

#include "ExportData.h"
#include "FunctionSymbolData.h"
#include "HookData.h"
#include "ImportRPLInformation.h"
#include "ModuleAllocator.h"
#include "ModuleLinkInformation.h"
#include "SectionInfo.h"

#include "ElfUtils.h"
#include "ModuleMetaInformation.h"
#include "globals.h"
#include "utils/OnLeavingScope.h"
#include "utils/logger.h"
#include "utils/utils.h"

#include "../utils/LoadedFile.h"
#include "elfio/elfio.hpp"
#include "utils/wiiu_zlib.hpp"

#include <wums/exports.h>

#include <coreinit/memdefaultheap.h>

#include <optional>
#include <span>
#include <wums/hooks.h>

namespace WUMSLoader::Modules {

using namespace ELFIO;

namespace {
bool predictRequiredTrampolineCount(const elfio &reader, uint32_t &outTrampCount) {
    for (const auto &parentSec : reader.sections) {
        if ((parentSec->get_type() == SHT_PROGBITS || parentSec->get_type() == SHT_NOBITS) && (parentSec->get_flags() & SHF_ALLOC)) {
            for (const auto &psec : reader.sections) {
                if ((psec->get_type() == SHT_REL || psec->get_type() == SHT_RELA) &&
                    psec->get_info() == parentSec->get_index()) {

                    const relocation_section_accessor rel(reader, psec.get());
                    const symbol_section_accessor symbols(reader, reader.sections[static_cast<Elf_Half>(psec->get_link())]);

                    Elf_Word symbol = 0;
                    Elf64_Addr offset;
                    Elf_Word type;
                    Elf_Sxword addend;
                    std::string sym_name;
                    Elf64_Addr sym_value;
                    Elf_Xword size;
                    unsigned char bind;
                    unsigned char symbolType;
                    Elf_Half sym_section_index;
                    unsigned char other;

                    for (uint32_t j = 0; j < static_cast<uint32_t>(rel.get_entries_num()); ++j) {
                        if (!rel.get_entry(j, offset, symbol, type, addend)) {
                            DEBUG_FUNCTION_LINE_ERR("Failed to get relocation");
                            return false;
                        }

                        if (!symbols.get_symbol(symbol, sym_name, sym_value, size,
                                                bind, symbolType, sym_section_index, other)) {
                            DEBUG_FUNCTION_LINE_ERR("Failed to get symbol");
                            return false;
                        }

                        if (sym_section_index == SHN_ABS) {
                            //
                        } else if (sym_section_index > SHN_LORESERVE) {
                            DEBUG_FUNCTION_LINE_ERR("NOT IMPLEMENTED: %04X", sym_section_index);
                            return false;
                        }

                        if (type == ElfUtils::R_PPC_REL24) {
                            const auto target      = static_cast<int32_t>(offset);
                            const auto value       = static_cast<int32_t>(sym_value + addend);
                            const auto newDistance = value - target;

                            constexpr auto maxJumpDistance     = 0x1FFFFFC;
                            constexpr auto maxUsedJumpDistance = maxJumpDistance - 0x10000;

                            if (newDistance > maxUsedJumpDistance || newDistance < -maxUsedJumpDistance) {
                                outTrampCount++;
                            }
                        }
                    }
                }
            }
        }
    }
    return true;
}

bool linkSection(const elfio &reader, uint32_t section_index, uint32_t destination, uint32_t base_text, uint32_t base_data, std::span<relocation_trampoline_entry_t> trampolineData) {
    for (const auto &psec : reader.sections) {
        if (psec->get_info() == section_index) {
            DEBUG_FUNCTION_LINE_VERBOSE("Found relocation section %s", psec->get_name().c_str());
            relocation_section_accessor rel(reader, psec.get());
            symbol_section_accessor symbols(reader, reader.sections[(Elf_Half) psec->get_link()]);
            for (uint32_t j = 0; j < (uint32_t) rel.get_entries_num(); ++j) {
                Elf_Word symbol = 0;
                Elf64_Addr offset;
                Elf_Word type;
                Elf_Sxword addend;
                std::string sym_name;
                Elf64_Addr sym_value;

                if (!rel.get_entry(j, offset, symbol, type, addend)) {
                    DEBUG_FUNCTION_LINE_ERR("Failed to get relocation");
                    return false;
                }

                // Find the symbol
                Elf_Xword size;
                unsigned char bind;
                unsigned char symbolType;
                Elf_Half sym_section_index;
                unsigned char other;

                if (!symbols.get_symbol(symbol, sym_name, sym_value, size,
                                        bind, symbolType, sym_section_index, other)) {
                    DEBUG_FUNCTION_LINE_ERR("Failed to get symbol");
                    return false;
                }

                auto adjusted_sym_value = (uint32_t) sym_value;
                if ((adjusted_sym_value >= 0x02000000) && adjusted_sym_value < 0x10000000) {
                    adjusted_sym_value -= 0x02000000;
                    adjusted_sym_value += base_text;
                } else if ((adjusted_sym_value >= 0x10000000) && adjusted_sym_value < 0xC0000000) {
                    adjusted_sym_value -= 0x10000000;
                    adjusted_sym_value += base_data;
                } else if (adjusted_sym_value >= 0xC0000000) {
                    //DEBUG_FUNCTION_LINE("Skip imports");
                    // Skip imports
                    continue;
                } else if (adjusted_sym_value == 0x0) {
                    //
                } else {
                    DEBUG_FUNCTION_LINE_ERR("Unhandled case %08X", adjusted_sym_value);
                    return false;
                }

                auto adjusted_offset = (uint32_t) offset;
                if ((offset >= 0x02000000) && offset < 0x10000000) {
                    adjusted_offset -= 0x02000000;
                } else if ((offset >= 0x10000000) && offset < 0xC0000000) {
                    adjusted_offset -= 0x10000000;
                } else if (offset >= 0xC0000000) {
                    adjusted_offset -= 0xC0000000;
                }

                if (sym_section_index == SHN_ABS) {
                    //
                } else if (sym_section_index > SHN_LORESERVE) {
                    DEBUG_FUNCTION_LINE_ERR("NOT IMPLEMENTED: %04X", sym_section_index);
                    return false;
                }

                if (!ElfUtils::elfLinkOne(type, adjusted_offset, addend, destination, adjusted_sym_value, trampolineData, RELOC_TYPE_FIXED)) {
                    DEBUG_FUNCTION_LINE_ERR("Link failed");
                    return false;
                }
            }

            DEBUG_FUNCTION_LINE_VERBOSE("done");
            return true;
        }
    }
    return true;
}

} // namespace

std::optional<ModuleLinkInformation> ModuleLinkInformationFactory::loadAndLink(const std::span<uint8_t> buffer, const ModuleAllocator &moduleAllocator, ModuleLinkErrors &error) {
    PROFILE_FUNCTION();

    error = ModuleLinkErrors::MODULE_LINK_ERROR_NONE;

    // Load ELF data
    elfio reader(new wiiu_zlib);
    if (!reader.load(reinterpret_cast<const char *>(buffer.data()), buffer.size())) {
        DEBUG_FUNCTION_LINE_ERR("Failed to parse WMS");
        error = ModuleLinkErrors::MODULE_LINK_ERROR_ELFIO_PARSE_FAILED;
        return {};
    }
    uint32_t sec_num = reader.sections.size();
    ModuleLinkInformation moduleInfo;

    auto destinationsData = make_unique_nothrow<uint8_t *[]>(sec_num);
    if (!destinationsData) {
        DEBUG_FUNCTION_LINE_ERR("Failed alloc memory for destinations array");
        error = ModuleLinkErrors::MODULE_LINK_ERROR_MALLOC_FAILED;
        return std::nullopt;
    }
    std::span destinations(destinationsData.get(), sec_num);

    uint32_t totalSize = 0;

    uint32_t textSize = 0;
    uint32_t dataSize = 0;

    for (uint32_t i = 0; i < sec_num; ++i) {
        section *psec = reader.sections[i];
        if (psec->get_type() == 0x80000002) {
            continue;
        }

        if ((psec->get_type() == SHT_PROGBITS || psec->get_type() == SHT_NOBITS) && (psec->get_flags() & SHF_ALLOC)) {
            uint32_t sectionSize = psec->get_size();
            auto address         = (uint32_t) psec->get_address();
            if ((address >= 0x02000000) && address < 0x10000000) {
                textSize += sectionSize + psec->get_addr_align();
            } else if ((address >= 0x10000000) && address < 0xC0000000) {
                dataSize += sectionSize + psec->get_addr_align();
            } else if (psec->get_name().starts_with(".wums.")) {
                dataSize += sectionSize + psec->get_addr_align();
            }
        }
    }

    uint32_t expectedTramps = 0;
    if (!predictRequiredTrampolineCount(reader, expectedTramps)) {
        DEBUG_FUNCTION_LINE_WARN("Failed to predict required trampoline count");
    }

    // Add 20 tramp slots by default to any plugin to be safe.
    // This alone should already be more than enough from my current observations
    expectedTramps += 20;

    size_t trampDataSize = (expectedTramps) * sizeof(relocation_trampoline_entry_t);

    // We have to have the .text section and trampolines as close as possible in memory
    // Lets create a shared memory pool for both of them
    HeapMemoryFixedSizePool moduleMemoryPool(moduleAllocator.alloc, moduleAllocator.free, {textSize, trampDataSize, dataSize});
    if (!moduleMemoryPool || moduleMemoryPool.numberOfSegments() < 3) {
        DEBUG_FUNCTION_LINE_ERR("Failed to alloc memory for the .text section (%d bytes) and tramp data (%d bytes)", textSize, trampDataSize);
        error = ModuleLinkErrors::MODULE_LINK_ERROR_MALLOC_FAILED;
        return std::nullopt;
    }
    // Segment 0 is the .text data
    const auto &text_data = moduleMemoryPool[ModuleLinkInformation::MEMORY_POOL_INDEX_TEXT];
    // Segment 1 the tramp data
    const auto &tramp_data = moduleMemoryPool[ModuleLinkInformation::MEMORY_POOL_INDEX_TRAMP];
    memset(tramp_data.data(), 0, trampDataSize);
    std::span trampolineList(static_cast<relocation_trampoline_entry_t *>(tramp_data.data()), expectedTramps);
    // Segment 2 the data data
    const auto &data_data = moduleMemoryPool[ModuleLinkInformation::MEMORY_POOL_INDEX_DATA];

    uint32_t entrypoint = reinterpret_cast<uint32_t>(text_data.data()) + static_cast<uint32_t>(reader.get_entry()) - 0x02000000;

    for (const auto &psec : reader.sections) {
        if (psec->get_type() == 0x80000002 || psec->get_name() == ".wut_load_bounds") {
            continue;
        }

        if ((psec->get_type() == SHT_PROGBITS || psec->get_type() == SHT_NOBITS) && (psec->get_flags() & SHF_ALLOC)) {
            uint32_t sectionSize = psec->get_size();
            auto address         = static_cast<uint32_t>(psec->get_address());

            uint32_t destination = address;
            if ((address >= 0x02000000) && address < 0x10000000) {
                destination += reinterpret_cast<uint32_t>(text_data.data());
                destination -= 0x02000000;
                destinations[psec->get_index()] = static_cast<uint8_t *>(text_data.data());

                if (destination + sectionSize > reinterpret_cast<uint32_t>(text_data.data()) + textSize) {
                    DEBUG_FUNCTION_LINE_ERR("Tried to overflow .text buffer. %08X > %08X", destination + sectionSize, reinterpret_cast<uint32_t>(text_data.data()) + text_data.size());
                    error = ModuleLinkErrors::MODULE_LINK_ERROR_OVERFLOW;
                    return std::nullopt;
                } else if (destination < reinterpret_cast<uint32_t>(text_data.data())) {
                    DEBUG_FUNCTION_LINE_ERR("Tried to underflow .text buffer. %08X < %08X", destination, reinterpret_cast<uint32_t>(text_data.data()));
                    error = ModuleLinkErrors::MODULE_LINK_ERROR_UNDERFLOW;
                    return std::nullopt;
                }
            } else if ((address >= 0x10000000) && address < 0xC0000000) {
                destination += reinterpret_cast<uint32_t>(data_data.data());
                destination -= 0x10000000;
                destinations[psec->get_index()] = static_cast<uint8_t *>(data_data.data());

                if (destination + sectionSize > reinterpret_cast<uint32_t>(data_data.data()) + data_data.size()) {
                    DEBUG_FUNCTION_LINE_ERR("Tried to overflow .data buffer. %08X > %08X", destination + sectionSize, reinterpret_cast<uint32_t>(data_data.data()) + data_data.size());
                    error = ModuleLinkErrors::MODULE_LINK_ERROR_OVERFLOW;
                    return std::nullopt;
                } else if (destination < reinterpret_cast<uint32_t>(data_data.data())) {
                    DEBUG_FUNCTION_LINE_ERR("Tried to underflow .data buffer. %08X < %08X", destination, reinterpret_cast<uint32_t>(text_data.data()));
                    error = ModuleLinkErrors::MODULE_LINK_ERROR_UNDERFLOW;
                    return std::nullopt;
                }
            } else if (address >= 0xC0000000) {
                DEBUG_FUNCTION_LINE_ERR("Loading section from 0xC0000000 is NOT supported");
                error = ModuleLinkErrors::MODULE_LINK_ERROR_UNSUPPORTED_SECTION;
                return std::nullopt;
            } else {
                DEBUG_FUNCTION_LINE_ERR("Unhandled case");
                error = ModuleLinkErrors::MODULE_LINK_ERROR_UNKNOWN;
                return std::nullopt;
            }

            const char *p = psec->get_data();

            uint32_t address_align = psec->get_addr_align();
            if ((destination & (address_align - 1)) != 0) {
                DEBUG_FUNCTION_LINE_WARN("Address not aligned: %08X %08X", destination, address_align);
                error = ModuleLinkErrors::MODULE_LINK_ERROR_ADDRESS_UNALIGNED;
                return std::nullopt;
            }

            if (psec->get_type() == SHT_NOBITS) {
                DEBUG_FUNCTION_LINE_VERBOSE("memset section %s %08X to 0 (%d bytes)", psec->get_name().c_str(), destination, sectionSize);
                memset((void *) destination, 0, sectionSize);
            } else if (psec->get_type() == SHT_PROGBITS) {
                DEBUG_FUNCTION_LINE_VERBOSE("Copy section %s %p -> %08X (%d bytes)", psec->get_name().c_str(), p, destination, sectionSize);
                memcpy((void *) destination, p, sectionSize);
            }
            moduleInfo.addSectionInfo(SectionInfo(psec->get_name(), destination, sectionSize));
            DEBUG_FUNCTION_LINE_VERBOSE("Saved %s section info. Location: %08X size: %08X", psec->get_name().c_str(), destination, sectionSize);

            totalSize += sectionSize;
        }
    }

    for (uint32_t i = 0; i < sec_num; ++i) {
        section *psec = reader.sections[i];
        if (psec && (psec->get_type() == SHT_PROGBITS || psec->get_type() == SHT_NOBITS) && (psec->get_flags() & SHF_ALLOC)) {
            DEBUG_FUNCTION_LINE_VERBOSE("Linking (%d)... %s at %p", i, psec->get_name().c_str(), destinations[psec->get_index()]);

            if (!linkSection(reader, psec->get_index(), reinterpret_cast<uint32_t>(destinations[psec->get_index()]), reinterpret_cast<uint32_t>(text_data.data()), reinterpret_cast<uint32_t>(data_data.data()), trampolineList)) {
                DEBUG_FUNCTION_LINE_ERR("linkSection failed");
                error = ModuleLinkErrors::MODULE_LINK_ERROR_LINKING_FAILED;
                return std::nullopt;
            }
        }
    }

    if (!addImportRelocationData(moduleInfo, reader, destinations)) {
        DEBUG_FUNCTION_LINE_ERR("addImportRelocationData failed");
        error = ModuleLinkErrors::MODULE_LINK_ERROR_PARSE_RELOCATION_DATA_FAILED;
        return std::nullopt;
    }

    auto secInfo = moduleInfo.getSectionInfo(".wums.exports");
    if (secInfo && secInfo.value().getSize() > 0) {
        size_t entries_count = secInfo.value().getSize() / sizeof(wums_entry_t);
        auto *entries        = reinterpret_cast<wums_entry_t *>(secInfo.value().getAddress());
        if (entries != nullptr) {
            for (size_t j = 0; j < entries_count; j++) {
                wums_entry_t *exp = &entries[j];
                DEBUG_FUNCTION_LINE("Saving export of type %d, name %s, target: %p", exp->type, exp->name, exp->address);
                moduleInfo.addExportData(ExportData(exp->type, exp->name, exp->address));
            }
        }
    }

    secInfo = moduleInfo.getSectionInfo(".wums.dependencies");
    if (secInfo && secInfo.value().getSize() > 0) {
        if (secInfo.value().getAddress() != 0) {
            const char *curEntry = reinterpret_cast<const char *>(secInfo.value().getAddress());
            size_t remainingSize = secInfo.value().getSize();

            while (remainingSize > 0) {
                if (*curEntry == '\0') {
                    curEntry++;
                    remainingSize--;
                    continue;
                }
                // Use strnlen to guarantee we never read past remainingSize
                size_t len = strnlen(curEntry, remainingSize);
                moduleInfo.addDependency(std::string(curEntry, len));

                curEntry += len;
                remainingSize -= len;

                // Advance past the null terminator if we aren't at the end
                if (remainingSize > 0) {
                    curEntry++;
                    remainingSize--;
                }
            }
        }
    }

    secInfo = moduleInfo.getSectionInfo(".wums.hooks");
    if (secInfo && secInfo.value().getSize() > 0) {
        size_t entries_count = secInfo.value().getSize() / sizeof(wums_hook_t);
        auto *hooks          = reinterpret_cast<wums_hook_t *>(secInfo.value().getAddress());
        if (hooks != nullptr) {
            for (size_t j = 0; j < entries_count; j++) {
                wums_hook_t *hook = &hooks[j];
                DEBUG_FUNCTION_LINE("Saving hook of type %08X, target: %p", hook->type, hook->target);
                moduleInfo.addHookData(HookData(const_cast<void *>(hook->target), hook->type));
            }
        }
    }

    // Get the symbol for functions.
    for (const auto &sec : reader.sections) {
        if (SHT_SYMTAB == sec->get_type()) {
            symbol_section_accessor symbols(reader, sec.get());
            auto sym_no = (uint32_t) symbols.get_symbols_num();
            if (sym_no > 0) {
                for (Elf_Half j = 0; j < sym_no; ++j) {
                    std::string name;
                    Elf64_Addr value    = 0;
                    Elf_Xword size      = 0;
                    unsigned char bind  = 0;
                    unsigned char type  = 0;
                    Elf_Half section    = 0;
                    unsigned char other = 0;
                    if (symbols.get_symbol(j, name, value, size, bind, type, section, other)) {
                        if (type == STT_FUNC) { // We only care about functions.
                            auto sectionVal  = reader.sections[section];
                            auto offsetVal   = value - sectionVal->get_address();
                            auto sectionInfo = moduleInfo.getSectionInfo(sectionVal->get_name());
                            if (!sectionInfo) {
                                continue;
                            }

                            auto finalAddress = offsetVal + sectionInfo->getAddress();
                            moduleInfo.addFunctionSymbolData(FunctionSymbolData(name, reinterpret_cast<void *>(finalAddress), static_cast<uint32_t>(size)));
                        }
                    }
                }
                break;
            }
        }
    }

    if (totalSize > textSize + dataSize) {
        DEBUG_FUNCTION_LINE_ERR("We didn't allocate enough memory!!");
        error = ModuleLinkErrors::MODULE_LINK_ERROR_OVERFLOW;
        return std::nullopt;
    }

    DEBUG_FUNCTION_LINE("Saved entrypoint as %08X", entrypoint);
    DEBUG_FUNCTION_LINE("Saved startAddress as %08X", (uint32_t) moduleMemoryPool.dataView().data());
    DEBUG_FUNCTION_LINE("Saved endAddress as %08X", (uint32_t) moduleMemoryPool.dataView().data() + moduleMemoryPool.dataView().size());

    moduleInfo.mEntrypoint       = reinterpret_cast<void *>(entrypoint);
    moduleInfo.mModuleMemoryPool = std::move(moduleMemoryPool);

    DEBUG_FUNCTION_LINE("Loaded module: %d kilobytes", totalSize / 1024);

    moduleInfo.flushCache();

    return moduleInfo;
}

bool ModuleLinkInformationFactory::addImportRelocationData(ModuleLinkInformation &moduleInfo, const elfio &reader, const std::span<uint8_t *> destinations) {
    uint32_t sec_num = reader.sections.size();

    std::vector<std::shared_ptr<ImportRPLInformation>> infoMap(sec_num);

    for (uint32_t i = 0; i < sec_num; ++i) {
        auto *psec = reader.sections[i];
        if (psec->get_type() == 0x80000002) {
            auto info = make_shared_nothrow<ImportRPLInformation>(psec->get_name());
            if (!info) {
                DEBUG_FUNCTION_LINE_ERR("Failed to allocate ImportRPLInformation");
                return false;
            }
            infoMap[i] = std::move(info);
        }
    }

    for (const auto &psec : reader.sections) {
        if (psec->get_type() == SHT_RELA || psec->get_type() == SHT_REL) {
            DEBUG_FUNCTION_LINE_VERBOSE("Found relocation section %s", psec->get_name().c_str());
            relocation_section_accessor rel(reader, psec.get());

            symbol_section_accessor symbols(reader, reader.sections[static_cast<Elf_Half>(psec->get_link())]);

            Elf_Word symbol = 0;
            Elf64_Addr offset;
            Elf_Word type;
            Elf_Sxword addend;
            std::string sym_name;
            Elf64_Addr sym_value;
            Elf_Xword size;
            unsigned char bind;
            unsigned char symbolType;
            Elf_Half sym_section_index;
            unsigned char other;

            for (uint32_t j = 0; j < static_cast<uint32_t>(rel.get_entries_num()); ++j) {
                if (!rel.get_entry(j, offset, symbol, type, addend)) {
                    DEBUG_FUNCTION_LINE_ERR("Failed to get relocation");
                    return false;
                }

                if (!symbols.get_symbol(symbol, sym_name, sym_value, size,
                                        bind, symbolType, sym_section_index, other)) {
                    DEBUG_FUNCTION_LINE_ERR("Failed to get symbol");
                    return false;
                }

                auto adjusted_sym_value = static_cast<uint32_t>(sym_value);
                if (adjusted_sym_value < 0xC0000000) {
                    continue;
                }

                uint32_t section_index = psec->get_info();

                if (sym_section_index >= infoMap.size() || !infoMap[sym_section_index]) {
                    DEBUG_FUNCTION_LINE_ERR("Relocation referencing unknown/unloaded section. sym_name %s", sym_name.c_str());
                    return false;
                }

                if (section_index >= destinations.size() || destinations[section_index] == nullptr) {
                    DEBUG_FUNCTION_LINE_ERR("Target section was not loaded for relocation");
                    return false;
                }

                // Safely adjust the offset based on which segment the relocation lives in
                auto adjusted_offset = static_cast<uint32_t>(offset);
                if (adjusted_offset >= 0x02000000 && adjusted_offset < 0x10000000) {
                    adjusted_offset -= 0x02000000; // .text segment
                } else if (adjusted_offset >= 0x10000000 && adjusted_offset < 0xC0000000) {
                    DEBUG_FUNCTION_LINE_WARN("adjust offset for .data relocation of module , this has not tested/seen yet");
                    adjusted_offset -= 0x10000000; // .data segment
                } else {
                    DEBUG_FUNCTION_LINE_ERR("Relocation offset %08X is out of expected bounds", adjusted_offset);
                    return false;
                }

                moduleInfo.addRelocationData(RelocationData(type,
                                                            adjusted_offset,
                                                            addend,
                                                            reinterpret_cast<void *>(destinations[section_index]),
                                                            sym_name,
                                                            infoMap[sym_section_index]));
            }
        }
    }
    return true;
}

} // namespace WUMSLoader::Modules