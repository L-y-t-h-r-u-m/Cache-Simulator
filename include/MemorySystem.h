#pragma once

#include "Cache.h"
#include "MainMemory.h"

class MemorySystem{
    public:
        explicit MemorySystem(const CacheConfig& config, uint32_t memorySize = DEFAULT_MAIN_MEMORY_SIZE);

        uint32_t Read(uint32_t address);
        void Write(uint32_t address, uint32_t data);
        void Flush();
        void PrintMainMemory();

        Cache& GetCache() { return cache; }
        MainMemory& GetMainMemory() { return mainMemory; }

    private:
        MainMemory mainMemory; 
        Cache cache;
};
