#include "MainMemory.h"

#include <cstring>
#include <iomanip>
#include <iostream>
#include <stdexcept>

MainMemory::MainMemory(uint32_t sizeBytes)
    : memory(sizeBytes, 0)
{
}

void MainMemory::CheckRange(uint32_t startAddress, uint32_t size) const
{
    // 64-bit to avoid overflow.
    if(static_cast<uint64_t>(startAddress) + size > memory.size()){
        throw std::out_of_range("Main memory access out of range");
    }
}

void MainMemory::Read(uint32_t startAddress, uint32_t size, uint8_t* destination)
{
    CheckRange(startAddress, size);
    std::memcpy(destination, &memory[startAddress], size);
    reads++;
}

void MainMemory::Write(uint32_t startAddress, uint32_t size, const uint8_t* source)
{
    CheckRange(startAddress, size);
    std::memcpy(&memory[startAddress], source, size);
    writes++;
}

void MainMemory::Print(uint32_t rows, uint32_t cols) const
{
    for(uint32_t row = 0; row < rows; row++){
        for(uint32_t col = 0; col < cols; col++){
            uint32_t index = row * cols + col;
            if(index >= memory.size()) break;
            std::cout << "0x" << std::hex << static_cast<unsigned>(memory[index]) << std::dec << '\t';
        }
        std::cout << '\n';
    }
    std::cout << '\n' << std::string(80, '-') << '\n';
}
