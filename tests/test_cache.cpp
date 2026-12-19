#include "Cache.h"
#include "MainMemory.h"

#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>

static int checks = 0;
static int failures = 0;

// Active in Release builds.
#define CHECK(cond)                                                              \
    do{                                                                          \
        ++checks;                                                                \
        if(!(cond)){                                                             \
            ++failures;                                                          \
            std::cerr << "  FAILED " << __FILE__ << ":" << __LINE__ << "  " #cond "\n"; \
        }                                                                        \
    }while(0)

#define CHECK_THROWS(expr, exceptionType)                                        \
    do{                                                                          \
        ++checks;                                                                \
        bool threw = false;                                                      \
        try{ expr; }catch(const exceptionType&){ threw = true; }                 \
        if(!threw){                                                              \
            ++failures;                                                          \
            std::cerr << "  FAILED " << __FILE__ << ":" << __LINE__ << "  expected " #exceptionType " from " #expr "\n"; \
        }                                                                        \
    }while(0)

struct Rig{
    MainMemory memory;
    Cache cache;
    explicit Rig(const CacheConfig& config) : memory(64 * 1024), cache(config, &memory) {}

    void Poke(uint32_t address, uint32_t value){ memory.Write(address, 4, reinterpret_cast<uint8_t*>(&value)); }
    uint32_t Peek(uint32_t address){ uint32_t v; memory.Read(address, 4, reinterpret_cast<uint8_t*>(&v)); return v; }
};

// 256B, 16B blocks, 2-way -> 8 sets (offset=4, index=3, tag=25).
void TestAddressDecoding()
{
    CacheConfig config(256, 16, 2);
    CHECK(config.numSets == 8);
    CHECK(config.offsetBits == 4);
    CHECK(config.indexBits == 3);
    CHECK(config.tagBits == 25);

    AddressParts parts(0x1234, config);
    CHECK(parts.byteOffset == 0x4);
    CHECK(parts.setIndex == 3);
    CHECK(parts.tag == 0x24);

    CacheConfig fully = CacheConfig::FullyAssociative(64, 16);
    CHECK(fully.numSets == 1);
    CHECK(fully.ways == 4);
    CHECK(fully.indexBits == 0);
    CHECK(AddressParts(0x1234, fully).setIndex == 0);
    CHECK(AddressParts(0x1234, fully).tag == (0x1234 >> 4));

    CacheConfig direct = CacheConfig::DirectMapped(256, 16);
    CHECK(direct.numSets == 16);
    CHECK(direct.ways == 1);
}

void TestInvalidConfigs()
{
    CHECK_THROWS(CacheConfig(300, 16, 1), std::invalid_argument);
    CHECK_THROWS(CacheConfig(256, 24, 1), std::invalid_argument);
    CHECK_THROWS(CacheConfig(256, 2, 1), std::invalid_argument);
    CHECK_THROWS(CacheConfig(256, 512, 1), std::invalid_argument);
    CHECK_THROWS(CacheConfig(256, 16, 3), std::invalid_argument);
    CHECK_THROWS(CacheConfig(256, 16, 32), std::invalid_argument);
    CHECK_THROWS(CacheConfig(256, 16, 0), std::invalid_argument);
}

void TestSpatialLocality()
{
    Rig rig(CacheConfig(256, 16, 2));
    rig.Poke(0x00, 0x0A);
    rig.Poke(0x04, 0x0B);
    rig.Poke(0x08, 0x0C);
    rig.Poke(0x0C, 0x0D);

    CHECK(rig.cache.Read(0x00) == 0x0A);
    CHECK(rig.cache.Read(0x04) == 0x0B);
    CHECK(rig.cache.Read(0x08) == 0x0C);
    CHECK(rig.cache.Read(0x0C) == 0x0D);

    const CacheStats& s = rig.cache.Stats();
    CHECK(s.readMisses == 1);
    CHECK(s.readHits == 3);
    CHECK(s.evictions == 0);
    CHECK(rig.memory.ReadCount() == 1);
}

