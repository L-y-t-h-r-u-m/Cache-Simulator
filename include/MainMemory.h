#pragma once
#include <cstdint>
#include <vector>

const uint32_t DEFAULT_MAIN_MEMORY_SIZE = 4 * 1024 * 1024; // 4MB

class MainMemory{
    public:
        explicit MainMemory(uint32_t sizeBytes = DEFAULT_MAIN_MEMORY_SIZE);

        void Read(uint32_t startAddress, uint32_t size, uint8_t* destination);
        void Write(uint32_t startAddress, uint32_t size, const uint8_t* source);
        void Print(uint32_t rows = 24, uint32_t cols = 12) const;

        uint32_t Size() const { return static_cast<uint32_t>(memory.size()); }
        uint64_t ReadCount() const { return reads; }
        uint64_t WriteCount() const { return writes; }

    private:
        void CheckRange(uint32_t startAddress, uint32_t size) const;
        std::vector<uint8_t> memory;
        uint64_t reads = 0;
        uint64_t writes = 0;
};
