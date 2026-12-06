#pragma once

#include <algorithm>
#include <cmath>
#include <optional>

namespace picker::timeline {
class PreviewClock {
    std::optional<double> anchor;
    double previous=0.;
public:
    void reset() {anchor.reset();previous=0.;}
    float tick(float dt,double elapsed,std::optional<double> sample) {
        if (!std::isfinite(dt) || dt<=0.f) return 0.f;
        if (!sample || !std::isfinite(*sample) || !std::isfinite(elapsed)) {reset();return dt;}
        if (!anchor || *sample+.10<previous || *sample-previous>std::max(.55,dt*5.)) anchor=elapsed-*sample;
        previous=*sample;
        auto error=*sample+*anchor-elapsed;
        return dt*float(1.+std::clamp(error*2.8,-.26,.42));
    }
};
}
