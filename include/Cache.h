#pragma once

#include "CacheLine.h"
#include "MainMemory.h"
#include "ReplacementAlgorithm.h"

#include <cstdint>
#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

const uint8_t MEMORY_ADDRESS_SIZE = 32;

// Cache geometry (all sizes must be power of two)
struct CacheConfig{
    CacheConfig(uint32_t cacheSizeBytes, uint32_t blockSizeBytes, uint32_t numWays,
                PolicyType replacement = PolicyType::LRU);

    static CacheConfig DirectMapped(uint32_t cacheSizeBytes, uint32_t blockSizeBytes, PolicyType replacement = PolicyType::LRU);
    static CacheConfig FullyAssociative(uint32_t cacheSizeBytes, uint32_t blockSizeBytes, PolicyType replacement = PolicyType::LRU);

    uint32_t cacheSize;
    uint32_t blockSize;
    uint32_t ways;
    PolicyType policy;

    uint32_t numSets;
    uint32_t offsetBits;
    uint32_t indexBits;
    uint32_t tagBits;
};

struct AddressParts{
    uint32_t tag;
    uint32_t setIndex;
    uint32_t byteOffset;
    AddressParts(uint32_t address, const CacheConfig& config);
};

struct CacheStats{
    uint64_t reads = 0;
    uint64_t writes = 0;
    uint64_t readHits = 0;
    uint64_t readMisses = 0;
    uint64_t writeHits = 0;
    uint64_t writeMisses = 0;
    uint64_t evictions = 0;
    uint64_t writeBacks = 0;  // eviction + flush

    uint64_t Accesses() const { return reads + writes; }
    uint64_t Hits() const { return readHits + writeHits; }
    uint64_t Misses() const { return readMisses + writeMisses; }
    double HitRate() const;

    void Print(std::ostream& out) const;
};

class CacheSet{
    public:
        CacheSet(uint32_t ways, uint32_t blockSize);

        CacheLine* Find(uint32_t tag);
        CacheLine& Victim(ReplacementAlgorithm& policy);

        std::vector<CacheLine>& Lines() { return lines; }

    private:
        std::vector<CacheLine> lines;
};

// write-back, write-allocate cache (32-bit word accesses)
class Cache{
    public:
        Cache(const CacheConfig& cacheConfig, MainMemory* memory);

        uint32_t Read(uint32_t address);
        void Write(uint32_t address, uint32_t data);

        // write back all dirty lines.
        void Flush();

        const CacheConfig& Config() const { return config; }
        const CacheStats& Stats() const { return stats; }
        void ResetStats() { stats = CacheStats(); }
        void SetVerbose(bool enable) { verbose = enable; }

    private:
        void CheckAccess(uint32_t address, const AddressParts& parts) const;
        CacheLine& Fill(uint32_t address, const AddressParts& parts);
        uint32_t BlockAddress(uint32_t tag, uint32_t setIndex) const;
        void Log(const std::string& message) const;

        CacheConfig config;
        std::vector<CacheSet> sets;
        std::unique_ptr<ReplacementAlgorithm> replacement;
        MainMemory* mainMemory;
        CacheStats stats;
        uint64_t tick = 0;     // LRU clock
        bool verbose = false;
};
