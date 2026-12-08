#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>
#include <span>

namespace picker::audio {
inline constexpr unsigned window=2048;
inline constexpr std::array<float,9> cutoffs{25,90,180,350,700,1400,2800,5600,18000};
struct Slice {
    float low=0,high=0;
    std::array<float,8> bands{};
};
inline Slice analyze(std::span<float const> samples,float rate) {
    Slice out;
    if (samples.empty() || !(rate>=8000 && rate<=384000)) return out;
    std::array<std::complex<float>,window> f{};
    for (unsigned i=0,j=0;i<window;++i) {
        auto sample=i<samples.size() && std::isfinite(samples[i])?std::clamp(samples[i],-1.f,1.f):0.f;
        out.low=std::min(out.low,sample);out.high=std::max(out.high,sample);
        auto taper=.5f-.5f*std::cos(2.f*std::numbers::pi_v<float>*i/(window-1));
        f[j]=sample*taper;
        unsigned bit=window/2;
        while (bit && (j&bit)) {j^=bit;bit>>=1;}
        j^=bit;
    }
    for (unsigned size=2;size<=window;size*=2) {
        auto rotation=std::polar(1.f,-2.f*std::numbers::pi_v<float>/size);
        for (unsigned start=0;start<window;start+=size) {
            auto factor=std::complex<float>(1,0);
            for (unsigned i=0;i<size/2;++i) {
                auto a=f[start+i],b=f[start+i+size/2]*factor;
                f[start+i]=a+b;f[start+i+size/2]=a-b;factor*=rotation;
            }
        }
    }
    unsigned band=0;
    for (unsigned i=1;i<window/2;++i) {
        auto hz=rate*i/window;
        while (band<out.bands.size() && hz>=cutoffs[band+1]) ++band;
        if (band>=out.bands.size()) break;
        if (hz<cutoffs.front()) continue;
        auto amplitude=std::abs(f[i])*4.f/window;
        if (amplitude>.001f)
            out.bands[band]=std::max(out.bands[band],std::clamp((20.f*std::log10(amplitude)+54.f)/54.f,0.f,1.f));
    }
    return out;
}
}