// 0x000 and 0x100 both map to set 0.
void TestConflictMissesDirectMapped()
{
    Rig rig(CacheConfig::DirectMapped(256, 16));
    rig.cache.Read(0x000);
    rig.cache.Read(0x100);
    rig.cache.Read(0x000);
    rig.cache.Read(0x100);

    const CacheStats& s = rig.cache.Stats();
    CHECK(s.readMisses == 4);
    CHECK(s.readHits == 0);
    CHECK(s.evictions == 3);
}

void TestAssociativityRemovesConflict()
{
    Rig rig(CacheConfig(256, 16, 2));
    rig.cache.Read(0x000);
    rig.cache.Read(0x100);
    rig.cache.Read(0x000);
    rig.cache.Read(0x100);

    const CacheStats& s = rig.cache.Stats();
    CHECK(s.readMisses == 2);
    CHECK(s.readHits == 2);
    CHECK(s.evictions == 0);
    CHECK(s.HitRate() == 0.5);
}

// A, B, C all map to set 0.
void TestLRUOrder()
{
    Rig rig(CacheConfig(256, 16, 2));
    const uint32_t A = 0x000, B = 0x080, C = 0x100;

    rig.cache.Read(A);
    rig.cache.Read(B);
    rig.cache.Read(A);
    rig.cache.Read(C);   // evicts B
    CHECK(rig.cache.Stats().readHits == 1);
    CHECK(rig.cache.Stats().readMisses == 3);
    CHECK(rig.cache.Stats().evictions == 1);

    rig.cache.Read(A);
    CHECK(rig.cache.Stats().readHits == 2);

    rig.cache.Read(B);   // evicts C
    CHECK(rig.cache.Stats().readMisses == 4);
    CHECK(rig.cache.Stats().evictions == 2);

    rig.cache.Read(A);
    CHECK(rig.cache.Stats().readHits == 3);
    rig.cache.Read(C);
    CHECK(rig.cache.Stats().readMisses == 5);
}

void TestWriteBackOnDirtyEviction()
{
    Rig rig(CacheConfig::DirectMapped(256, 16));

    rig.cache.Write(0x000, 0xAABBCCDD);
    CHECK(rig.cache.Stats().writeMisses == 1);
    CHECK(rig.memory.WriteCount() == 0);
    CHECK(rig.Peek(0x000) == 0);

    rig.cache.Read(0x100);                // evicts dirty 0x000
    CHECK(rig.cache.Stats().evictions == 1);
    CHECK(rig.cache.Stats().writeBacks == 1);
    CHECK(rig.memory.WriteCount() == 1);
    CHECK(rig.Peek(0x000) == 0xAABBCCDD);

    CHECK(rig.cache.Read(0x000) == 0xAABBCCDD);
}

void TestCleanEvictionNoWriteBack()
{
    Rig rig(CacheConfig::DirectMapped(256, 16));
    rig.cache.Read(0x000);
    rig.cache.Read(0x100);

    CHECK(rig.cache.Stats().evictions == 1);
    CHECK(rig.cache.Stats().writeBacks == 0);
    CHECK(rig.memory.WriteCount() == 0);
}

void TestWriteAllocateAndWriteHit()
{
    Rig rig(CacheConfig(256, 16, 2));
    rig.cache.Write(0x40, 1);
    CHECK(rig.cache.Read(0x40) == 1);
    rig.cache.Write(0x40, 2);
    CHECK(rig.cache.Read(0x40) == 2);

    const CacheStats& s = rig.cache.Stats();
    CHECK(s.writeMisses == 1);
    CHECK(s.writeHits == 1);
    CHECK(s.readHits == 2);
    CHECK(s.readMisses == 0);
    CHECK(rig.memory.WriteCount() == 0);
}

void TestDataIntegrityThroughEviction()
{
    Rig rig(CacheConfig::DirectMapped(256, 16));
    rig.Poke(0x00, 100);
    rig.Poke(0x04, 200);
    rig.Poke(0x08, 300);

    rig.cache.Write(0x04, 999);
    rig.cache.Read(0x100);
    CHECK(rig.cache.Read(0x00) == 100);
    CHECK(rig.cache.Read(0x04) == 999);
    CHECK(rig.cache.Read(0x08) == 300);
}

