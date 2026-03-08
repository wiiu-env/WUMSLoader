#pragma once

#include <wums/defines/relocation_defines.h>

#include <cstdint>
#include <span>

namespace WUMSLoader::Modules::ElfUtils {

static constexpr uint32_t R_PPC_NONE           = 0;
static constexpr uint32_t R_PPC_ADDR32         = 1;
static constexpr uint32_t R_PPC_ADDR16_LO      = 4;
static constexpr uint32_t R_PPC_ADDR16_HI      = 5;
static constexpr uint32_t R_PPC_ADDR16_HA      = 6;
static constexpr uint32_t R_PPC_REL24          = 10;
static constexpr uint32_t R_PPC_REL14          = 11;
static constexpr uint32_t R_PPC_DTPMOD32       = 68;
static constexpr uint32_t R_PPC_DTPREL32       = 78;
static constexpr uint32_t R_PPC_EMB_SDA21      = 109;
static constexpr uint32_t R_PPC_EMB_RELSDA     = 116;
static constexpr uint32_t R_PPC_DIAB_SDA21_LO  = 180;
static constexpr uint32_t R_PPC_DIAB_SDA21_HI  = 181;
static constexpr uint32_t R_PPC_DIAB_SDA21_HA  = 182;
static constexpr uint32_t R_PPC_DIAB_RELSDA_LO = 183;
static constexpr uint32_t R_PPC_DIAB_RELSDA_HI = 184;
static constexpr uint32_t R_PPC_DIAB_RELSDA_HA = 185;
static constexpr uint32_t R_PPC_GHS_REL16_HA   = 251;
static constexpr uint32_t R_PPC_GHS_REL16_HI   = 252;
static constexpr uint32_t R_PPC_GHS_REL16_LO   = 253;

// Masks for manipulating Power PC relocation targets
static constexpr uint32_t PPC_WORD32 = 0xFFFFFFFF;
static constexpr uint32_t PPC_WORD30 = 0xFFFFFFFC;
static constexpr uint32_t PPC_LOW24  = 0x03FFFFFC;
static constexpr uint32_t PPC_LOW14  = 0x0020FFFC;
static constexpr uint16_t PPC_HALF16 = 0xFFFF;

bool elfLinkOne(char type, size_t offset, int32_t addend, uint32_t destination, uint32_t symbol_addr, std::span<relocation_trampoline_entry_t> trampolineData, RelocationType reloc_type);

} // namespace WUMSLoader::Modules::ElfUtils