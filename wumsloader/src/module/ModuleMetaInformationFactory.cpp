/****************************************************************************
 * Copyright (C) 2018-2020 Maschell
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

#include "ModuleMetaInformationFactory.h"

#include "ModuleMetaInformation.h"
#include "elfio/elfio.hpp"
#include "utils/logger.h"
#include "utils/wiiu_zlib.hpp"

#include <coreinit/memdefaultheap.h>
#include <optional>

namespace WUMSLoader::Modules {

std::optional<ModuleMetaInformation> ModuleMetaInformationFactory::loadModuleMetaInfo(const std::span<const uint8_t> buffer, ModuleParseErrors &error) {
    if (buffer.empty()) {
        error = MODULE_PARSE_ERROR_BUFFER_EMPTY;
        DEBUG_FUNCTION_LINE_ERR("Buffer is empty");
        return {};
    }
    ELFIO::elfio reader(new wiiu_zlib);

    if (!reader.load(reinterpret_cast<const char *>(buffer.data()), buffer.size())) {
        error = MODULE_PARSE_ERROR_ELFIO_PARSE_FAILED;
        DEBUG_FUNCTION_LINE_ERR("Can't find or process ELF file");
        return {};
    }

    size_t moduleSize = 0;
    ModuleMetaInformation moduleInfo;
    const uint32_t sec_num = reader.sections.size();

    bool checkedVersion = false;
    bool hasMetaSection = false;

    for (uint32_t i = 0; i < sec_num; ++i) {
        ELFIO::section *psec = reader.sections[i];

        // Calculate total size:
        if ((psec->get_type() == ELFIO::SHT_PROGBITS || psec->get_type() == ELFIO::SHT_NOBITS) && (psec->get_flags() & ELFIO::SHF_ALLOC)) {
            uint32_t sectionSize = psec->get_size();
            const auto address   = static_cast<uint32_t>(psec->get_address());
            if (address >= 0x02000000 && address < 0xC0000000) {
                moduleSize += sectionSize;
            }
        }

        if (psec->get_name() == ".wums.meta") {
            hasMetaSection       = true;
            const char *curEntry = psec->get_data();
            size_t remainingSize = psec->get_size();

            while (remainingSize > 0) {
                if (*curEntry == '\0') {
                    curEntry++;
                    remainingSize--;
                    continue;
                }

                const size_t entryLen = strnlen(curEntry, remainingSize);
                std::string_view entryView(curEntry, entryLen);
                auto splitPos = entryView.find('=');

                if (splitPos != std::string_view::npos) {
                    std::string_view key   = entryView.substr(0, splitPos);
                    std::string_view value = entryView.substr(splitPos + 1);

                    if (key == "export_name") {
                        moduleInfo.setExportName(std::string(value));
                    } else if (key == "skipInitFini") {
                        const bool flag = (value == "true");
                        DEBUG_FUNCTION_LINE("skipInitFini = %s", flag ? "true" : "false");
                        moduleInfo.setSkipInitFini(flag);
                    } else if (key == "initBeforeRelocationDoneHook") {
                        const bool flag = (value == "true");
                        DEBUG_FUNCTION_LINE("initBeforeRelocationDoneHook = %s", flag ? "true" : "false");
                        moduleInfo.setInitBeforeRelocationDoneHook(flag);
                    } else if (key == "wums" || key == "wum") {
                        checkedVersion = true;
                        if (value == "0.3.1") {
                            moduleInfo.setWUMSVersion(0, 3, 1);
                        } else if (value == "0.3.2") {
                            moduleInfo.setWUMSVersion(0, 3, 2);
                        } else if (value == "0.3.3") {
                            moduleInfo.setWUMSVersion(0, 3, 3);
                        } else if (value == "0.3.4") {
                            moduleInfo.setWUMSVersion(0, 3, 4);
                        } else if (value == "0.3.5") {
                            moduleInfo.setWUMSVersion(0, 3, 5);
                        } else if (value == "0.3.6") {
                            moduleInfo.setWUMSVersion(0, 3, 6);
                        } else {
                            error = MODULE_PARSE_ERROR_INCOMPATIBLE_VERSION;
                            DEBUG_FUNCTION_LINE_WARN("Ignoring module - Unsupported WUMS version: %.*s.", static_cast<int>(value.length()), value.data());
                            return {};
                        }
                    }
                }

                curEntry += entryLen;
                remainingSize -= entryLen;

                if (remainingSize > 0) {
                    curEntry++;
                    remainingSize--;
                }
            }
        } else if (psec->get_name() == ".wums.dependencies") {
            const char *curEntry = psec->get_data();
            size_t remainingSize = psec->get_size();

            if (curEntry != nullptr && remainingSize > 0) {
                while (remainingSize > 0) {
                    if (*curEntry == '\0') {
                        curEntry++;
                        remainingSize--;
                        continue;
                    }
                    size_t len = strnlen(curEntry, remainingSize);
                    moduleInfo.addDependency(std::string(curEntry, len));

                    curEntry += len;
                    remainingSize -= len;

                    if (remainingSize > 0) {
                        curEntry++;
                        remainingSize--;
                    }
                }
            }
        }
    }

    if (!hasMetaSection) {
        DEBUG_FUNCTION_LINE_ERR("File has no \".wums.meta\" section");
        error = MODULE_PARSE_ERROR_NO_MODULE;
        return {};
    }

    if (!checkedVersion) {
        DEBUG_FUNCTION_LINE_ERR("File has no version information in \".wums.meta\" section");
        error = MODULE_PARSE_ERROR_INCOMPATIBLE_VERSION;
        return {};
    }

    moduleInfo.setSize(moduleSize);
    error = MODULE_PARSE_ERROR_NONE;

    return moduleInfo;
}

} // namespace WUMSLoader::Modules