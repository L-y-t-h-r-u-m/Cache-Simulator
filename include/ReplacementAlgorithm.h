#pragma once
#include "CacheLine.h"

#include <cstdint>
#include <memory>
#include <vector>

enum class PolicyType{LRU, Random};

class ReplacementAlgorithm{
    public:
        virtual ~ReplacementAlgorithm() = default;

        virtual uint32_t GetVictim(const std::vector<CacheLine>& lines) = 0;
        virtual const char* Name() const = 0;

        static std::unique_ptr<ReplacementAlgorithm> Create(PolicyType type);
};