void TestFlush()
{
    Rig rig(CacheConfig(256, 16, 2));
    rig.cache.Write(0x00, 7);
    rig.cache.Write(0x10, 8);
    CHECK(rig.memory.WriteCount() == 0);

    rig.cache.Flush();
    CHECK(rig.memory.WriteCount() == 2);
    CHECK(rig.Peek(0x00) == 7);
    CHECK(rig.Peek(0x10) == 8);
    CHECK(rig.cache.Stats().writeBacks == 2);

    rig.cache.Flush();                   // already clean
    CHECK(rig.memory.WriteCount() == 2 + 0);
    CHECK(rig.cache.Stats().writeBacks == 2);

    CHECK(rig.cache.Read(0x00) == 7);
    CHECK(rig.cache.Stats().readHits == 1);
}

void TestFullyAssociative()
{
    Rig rig(CacheConfig::FullyAssociative(64, 16));
    const uint32_t addrs[] = {0x000, 0x100, 0x200, 0x300};
    for(uint32_t a : addrs) rig.cache.Read(a);
    CHECK(rig.cache.Stats().readMisses == 4);
    CHECK(rig.cache.Stats().evictions == 0);

    for(uint32_t a : addrs) rig.cache.Read(a);
    CHECK(rig.cache.Stats().readHits == 4);

    rig.cache.Read(0x400);               // evicts 0x000
    CHECK(rig.cache.Stats().evictions == 1);
    rig.cache.Read(0x000);
    CHECK(rig.cache.Stats().readMisses == 6);
}

void TestRandomUsesEmptyWaysFirst()
{
    Rig rig(CacheConfig(256, 16, 2, PolicyType::Random));
    rig.cache.Read(0x000);
    rig.cache.Read(0x080);
    CHECK(rig.cache.Stats().evictions == 0);
    rig.cache.Read(0x000);
    rig.cache.Read(0x080);
    CHECK(rig.cache.Stats().readHits == 2);
    rig.cache.Read(0x100);
    CHECK(rig.cache.Stats().evictions == 1);
}

void TestBadAccesses()
{
    Rig rig(CacheConfig(256, 16, 2));
    CHECK_THROWS(rig.cache.Read(0xFFFFFFF0), std::out_of_range);
    CHECK_THROWS(rig.cache.Write(0x00010000, 1), std::out_of_range);
    CHECK_THROWS(rig.cache.Read(0x0E), std::invalid_argument);     // crosses block
    CHECK(rig.cache.Stats().Accesses() == 0);
}

int main()
{
    struct TestCase{ const char* name; void (*run)(); };
    const TestCase tests[] = {
        {"address decoding",                   TestAddressDecoding},
        {"invalid configurations rejected",    TestInvalidConfigs},
        {"spatial locality (one block)",       TestSpatialLocality},
        {"direct-mapped conflict misses",      TestConflictMissesDirectMapped},
        {"associativity removes conflicts",    TestAssociativityRemovesConflict},
        {"LRU eviction order",                 TestLRUOrder},
        {"write-back on dirty eviction",       TestWriteBackOnDirtyEviction},
        {"no write-back on clean eviction",    TestCleanEvictionNoWriteBack},
        {"write-allocate and write hits",      TestWriteAllocateAndWriteHit},
        {"data integrity through eviction",    TestDataIntegrityThroughEviction},
        {"flush",                              TestFlush},
        {"fully associative",                  TestFullyAssociative},
        {"random policy uses empty ways",      TestRandomUsesEmptyWaysFirst},
        {"bad accesses rejected",              TestBadAccesses},
    };

    int failedTests = 0;
    for(const TestCase& test : tests){
        int before = failures;
        test.run();
        bool ok = (failures == before);
        std::cout << (ok ? "[ PASS ] " : "[ FAIL ] ") << test.name << '\n';
        if(!ok) failedTests++;
    }

    std::cout << '\n' << checks << " checks, " << failures << " failed, "
              << failedTests << " failing test(s)\n";
    return failures == 0 ? 0 : 1;
}
