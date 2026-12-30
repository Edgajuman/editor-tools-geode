#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace picker::work {
constexpr bool lowMemory(std::uint64_t available,unsigned usedPercent) {
    return available < 384ULL*1024*1024 || usedPercent>=94;
}
struct Budget {
    float elapsed=0;
    float sluggish=0;
    bool foreground=false;
    void frame(float dt,bool active) {
        foreground=active;
        if (!active || !std::isfinite(dt) || dt<=0) return;
        elapsed+=std::min(.1f,dt);
        sluggish=std::clamp(sluggish+(dt>.05f?.16f:-std::min(.025f,dt)),0.f,1.f);
    }
    bool mayLoad() const {return foreground && elapsed>=.24f;}
    bool reduce() const {return sluggish>=.45f;}
};
}
