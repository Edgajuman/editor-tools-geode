#include "../src/MotionCraft.hpp"
#include "../src/ObjectCurve.hpp"
#include "../src/PreviewClock.hpp"
#include "../src/TitleBeat.hpp"

#include <cassert>

using namespace picker::timeline;

int main() {
    Vec a{0,0},b{90,0};
    Curve arch{{0,32},{0,32},0};
    assert(norm(bezier(a,b,arch,0.)-a)<1.e-8);
    assert(norm(bezier(a,b,arch,1.)-b)<1.e-8);
    assert(norm(bezier(a,b,arch,.5)-Vec{45,24})<1.e-8);
    assert(std::abs(distanceToSegment({45,20},a,b)-20.)<1.e-8);
    assert(std::abs(snapBeat(1.27,120.,2,.03)-1.28)<1.e-8);

    std::vector<Frame> positions={{{{{-10,0},350,1,1},{{10,0},350,1,1}},0.},
        {{{{80,0},350,1,1},{{100,0},350,1,1}},2.}};
    arch.turns=-2;
    auto expanded=expand(positions,std::span(&arch,1),true);
    assert(expanded.size()>42 && expanded.size()<400);
    assert(expanded.back().poses[0].angle==-370.);
    assert(expanded.back().at==2.);
    for (std::size_t i=1;i<expanded.size();++i) {
        auto const& previous=expanded[i-1];
        auto const& current=expanded[i];
        assert(previous.at<current.at);
        assert(std::abs(previous.poses[0].angle-current.poses[0].angle)<89.);
        assert(std::abs(norm(current.poses[1].p-current.poses[0].p)-20.)<.001);
    }
    assert(expand(positions,std::span(&arch,1),true,false,10).empty());
    auto close=expand(positions,std::span(&arch,1),true,true);
    assert(close.back().at==4. && norm(center(close.back().poses)-a)<.001);
    assert(moving(Track{{{{0,0},0,1,1},0.},{{{0,0},360,1,1},1.}}));
    assert(sharedPath(expanded) && std::abs(sharedPath(expanded)->back().pose.angle+720.)<.1);

    std::array points{Vec{0,0},Vec{10,0},Vec{10,0},Vec{10,30}};
    auto copies=repeat(points,5,true);
    assert(copies.size()==5 && norm(copies[0].p-Vec{0,0})<1.e-8 && norm(copies[2].p-Vec{10,10})<1.e-8);
    assert(std::abs(copies.back().angle+90.)<1.e-8 && norm(copies.back().p-Vec{10,30})<1.e-8);
    auto ring=orbit({0,0},30.,30.,0.,360.,4,true,false);
    assert(ring.size()==4 && norm(ring.front().p-Vec{30,0})<1.e-8);
    assert(norm(ring[1].p-Vec{0,-30})<1.e-8 && ring[1].angle==90.);
    auto spiral=orbit({30,20},10.,70.,0.,720.,30,false,true);
    assert(spiral.size()==30 && norm(spiral.back().p-Vec{100,20})<1.e-8);

    PreviewClock clock;
    float dt=1.f/60.f;
    assert(clock.tick(dt,0.,2.5)==dt);
    assert(clock.tick(dt,.04,2.60)>dt && clock.tick(dt,.09,2.61)>dt);
    assert(clock.tick(dt,.20,2.65)<dt);
    assert(clock.tick(dt,.21,14.)==dt); // native song trigger seeks without catching up to the old song.
    assert(clock.tick(dt,.26,{})==dt);
    assert(clock.tick(dt,.29,19.)==dt);

    std::array pieces{Pose{{0,0},12,1,.75},Pose{{45,0},24,1,1},Pose{{90,0},45,.8,1}};
    auto fit=fitObjectLine(pieces);
    assert(fit && norm(fit->a-a)<1.e-8 && norm(fit->b-b)<1.e-8);
    auto unchanged=bendObjects(pieces,*fit,{},true,true);
    for (std::size_t i=0;i<pieces.size();++i) assert(equal(unchanged[i],pieces[i]));
    auto bent=bendObjects(pieces,*fit,arch,false,true);
    assert(norm(bent[1].p-Vec{45,24})<.01 && bent[1].angle==24.);
    assert(bent[0].sx==pieces[0].sx && bent[0].sy==pieces[0].sy);
    assert(equal(bent.back(),pieces.back()));
    auto aligned=bendObjects(pieces,*fit,arch,true,true);
    assert(aligned.front().angle<pieces.front().angle && aligned.back().angle>pieces.back().angle);
    std::array vertical{Pose{{35,90},11,1,1},Pose{{35,30},0,1,1},Pose{{35,0},0,1,1}};
    auto verticalLine=fitObjectLine(vertical);
    assert(verticalLine && std::abs(verticalLine->a.x-35.)<1.e-7 && verticalLine->b.y>verticalLine->a.y);
    auto skewed=bendObjects(vertical,*verticalLine,{{-20,8},{-35,-2}},true,true);
    assert(skewed[1].p.x<33. && std::isfinite(skewed[1].angle));
    assert(!fitObjectLine(std::array{pieces.front(),pieces.front()}));

    picker::audio::TitleBeat title;
    for (int i=0;i<60;++i) assert(title.advance(0.f,dt)==1.f);
    float peak=1.f;
    for (int i=0;i<8;++i) peak=std::max(peak,title.advance(.75f,dt));
    assert(peak>1.02f && peak<=1.084f);
    for (int i=0;i<400;++i) title.advance(.27f,dt);
    assert(title.advance(.27f,dt)<1.001f);
    for (int i=0;i<180;++i) title.advance(0.f,dt);
    assert(title.advance(0.f,dt)==1.f);
}
