#pragma once
#include <cstdint>
#include <span>
#include <string_view>


constexpr std::uint32_t MEMORY_REGION_START = 0x00800000;
constexpr std::uint32_t MEMORY_REGION_SIZE  = 0x00800000;

// Maximum size of the wumsloader, needs to match the one defined in link.ld
constexpr std::uint32_t MEMORY_REGION_RELOCATOR_SIZE = 0x67000;
// Length of the EnvironmentPath.
constexpr std::uint32_t MEMORY_REGION_USABLE_MEM_REGION_END_LENGTH = sizeof(std::uint32_t); // 0x04

constexpr std::uint32_t MEMORY_REGION_ENVIRONMENT_PATH_LENGTH = 0x100;
constexpr std::uint32_t MEMORY_REGION_ENVIRONMENT_STRING_ADRR = MEMORY_REGION_START + MEMORY_REGION_RELOCATOR_SIZE;

constexpr std::uint32_t MEMORY_REGION_USABLE_MEM_REGION_END_VALUE_PTR = MEMORY_REGION_ENVIRONMENT_STRING_ADRR + MEMORY_REGION_ENVIRONMENT_PATH_LENGTH;
#define MEMORY_REGION_USABLE_MEM_REGION_END_VALUE (*MEMORY_REGION_USABLE_MEM_REGION_END_VALUE_PTR)

// Technically we overwrite the CustomRPXLoader that is still loaded at 0x00800000...
// We can get away with it because the EnvironmentLoader exits instead of returning to the CustomRPXLoader.
constexpr std::uint32_t MEMORY_REGION_USABLE_HEAP_START = MEMORY_REGION_USABLE_MEM_REGION_END_VALUE_PTR + MEMORY_REGION_USABLE_MEM_REGION_END_LENGTH;

constexpr std::uint32_t WUMS_LOADER_SETUP_MAGIC_WORD = 0x13371337;

inline std::span<uint8_t> getMemoryForHeap() {
    return std::span(reinterpret_cast<uint8_t *>(MEMORY_REGION_USABLE_HEAP_START), (*reinterpret_cast<uint32_t *>(MEMORY_REGION_USABLE_MEM_REGION_END_VALUE_PTR)) - MEMORY_REGION_USABLE_HEAP_START);
}

inline std::span<char> getEnvironmentStringBuffer() {
    return std::span(
            reinterpret_cast<char *>(MEMORY_REGION_ENVIRONMENT_STRING_ADRR),
            MEMORY_REGION_ENVIRONMENT_PATH_LENGTH);
}
