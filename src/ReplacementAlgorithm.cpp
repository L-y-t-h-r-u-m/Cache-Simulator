#include "ReplacementAlgorithm.h"

#include <random>

namespace {

int FindInvalidWay(const std::vector<CacheLine>& lines)
{
    for(size_t way = 0; way < lines.size(); way++){
        if(!lines[way].valid){
            return static_cast<int>(way);
        }
    }
    return -1;
}

class LRUReplacement : public ReplacementAlgorithm{
    public:
        uint32_t GetVictim(const std::vector<CacheLine>& lines) override
        {
            int invalid = FindInvalidWay(lines);
            if(invalid >= 0) return static_cast<uint32_t>(invalid);

            uint32_t victim = 0;
            for(uint32_t way = 1; way < lines.size(); way++){
                if(lines[way].lastUsed < lines[victim].lastUsed){
                    victim = way;
                }
            }
            return victim;
        }
        const char* Name() const override { return "LRU"; }
};

class RandomReplacement : public ReplacementAlgorithm{
    public:
        uint32_t GetVictim(const std::vector<CacheLine>& lines) override
        {
            int invalid = FindInvalidWay(lines);
            if(invalid >= 0) return static_cast<uint32_t>(invalid);

            std::uniform_int_distribution<uint32_t> pick(0, static_cast<uint32_t>(lines.size()) - 1);
            return pick(rng);
        }
        const char* Name() const override { return "Random"; }

    private:
        std::mt19937 rng{12345};
};

} 

std::unique_ptr<ReplacementAlgorithm> ReplacementAlgorithm::Create(PolicyType type)
{
    switch(type){
        case PolicyType::Random: return std::make_unique<RandomReplacement>();
        case PolicyType::LRU:
        default:                 return std::make_unique<LRUReplacement>();
    }
}
