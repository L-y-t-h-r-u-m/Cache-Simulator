#include "Cache.h"

#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

using std::invalid_argument;

namespace{
bool IsPowerOfTwo(uint32_t x) {return x!=0 && (x&(x-1))== 0;}

uint32_t Log2(uint32_t x){
  uint32_t bits = 0;
  while(x>1){
    x>>=1;
    bits++;
  }
  return bits;
}

std::string Hex(uint32_t value){
  std::ostringstream out;
  out << "0x" << std::hex << value;
  return out.str();
}
} 

CacheConfig::CacheConfig(uint32_t cacheSizeBytes, uint32_t blockSizeBytes, uint32_t numWays, PolicyType replacement)
    :cacheSize(cacheSizeBytes), blockSize(blockSizeBytes), ways(numWays), policy(replacement), numSets(0), offsetBits(0), indexBits(0), tagBits(0){
  if(!IsPowerOfTwo(cacheSize))
    throw invalid_argument("Cache size must be a power of two");
  if(cacheSize > (1u<<30))
    throw invalid_argument("Cache size must be at most 1GB");
  if(!IsPowerOfTwo(blockSize) || blockSize < sizeof(uint32_t))
    throw invalid_argument("Block size must be a power of two and at least 4 bytes");
  if(blockSize > cacheSize)
    throw invalid_argument("Block size cannot exceed cache size");
  if(!IsPowerOfTwo(ways))
    throw invalid_argument("Number of ways must be a power of two");

  uint32_t numBlocks = cacheSize/blockSize;
  if(ways>numBlocks)
    throw invalid_argument("Too many ways for this cache size and block size");

  numSets = numBlocks/ways;
  offsetBits = Log2(blockSize);
  indexBits = Log2(numSets); // 0 when fully associative
  tagBits = MEMORY_ADDRESS_SIZE - offsetBits - indexBits;
}

CacheConfig CacheConfig::DirectMapped(uint32_t cacheSizeBytes, uint32_t blockSizeBytes, PolicyType replacement){
  return CacheConfig(cacheSizeBytes, blockSizeBytes, 1, replacement);
}

CacheConfig CacheConfig::FullyAssociative(uint32_t cacheSizeBytes, uint32_t blockSizeBytes, PolicyType replacement){
  if (blockSizeBytes==0)
    throw invalid_argument("Block size must be a power of two and at least 4 bytes");
  return CacheConfig(cacheSizeBytes, blockSizeBytes, cacheSizeBytes/blockSizeBytes, replacement);
}

AddressParts::AddressParts(uint32_t address, const CacheConfig &config){
  byteOffset = address & (config.blockSize - 1);
  setIndex = (address >> config.offsetBits) & (config.numSets - 1);
  tag = address >> (config.offsetBits + config.indexBits);
}

double CacheStats::HitRate() const{
  uint64_t total = Accesses();
  return total == 0?0.0: static_cast<double>(Hits()) / static_cast<double>(total);
}

void CacheStats::Print(std::ostream &out) const{
  out << "  accesses   : " << Accesses() << " (" << reads << " reads, " << writes << " writes)\n"
      << "  hits       : " << Hits() << " (" << readHits << " read, " << writeHits << " write)\n"
      << "  misses     : " << Misses() << " (" << readMisses << " read, " << writeMisses << " write)\n"
      << "  hit rate   : " << std::fixed << std::setprecision(2) << HitRate() * 100.0 << "%\n"
      << "  evictions  : " << evictions << '\n'
      << "  write-backs: " << writeBacks << '\n';
}

CacheSet::CacheSet(uint32_t ways, uint32_t blockSize): lines(ways){
  for(CacheLine &line : lines){
    line.data.assign(blockSize, 0);
  }
}

CacheLine *CacheSet::Find(uint32_t tag){
  for(CacheLine &line : lines){
    if (line.valid && line.tag==tag){
      return &line;
    }
  }
  return nullptr;
}

CacheLine &CacheSet::Victim(ReplacementAlgorithm &policy){
  return lines[policy.GetVictim(lines)];
}

