#include "../src/MotionCraft.hpp"
#include "../src/ObjectCurve.hpp"
#include "../src/PreviewClock.hpp"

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
    auto segmented=arch;
    assert(splitCurve(a,b,segmented,0,.32));
    assert(splitCurve(a,b,segmented,1,.57));
    assert(segmented.knots.size()==2);
    assert(!splitCurve(a,b,segmented,1,.011));
    for (int i=0;i<=120;++i) {
        auto t=i/120.;
        assert(norm(bezier(a,b,segmented,t)-bezier(a,b,arch,t))<.000001);
    }
    auto found=hitCurve(a,b,segmented,bezier(a,b,arch,.86),1.,false,true);
    assert(found && found->index==2 && found->part==CurvePart::Stroke);
    auto joined=segmented;
    assert(joinCurve(a,b,joined,1) && joinCurve(a,b,joined,0));
    assert(joined.knots.empty());
    assert(norm(bezier(a,b,joined,.49)-bezier(a,b,arch,.49))<.000001);
    auto shaped=segmented;
    auto fixedLeft=curvePiece(a,b,shaped,0).p;
    auto fixedRight=curvePiece(a,b,shaped,1).q;
    auto knot=knotPoint(a,b,shaped.knots[0]);
    dragOnCurve(shaped,{CurvePart::Knot,0,0.,0.},{8,15});
    assert(norm(knotPoint(a,b,shaped.knots[0])-knot-Vec{8,15})<.000001);
    assert(norm(curvePiece(a,b,shaped,0).p-fixedLeft)<.000001);
    assert(norm(curvePiece(a,b,shaped,1).q-fixedRight)<.000001);
    auto edited=shaped;
    dragOnCurve(edited,{CurvePart::In,2,0.,0.},{2,-28});
    assert(norm(bezier(a,b,edited,.10)-bezier(a,b,shaped,.10))<.000001);
    assert(norm(bezier(a,b,edited,.91)-bezier(a,b,shaped,.91))>1.);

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
    auto styled=arch;
    styled.turns=0;styled.orient=true;styled.quality=100;
    auto fine=expand(positions,std::span(&styled,1),false);
    styled.quality=25;
    auto coarse=expand(positions,std::span(&styled,1),false);
    assert(fine.size()>coarse.size() && coarse.size()>2);
    assert(fine.front().poses[0].angle==350. && fine.back().poses[0].angle==350.);
    assert(moving(Track{{{{0,0},0,1,1},0.},{{{0,0},360,1,1},1.}}));
    assert(sharedPath(expanded) && std::abs(sharedPath(expanded)->back().pose.angle+720.)<.1);
    segmented.turns=arch.turns;
    auto splitTake=expand(positions,std::span(&segmented,1),true);
    assert(splitTake.size()>expanded.size() && splitTake.back().at==expanded.back().at &&
        splitTake.back().poses[0].angle==expanded.back().poses[0].angle);
    for (auto const& t:segmented.knots) {
        auto at=timeForPhase(t.at)*2.;
        auto foundPose=std::ranges::find_if(splitTake,[&](Frame const& f){return std::abs(f.at-at)<.00003;});
        assert(foundPose!=splitTake.end() && norm(center(foundPose->poses)-knotPoint(a,b,t))<.008);
    }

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
    auto splitPieces=bendObjects(pieces,*fit,segmented,false,true);
    assert(norm(bent[1].p-Vec{45,24})<.01 && bent[1].angle==24.);
    for (std::size_t i=0;i<pieces.size();++i) assert(norm(splitPieces[i].p-bent[i].p)<.012);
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
    auto stamps=sampleCurve(a,b,arch,12.,true);
    assert(stamps.size()>=8 && stamps.front().p.x==0. && stamps.back().p.x==90.);
    auto endAngle=shortest(bearing(curveTangent(a,b,arch,1.))-bearing(curveTangent(a,b,arch,0.)));
    assert(std::abs(stamps.front().angle)<.01 && std::abs(stamps.back().angle-endAngle)<.01);
    auto low=curveRibbon(a,b,arch,4.,15);
    auto high=curveRibbon(a,b,arch,4.,100);
    assert(!low.empty() && high.size()>low.size());
    auto straight=curveRibbon(a,b,{},4.,100);
    assert(!straight.empty());
    for (auto const& part:straight) {
        assert(std::abs(part.center.y)<.001 && std::abs(part.angle)<.001 && part.thickness==4.);
    }
    bool adaptive=false;
    for (std::size_t i=0;i<high.size();++i) {
        auto const& part=high[i];
        assert(part.length>0. && part.thickness>0. && part.thickness<=4.);
        adaptive|=part.thickness<3.99;
        if (i) assert(norm(part.center-high[i-1].center)<=(part.length+high[i-1].length)*.5+1.e-8);
    }
    assert(adaptive);
    auto spread=distributeAxis(pieces,0,40.);
    assert(spread.size()==3 && spread[0].p.x==5. && spread[1].p.x==45. && spread[2].p.x==85.);
    auto alignedX=alignCenters(pieces,0);
    auto alignedY=alignCenters(pieces,1);
    assert(alignedX.size()==pieces.size() && alignedX[0].p.x==alignedX[2].p.x);
    assert(alignedX[0].p.y==pieces[0].p.y && alignedX[2].p.y==pieces[2].p.y);
    assert(alignedY[0].p.y==alignedY[2].p.y && alignedY[1].p.x==pieces[1].p.x);
    auto pattern=gridPattern({10,20},3,2,40,30);
    assert(pattern.size()==6 && norm(pattern.front().p-Vec{-30,35})<1.e-8);
    assert(norm(pattern.back().p-Vec{50,5})<1.e-8);
    auto verticalSpread=distributeAxis(vertical,1,25.);
    assert(verticalSpread.size()==3 && verticalSpread[2].p.y==20. && verticalSpread[1].p.y==45. && verticalSpread[0].p.y==70.);
    std::array grid{Pose{{0,0},0,1,1},Pose{{30,0},0,1,1},Pose{{0,30},0,1,1},Pose{{30,30},0,1,1}};
    auto gridH=distributeAxis(grid,0,50.);
    assert(gridH[0].p.x==-10. && gridH[1].p.x==40. && gridH[2].p.x==-10. && gridH[3].p.x==40.);
    auto gridV=distributeAxis(gridH,1,60.);
    assert(gridV[0].p.y==-15. && gridV[1].p.y==-15. && gridV[2].p.y==45. && gridV[3].p.y==45.);
    std::array crowded{Pose{{51,71},0,1,1},Pose{{54,74},0,1,1},Pose{{55,74},0,1,1}};
    std::array footprints{GridFootprint{{36,56},{66,86}},GridFootprint{{24,59},{84,89}},GridFootprint{{40,59},{70,89}}};
    auto row=packOnGrid(crowded,footprints,0);
    assert(row.size()==3 && row[0].p.x==15. && row[1].p.x==60. && row[2].p.x==105.);
    assert(row[0].p.y==75. && row[1].p.y==75. && row[2].p.y==75.);
    auto column=packOnGrid(crowded,footprints,1);
    assert(column.size()==3 && column[0].p.y==45. && column[1].p.y==75. && column[2].p.y==105.);
    assert(column[0].p.x==60. && column[1].p.x==60. && column[2].p.x==60.);
    auto angled=crowded;
    angled[0].angle=45.;
    auto padded=footprints;
    padded[0]={{32.,52.},{70.,90.}};
    assert(packOnGrid(angled,padded,0)[0].angle==45.);
    assert(packOnGrid(crowded,footprints,2).empty());
}
