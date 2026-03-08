/****************************************************************************
 * Copyright (C) 2019-2026 Maschell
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
#include <string_view>

#include <cstdint>

namespace WUMSLoader::Modules {

class ModuleMetaInformation;

enum ModuleParseErrors {
    MODULE_PARSE_ERROR_NONE,
    MODULE_PARSE_ERROR_UNKNOWN,
    MODULE_PARSE_ERROR_NO_MODULE,
    MODULE_PARSE_ERROR_INCOMPATIBLE_VERSION,
    MODULE_PARSE_ERROR_BUFFER_EMPTY,
    MODULE_PARSE_ERROR_ELFIO_PARSE_FAILED,
    MODULE_PARSE_ERROR_IO_ERROR,
};

class ModuleMetaInformationFactory {
public:
    static std::optional<ModuleMetaInformation> loadModuleMetaInfo(std::span<const uint8_t> buffer, ModuleParseErrors &error);
};
} // namespace WUMSLoader::Modules