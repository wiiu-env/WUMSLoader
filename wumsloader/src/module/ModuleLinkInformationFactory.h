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

#pragma once

#include <optional>
#include <span>
#include <string>

namespace ELFIO {
class elfio;
}
namespace WUMSLoader::Modules {
class ModuleMetaInformation;
struct ModuleAllocator;
class ModuleLinkInformation;
class ModuleContainer;

enum class ModuleLinkErrors {
    MODULE_LINK_ERROR_NONE,
    MODULE_LINK_ERROR_UNKNOWN,
    MODULE_LINK_ERROR_ELFIO_PARSE_FAILED,
    MODULE_LINK_ERROR_IO_ERROR,
    MODULE_LINK_ERROR_MALLOC_FAILED,
    MODULE_LINK_ERROR_OVERFLOW,
    MODULE_LINK_ERROR_UNDERFLOW,
    MODULE_LINK_ERROR_UNSUPPORTED_SECTION,
    MODULE_LINK_ERROR_ADDRESS_UNALIGNED,
    MODULE_LINK_ERROR_LINKING_FAILED,
    MODULE_LINK_ERROR_PARSE_RELOCATION_DATA_FAILED,
};

constexpr std::string_view ModuleLinkErrorsToString(const ModuleLinkErrors state) {
    switch (state) {
        case ModuleLinkErrors::MODULE_LINK_ERROR_NONE:
            return "MODULE_LINK_ERROR_NONE";
        case ModuleLinkErrors::MODULE_LINK_ERROR_UNKNOWN:
            return "MODULE_LINK_ERROR_UNKNOWN";
        case ModuleLinkErrors::MODULE_LINK_ERROR_ELFIO_PARSE_FAILED:
            return "MODULE_LINK_ERROR_ELFIO_PARSE_FAILED";
        case ModuleLinkErrors::MODULE_LINK_ERROR_IO_ERROR:
            return "MODULE_LINK_ERROR_IO_ERROR";
        case ModuleLinkErrors::MODULE_LINK_ERROR_MALLOC_FAILED:
            return "MODULE_LINK_ERROR_MALLOC_FAILED";
        case ModuleLinkErrors::MODULE_LINK_ERROR_OVERFLOW:
            return "MODULE_LINK_ERROR_OVERFLOW";
        case ModuleLinkErrors::MODULE_LINK_ERROR_UNDERFLOW:
            return "MODULE_LINK_ERROR_UNDERFLOW";
        case ModuleLinkErrors::MODULE_LINK_ERROR_UNSUPPORTED_SECTION:
            return "MODULE_LINK_ERROR_UNSUPPORTED_SECTION";
        case ModuleLinkErrors::MODULE_LINK_ERROR_ADDRESS_UNALIGNED:
            return "MODULE_LINK_ERROR_ADDRESS_UNALIGNED";
        case ModuleLinkErrors::MODULE_LINK_ERROR_LINKING_FAILED:
            return "MODULE_LINK_ERROR_LINKING_FAILED";
        case ModuleLinkErrors::MODULE_LINK_ERROR_PARSE_RELOCATION_DATA_FAILED:
            return "MODULE_LINK_ERROR_PARSE_RELOCATION_DATA_FAILED";
    }
    return "MODULE_LINK_ERROR_UNKNOWN";
}

class ModuleLinkInformationFactory {
public:
    static std::optional<ModuleLinkInformation> loadAndLink(std::span<uint8_t> buffer, const ModuleAllocator &moduleAllocator, ModuleLinkErrors &error);

private:
    static bool addImportRelocationData(ModuleLinkInformation &moduleInfo, const ELFIO::elfio &reader, std::span<uint8_t *> destinations);
};

} // namespace WUMSLoader::Modules