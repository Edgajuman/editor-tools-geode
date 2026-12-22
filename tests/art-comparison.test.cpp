#include "../src/ArtComparison.hpp"
#include <cassert>

using namespace picker::art::comparison;

int main() {
    std::array<unsigned char,8> bottom{0,0,255,255,128,0,0,128};
    std::array<unsigned char,8> top{255,0,0,128,0,0,255,255};
    auto equal=compare({bottom,1,2,false,false},{top,1,2,true,true});
    assert(equal.width==1 && equal.height==2 && equal.changed==0. && equal.mean<.001);
    top[3]=0;
    auto holes=compare({bottom,1,2,false,false},{top,1,2,true,true});
    assert(holes.changed==50. && holes.mean>20. && holes.rgba[0]>holes.rgba[4]);
    assert(compare({bottom,0,2},{top,1,2}).rgba.empty());
    std::stop_source stop;stop.request_stop();
    assert(compare({bottom,1,2},{top,1,2},stop.get_token()).rgba.empty());
}
