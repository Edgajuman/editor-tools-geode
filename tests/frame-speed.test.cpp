#include "../src/WorkspaceModel.hpp"
#include <cassert>

using namespace picker::workspace;

int main() {
    assert(SpeedCurve{}.timeFactor()==1.);
    SpeedCurve fast{{2.,2.,2.}},slow{{.5,.5,.5}},ramp{{1.,2.,4.}},reverse{{4.,2.,1.}};
    assert(fast.timeFactor()==.5 && slow.timeFactor()==2.);
    assert(std::abs(ramp.timeFactor()-.75*std::log(2.))<1.e-9);
    assert(std::abs(ramp.timeFactor()-reverse.timeFactor())<1.e-9);
    std::array<Clip,3> clips{{{.2,.8},{1.1,.6},{1.8,.3}}};
    retime(clips,0,.8*fast.timeFactor());
    assert(std::abs(clips[1].start-.7)<1.e-9 && std::abs(clips[2].start-1.4)<1.e-9);
    auto film=arrange(clips,false,true,true);
    assert(film.at(0.)==0 && film.at(.65)==3 && film.at(.7)==1);
    assert(film.switches.size()==5 && film.switches.back().visible);
    assert(!arrange(clips,false,true,false).switches.back().visible);
}
