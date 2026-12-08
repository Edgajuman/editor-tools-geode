#include "../src/AudioBands.hpp"
#include <cassert>
#include <limits>

using namespace picker::audio;
int main() {
    std::array<float,window> signal{};
    auto silent=analyze(signal,48000);
    assert(silent.low==0 && silent.high==0);
    for (auto band:silent.bands) assert(band==0);
    auto testBand=[&](float hz,unsigned expected) {
        for (unsigned i=0;i<signal.size();++i)
            signal[i]=.4f*std::sin(2.f*std::numbers::pi_v<float>*hz*i/48000.f);
        auto spectrum=analyze(signal,48000);
        assert(spectrum.low<-.38f && spectrum.high>.38f);
        auto peak=std::max_element(spectrum.bands.begin(),spectrum.bands.end());
        assert(static_cast<unsigned>(peak-spectrum.bands.begin())==expected && *peak>.6f);
    };
    testBand(130,1);testBand(890,4);testBand(4000,6);testBand(8300,7);
    signal.fill(std::numeric_limits<float>::quiet_NaN());
    auto invalid=analyze(signal,44100);
    for (auto band:invalid.bands) assert(band==0);
    assert(analyze(signal,0).high==0);
}
