#include "../src/PrismRig.hpp"
#include <cassert>

using namespace picker::studio::trigger3d;

int main() {
    RigPose start{},end{};
    end.position={60.,-20.,40.};
    end.rotation={360.,720.,-90.};
    end.scale={2.,.5,3.};
    std::array keys{RigKey{0.,start},RigKey{2.,end}};
    auto half=sample(keys,1.);
    assert(half.position.x==30. && half.position.y==-10. && half.position.z==20.);
    assert(half.rotation.x==180. && half.rotation.y==360. && half.rotation.z==-45.);
    assert(half.scale.x==1.5 && half.scale.y==.75 && half.scale.z==2.);
    assert(sample(keys,-1.).rotation.x==0. && sample(keys,999.).rotation.x==360.);
    auto normal=project(Vertex{20.,0.,0.},30.,start);
    auto closer=start;
    closer.position.z=360.;
    assert(project(Vertex{20.,0.,0.},30.,closer).x>normal.x);
    auto rotation=start;
    rotation.rotation.z=90.;
    auto result=project(Vertex{20.,0.,0.},30.,rotation);
    assert(std::abs(result.x)<1.e-7 && std::abs(result.y-20.)<1.e-7);
    auto shear=start;
    shear.shear.x=1.;
    assert(project(Vertex{0.,20.,0.},30.,shear).x==20.);
    auto repeating=bakeTimes(keys,8,true,.25);
    assert(repeating.front()==0. && repeating.back()==2.25);
    assert(std::ranges::find(repeating,2.)!=repeating.end());
    assert(bakeTimes(std::span(keys).first(1),16,true,.25)==std::vector<double>{0.});
    keys[0].curveOut=true;keys[0].outgoing={0.,100.,0.};
    keys[1].curveIn=true;keys[1].incoming={0.,100.,0.};
    auto bend=sample(keys,1.);
    assert(bend.position.x==30. && bend.position.y==65.);
    auto samples=bakeTimes(keys,2,false,0.);
    assert(std::ranges::find(samples,.25)!=samples.end());
    keys[0].time=640.;keys[1].time=1880.;
    auto longLevel=bakeTimes(keys,12,true,.25);
    assert(longLevel.front()==640. && longLevel.back()==1880.25);
    assert(std::ranges::find(longLevel,1880.)!=longLevel.end());
    assert(playhead(1881.25,640.,1880.25,true)==641.);
    assert(playhead(2200.,640.,1880.,false)==1880.);
}
