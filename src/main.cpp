#include "MemorySystem.h"

#include <iostream>
#include <string>

namespace
{

    void PrintConfig(const std::string &title, const CacheConfig &c)
    {
        std::cout << title << ": " << c.cacheSize << "B cache, " << c.blockSize << "B blocks, "
                  << c.ways << "-way, " << c.numSets << " sets, "
                  << ReplacementAlgorithm::Create(c.policy)->Name() << "  |  address = "
                  << c.tagBits << " tag + " << c.indexBits << " index + " << c.offsetBits << " offset bits\n";
    }

    void VerboseWalkthrough()
    {
        std::cout << "=== 1. Walkthrough (every event printed) ===\n";
        CacheConfig config(256, 16, 2);
        PrintConfig("config", config);

        MemorySystem memory(config, 64 * 1024);
        memory.GetCache().SetVerbose(true);

        memory.Write(0x000, 0x11111111); // write miss
        memory.Read(0x000);              // hit
        memory.Read(0x004);              // hit (same block)
        memory.Read(0x080);              // miss
        memory.Read(0x100);              // miss, evicts 0x000 (dirty)
        memory.Flush();                  // nothing dirty
        memory.GetCache().Stats().Print(std::cout);
        std::cout << "  memory reads/writes: " << memory.GetMainMemory().ReadCount() << " / " << memory.GetMainMemory().WriteCount() << "\n\n";
    }

    CacheStats PingPong(const CacheConfig &config, int rounds)
    {
        MemorySystem memory(config, 64 * 1024);
        for (int i = 0; i < rounds; i++)
        {
            memory.Read(0x000);
            memory.Read(0x100);
        }
        return memory.GetCache().Stats();
    }

    CacheStats SequentialWalk(const CacheConfig &config)
    {
        MemorySystem memory(config, 64 * 1024);
        for (uint32_t address = 0; address < 1024; address += 4)
        {
            memory.Read(address);
        }
        return memory.GetCache().Stats();
    }

    void Report(const std::string &label, const CacheStats &s)
    {
        std::cout << "  " << label << "  hits=" << s.Hits() << " misses=" << s.Misses() << " evictions=" << s.evictions << " hit rate=" << std::fixed;
        std::cout.precision(2);
        std::cout << s.HitRate() * 100.0 << "%\n";
    }

    void AssociativityDemo()
    {
        std::cout << "=== 2. Conflict misses vs associativity (same 256B cache, 16B blocks) ===\n";
        std::cout << "  Two blocks that map to the same set, read alternately 1000 times.\n";
        Report("direct-mapped :", PingPong(CacheConfig(256, 16, 1), 1000));
        Report("2-way         :", PingPong(CacheConfig(256, 16, 2), 1000));
        Report("fully assoc.  :", PingPong(CacheConfig::FullyAssociative(256, 16), 1000));
        std::cout << '\n';
    }

    void BlockSizeDemo()
    {
        std::cout << "=== 3. Spatial locality vs block size (256B 2-way cache) ===\n";
        std::cout << "  One sequential pass over 1KB of 4-byte words.\n";
        Report("16B blocks :", SequentialWalk(CacheConfig(256, 16, 2)));
        Report("64B blocks :", SequentialWalk(CacheConfig(256, 64, 2)));
        std::cout << '\n';
    }

} 

int main()
{
    VerboseWalkthrough();
    AssociativityDemo();
    BlockSizeDemo();
    return 0;
}
