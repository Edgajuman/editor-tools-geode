#pragma once

#include <algorithm>
#include <span>
#include <vector>

namespace picker::props::media {
struct FrameSample {
    unsigned index;
    unsigned endMs;
};

inline std::vector<FrameSample> sampleFrames(std::span<unsigned const> delays,unsigned limit) {
    auto count=static_cast<unsigned>(delays.size());
    if (!count) return {};
    auto samples=limit?std::min(count,limit):count;
    std::vector<FrameSample> result;
    result.reserve(samples);
    unsigned elapsed=0;
    for (unsigned i=0,next=0;i<count;++i) {
        if (next<samples && i==next*(count-1)/std::max(1u,samples-1)) {
            if (!result.empty()) result.back().endMs=elapsed;
            result.push_back({i,0});
            ++next;
        }
        elapsed+=delays[i];
    }
    result.back().endMs=elapsed;
    return result;
}
}
