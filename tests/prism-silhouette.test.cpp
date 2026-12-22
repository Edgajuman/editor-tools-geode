#include "../src/PrismSilhouette.hpp"
#include <cassert>

using namespace picker::studio::trigger3d;

static double planeArea(Extrusion const& mesh,unsigned material) {
    double area=0;
    for (auto const& f:mesh.faces) if (f.material==material) {
        auto a=mesh.vertices[f.ids[0]],b=mesh.vertices[f.ids[1]],c=mesh.vertices[f.ids[2]];
        area+=std::abs((b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x));
    }
    return area;
}

int main() {
    std::array<unsigned char,9> tee{0,1,0,0,1,0,1,1,1};
    auto mesh=extrude(tee,3,3,30,30);
    assert(mesh.faces.size()>6);
    assert(std::abs(planeArea(mesh,0)-500)<1.e-7 && std::abs(planeArea(mesh,1)-500)<1.e-7);
    auto start=project(mesh,20.,0.),loop=project(mesh,20.,1.);
    assert(!visibleFaces(mesh,start).empty());
    assert(start.size()==loop.size());
    for (std::size_t i=0;i<start.size();++i)
        assert(std::abs(start[i].x-loop[i].x)+std::abs(start[i].y-loop[i].y)<1.e-7);
    std::array<unsigned char,9> hollow{1,1,1,1,0,1,1,1,1};
    auto ring=extrude(hollow,3,3,30,30);
    assert(std::abs(planeArea(ring,0)-800)<1.e-7);
    for (auto side:{2u,3u,4u,5u})
        assert(std::count_if(ring.faces.begin(),ring.faces.end(),[&](auto const& f){return f.material==side;})==2);
    std::array<unsigned char,36> alpha{};
    for (unsigned i=0;i<tee.size();++i) alpha[i*4+3]=tee[i]?255:0;
    auto capture=alphaSilhouette(alpha,3,3,56,30,30);
    assert(std::abs(planeArea(capture,1)-500)<1.e-7);
    std::array<unsigned char,8> pair{128,0,0,128,0,0,255,255};
    auto painted=alphaSilhouette(pair,2,1,56,20,10,true);
    for (auto rgb:{0xff0000u,0x0000ffu})
        assert(std::count_if(painted.faces.begin(),painted.faces.end(),[&](auto const& f) {
            return f.material<2 && f.sourceColor==rgb;
        })==2);
    assert(std::abs(planeArea(painted,0)-200)<1.e-7);
    assert(extrude({},0,0,0,0).faces.empty());
}
