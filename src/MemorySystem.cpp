#include "MemorySystem.h"

MemorySystem::MemorySystem(const CacheConfig& config, uint32_t memorySize)
    : mainMemory(memorySize), cache(config, &mainMemory)
{
}

uint32_t MemorySystem::Read(uint32_t address)
{
    return cache.Read(address);
}

void MemorySystem::Write(uint32_t address, uint32_t data)
{
    cache.Write(address, data);
}

void MemorySystem::Flush()
{
    cache.Flush();
}

void MemorySystem::PrintMainMemory()
{
    mainMemory.Print();
}
