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

#pragma once

#include <wums/hooks.h>

namespace WUMSLoader::Modules {
class HookData {

public:
    constexpr HookData(void *functionPointer, wums_hook_type_t type) {
        this->mFunctionPointer = functionPointer;
        this->mType            = type;
    }

    [[nodiscard]] constexpr void *getFunctionPointer() const {
        return mFunctionPointer;
    }

    [[nodiscard]] constexpr wums_hook_type_t getType() const {
        return mType;
    }

private:
    void *mFunctionPointer;
    wums_hook_type_t mType;
};
} // namespace WUMSLoader::Modules