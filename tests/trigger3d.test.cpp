#include "../src/Trigger3DModel.hpp"
#include <cassert>
#include <cmath>

using namespace picker::studio::trigger3d;
static bool near(double a, double b, double e = 1e-7) { return std::abs(a - b) < e; }

int main() {
    Pose source{10., 4., 0., 1., 1.};
    Point pivot{0., 0.};
    auto start = project(source, pivot, 0., 0., 1., Mode::Yaw);
    assert(near(start.x, 10.) && near(start.y, 4.));
    auto quarter = project(source, pivot, 0., .25, 1., Mode::Yaw);
    assert(near(quarter.x, 0.) && near(quarter.scaleX, .08));
    auto half = project(source, pivot, 0., .5, 1., Mode::Yaw);
    assert(near(half.x, -10.) && near(half.scaleX, 1.) && near(half.rotation, 0.));
    auto pitch = project(source, pivot, 0., .25, 1., Mode::Pitch);
    assert(near(pitch.y, 0.) && near(pitch.scaleY, .08));
    auto spin = project(source, pivot, 0., .25, 1., Mode::Spin);
    assert(near(spin.x, 4.) && near(spin.y, -10.) && near(spin.rotation, 90.));
    auto prism = project(source, pivot, 5., .25, 1., Mode::Prism);
    assert(near(prism.x, 5.) && near(prism.scaleX, .08));
    assert(near(flatScale(.25),.08) && near(flatScale(.5),1.) && near(flatScale(1.),1.));
    for (unsigned step=0;step<32;++step) {
        auto mesh=picker::studio::trigger3d::prism(60,30,15,double(step)/32);
        unsigned seen=0;
        for (auto face:faces) seen+=winding(mesh,face)>1e-6;
        assert(seen>=2 && seen<=3);
    }
    auto first=picker::studio::trigger3d::prism(60,30,15,0);
    auto last=picker::studio::trigger3d::prism(60,30,15,1);
    for (unsigned i=0;i<first.size();++i) {
        assert(near(first[i].x,last[i].x) && near(first[i].y,last[i].y));
    }
}
