#include "../src/WorkspaceModel.hpp"
#include <cassert>
#include <cstdio>

using namespace picker::workspace;

int main() {
    std::array lengths{.10,.40,.22};
    auto film=sequence(lengths,false);
    assert(film.starts.size()==3 && film.switches.size()==6);
    assert(film.at(0)==0 && film.at(.0999)==0 && film.at(.10)==1 && film.at(.50)==2);
    assert(film.at(film.end)==3 && film.at(film.end+.1)==3);
    assert(!film.switches[1].visible && film.switches[2].visible && film.switches[1].time==film.switches[2].time);
    assert(film.switches.back().frame==2 && !film.switches.back().visible);
    assert(sequence(lengths,true).switches.back().visible);
    assert(sequence(std::array{.0166666667},true).end>.016 && sequence(std::array{.0166666667},true).end<.017);
    assert(sequence(std::array{-.1,1e9},false).end==minFrame+maxFrame);
    assert(sequence({},true).at(0.)==0);
    std::array edits{Clip{.25,.5},Clip{1.,.5},Clip{2.,.25}};
    auto spaced=arrange(edits,false);
    assert(spaced.at(0.)==3 && spaced.at(.25)==0 && spaced.at(.8)==3 && spaced.at(1.)==1);
    assert(arrange(edits,true,true).at(0.)==0);
    auto trimIn=dragClips(edits,1,EditClip::TrimIn,-.1,.05);
    assert(std::abs(trimIn[1].clip.start-.9)<1.e-9 && std::abs(trimIn[1].clip.end()-1.5)<1.e-9);
    auto trimOut=dragClips(edits,1,EditClip::TrimOut,1.1,.05);
    assert(std::abs(trimOut[2].clip.start-2.6)<1.e-9);
    auto order=dragClips(edits,1,EditClip::Move,-1.1,.05);
    assert(order[0].index==1 && order[0].clip.start==0. && order[1].clip.start==.5);
    View view;
    view.fit(12.);
    auto anchor=view.fraction(6.);
    view.zoom(.5,6.,12.);
    assert(std::abs(view.fraction(6.)-anchor)<1.e-9 && view.major()>0. && view.time(anchor)==6.);

    auto pose=[](double x,double degrees=0.){return Pose{{x,0.},degrees,1.,1.};};
    std::vector<Lane> tracks{
        {{{{pose(0.)},0.},{{pose(4.,180.)},2.}},0.,false},
        {{{{pose(10.)},0.},{{pose(15.)},1.}},1.,false},
        {{{{pose(20.)},0.},{{pose(23.)},9.}},1.,true},
    };
    auto take=compose(tracks);
    assert(take.size()==3 && take[1].at==1. && take[2].at==2.);
    assert(take[0].poses.size()==2 && take[0].poses[1].p.x==10.);
    assert(take[1].poses[0].p.x==2. && take[1].poses[0].angle==90.);
    assert(take[2].poses[1].p.x==15.);
    assert(compose(tracks,5).empty());
    tracks[1].offset=-1.;assert(compose(tracks).empty());
    tracks[1].offset=.5;
    tracks[1].keys.back().poses.clear();assert(compose(tracks).empty());

    std::array links{
        Link{1268,12,0,{1},Mode::Position,true},
        Link{1346,48,56,{12},Mode::Spawn,false},
        Link{1049,12,0,{34},Mode::Touch,false},
        Link{901,50,12,{50},Mode::Spawn,false},
        Link{1268,12,0,{12},Mode::Spawn,true},
    };
    auto summary=forGroup(links,12);
    assert((summary.receivers==std::vector<std::size_t>{1,4}));
    assert((summary.dispatchers==std::vector<std::size_t>{0,4}));
    assert((summary.writers==std::vector<std::size_t>{2}));
    assert((summary.references==std::vector<std::size_t>{3}));
    assert(forGroup(links,0).receivers.empty());
    std::puts("Frame timing, multitrack alignment, and trigger connections passed.");
}