Cache::Cache(const CacheConfig &cacheConfig, MainMemory *memory): config(cacheConfig), replacement(ReplacementAlgorithm::Create(cacheConfig.policy)), mainMemory(memory){
  if (mainMemory == nullptr)
    throw invalid_argument("Cache needs a main memory to sit in front of");

  sets.reserve(config.numSets);
  for (uint32_t i = 0; i < config.numSets; i++){
    sets.emplace_back(config.ways, config.blockSize);
  }
}

uint32_t Cache::BlockAddress(uint32_t tag, uint32_t setIndex) const{
  return (tag << (config.offsetBits + config.indexBits)) |
         (setIndex << config.offsetBits);
}

void Cache::Log(const std::string &message) const{
  if(verbose){
    std::cout << message << '\n';
  }
}

void Cache::CheckAccess(uint32_t address, const AddressParts &parts) const {
  if (parts.byteOffset + sizeof(uint32_t) > config.blockSize) {
    throw invalid_argument("Access crosses a cache block boundary");
  }
  uint32_t blockStart = address & ~(config.blockSize - 1);
  if (static_cast<uint64_t>(blockStart) + config.blockSize >
      mainMemory->Size()) {
    throw std::out_of_range("Address is outside main memory");
  }
}

CacheLine &Cache::Fill(uint32_t address, const AddressParts &parts) {
  CacheLine &victim = sets[parts.setIndex].Victim(*replacement);

  if (victim.valid){
    stats.evictions++;
    if(victim.dirty){
      uint32_t victimAddress = BlockAddress(victim.tag, parts.setIndex);
      mainMemory->Write(victimAddress, config.blockSize, victim.data.data());
      stats.writeBacks++;
      Log("  evict dirty block " + Hex(victimAddress) + " -> written back to memory");
    } 
    else{
      Log("  evict clean block " + Hex(BlockAddress(victim.tag, parts.setIndex)));
    }
  }

  uint32_t blockStart = address & ~(config.blockSize - 1);
  mainMemory->Read(blockStart, config.blockSize, victim.data.data());
  victim.tag = parts.tag;
  victim.valid = true;
  victim.dirty = false;
  Log("  fetched block " + Hex(blockStart) + " from memory");
  return victim;
}

uint32_t Cache::Read(uint32_t address) {
  AddressParts parts(address, config);
  CheckAccess(address, parts);
  stats.reads++;

  CacheLine *line = sets[parts.setIndex].Find(parts.tag);
  if (line) {
    stats.readHits++;
    Log("READ  " + Hex(address) + "  HIT  (set " + std::to_string(parts.setIndex) + ", tag " + Hex(parts.tag) + ")");
  } else {
    stats.readMisses++;
    Log("READ  " + Hex(address) + "  MISS (set " + std::to_string(parts.setIndex) + ", tag " + Hex(parts.tag) + ")");
    line = &Fill(address, parts);
  }
  line->lastUsed = ++tick;

  uint32_t value;
  std::memcpy(&value, &line->data[parts.byteOffset], sizeof(value));
  return value;
}

void Cache::Write(uint32_t address, uint32_t data) {
  AddressParts parts(address, config);
  CheckAccess(address, parts);
  stats.writes++;

  CacheLine *line = sets[parts.setIndex].Find(parts.tag);
  if (line) {
    stats.writeHits++;
    Log("WRITE " + Hex(address) + "  HIT  (set " + std::to_string(parts.setIndex) + ", tag " + Hex(parts.tag) + ")");
  } else {
    stats.writeMisses++;
    Log("WRITE " + Hex(address) + "  MISS (set " + std::to_string(parts.setIndex) + ", tag " + Hex(parts.tag) + ")");
    line = &Fill(address, parts);
  }
  
  line->lastUsed = ++tick;
  std::memcpy(&line->data[parts.byteOffset], &data, sizeof(data));
  line->dirty = true;
}

void Cache::Flush() {
  for (uint32_t setIndex = 0; setIndex < sets.size(); setIndex++) {
    for (CacheLine &line : sets[setIndex].Lines()) {
      if (line.valid && line.dirty) {
        uint32_t address = BlockAddress(line.tag, setIndex);
        mainMemory->Write(address, config.blockSize, line.data.data());
        line.dirty = false;
        stats.writeBacks++;
        Log("  flush: block " + Hex(address) + " written back to memory");
      }
    }
  }
}
