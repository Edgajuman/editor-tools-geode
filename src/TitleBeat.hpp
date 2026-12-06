#pragma once

#include <algorithm>
#include <cmath>

namespace picker::audio {
class TitleBeat {
    float fast=0.f,baseline=0.f,pulse=0.f,delay=0.f;
    static float approach(float a,float b,float dt,float speed) {
        return std::lerp(a,b,1.f-std::exp(-dt*speed));
    }
public:
    void reset() {fast=baseline=pulse=delay=0.f;}
    float advance(float peak,float dt) {
        if (!std::isfinite(peak) || !std::isfinite(dt) || dt<=0.f) return 1.f+pulse*.083f;
        dt=std::min(dt,.1f);
        peak=std::clamp(peak,0.f,1.f);
        auto level=std::sqrt(peak);
        fast=approach(fast,level,dt,level>fast?21.f:11.f);
        baseline=approach(baseline,level,dt,level>baseline?2.4f:4.6f);
        pulse*=std::exp(-dt*7.2f);
        delay-=dt;
        auto rise=fast-baseline;
        if (delay<=0.f && level>.075f && rise>std::max(.025f,baseline*.09f)) {
            pulse=std::max(pulse,std::clamp(rise*3.7f,.16f,1.f));
            delay=.12f;
        }
        return 1.f+pulse*.083f;
    }
};
}
