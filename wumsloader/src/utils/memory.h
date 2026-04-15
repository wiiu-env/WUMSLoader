#pragma once

extern uint32_t MEMAlloc;
extern uint32_t MEMAllocEx;
extern uint32_t MEMFree;

void Memory_CheckHeaps();
void *MemoryAlloc(uint32_t size);
void MemoryFree(void *ptr);