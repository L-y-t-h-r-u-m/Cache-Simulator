#pragma once
#include <cstdint>
#include <vector>

struct CacheLine{
    uint32_t tag = 0;
    bool valid = false;
    bool dirty = false;
    uint64_t lastUsed = 0;   // LRU timestamp
    std::vector<uint8_t> data;
};
