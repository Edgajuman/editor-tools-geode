#pragma once

#include "Timeline.hpp"
#include <array>

namespace picker::workspace {
using timeline::Frame;
using timeline::Pose;
constexpr double minFrame=1./240., maxFrame=120.;

inline double duration(double seconds) {
    return std::isfinite(seconds)?std::clamp(seconds,minFrame,maxFrame):.2;
}

struct Switch {double time=0.;std::size_t frame=0;bool visible=false;};
struct Clip {double start=0.,length=.2;double end() const {return start+length;}};
struct SpeedCurve {
    std::array<double,3> points{1.,1.,1.};
    double timeFactor() const {
        auto rate=[](double v){return std::isfinite(v)?std::clamp(v,.25,4.):1.;};
        auto segment=[](double a,double b){
            auto delta=b-a;
            // Integrate seconds per unit of clip progress, with a linear speed ramp.
            return std::abs(delta)<1.e-8?.5/a:.5*std::log1p(delta/a)/delta;
        };
        return segment(rate(points[0]),rate(points[1]))+segment(rate(points[1]),rate(points[2]));
    }
};
inline void retime(std::span<Clip> clips,std::size_t picked,double seconds) {
    if (picked>=clips.size()) return;
    auto next=duration(seconds);
    auto delta=next-clips[picked].length;
    clips[picked].length=next;
    for (auto j=picked+1;j<clips.size();++j) clips[j].start+=delta;
}
struct Film {
    std::vector<double> starts,ends;
    std::vector<Switch> switches;
    double end=0.;
    bool showFirst=false;
    std::size_t at(double time) const {
        if (starts.empty() || !std::isfinite(time) || time>=end) return starts.size();
        auto it=std::upper_bound(starts.begin(),starts.end(),time+1.e-9);
        if (it==starts.begin()) return showFirst?0:starts.size();
        auto index=static_cast<std::size_t>(it-starts.begin()-1);
        return time+1.e-9<ends[index]?index:starts.size();
    }
};

inline Film arrange(std::span<Clip const> clips,bool holdLast,bool showFirst=false,bool loop=false) {
    Film out;out.showFirst=showFirst;
    for (std::size_t i=0;i<clips.size();++i) {
        auto start=std::isfinite(clips[i].start)?std::max(out.end,clips[i].start):out.end;
        out.starts.push_back(start);
        out.switches.push_back({start,i,true});
        out.end=start+duration(clips[i].length);
        out.ends.push_back(out.end);
        if (i+1!=clips.size() || (!holdLast && !loop)) out.switches.push_back({out.end,i,false});
    }
    return out;
}
inline Film sequence(std::span<double const> lengths,bool holdLast) {
    std::vector<Clip> linked;linked.reserve(lengths.size());
    for (auto seconds:lengths) linked.push_back({0.,seconds});
    return arrange(linked,holdLast);
}

enum class EditClip { Move, TrimIn, TrimOut };
struct Placement {std::size_t index=0;Clip clip;};
inline double snappedSeconds(double time,double grid) {
    return grid>0 && std::isfinite(grid)?std::round(time/grid)*grid:time;
}
inline std::vector<Placement> dragClips(std::span<Clip const> clips,std::size_t picked,EditClip action,double delta,double grid) {
    std::vector<Placement> out;out.reserve(clips.size());
    for (std::size_t i=0;i<clips.size();++i) out.push_back({i,clips[i]});
    if (picked>=out.size() || !std::isfinite(delta) || std::abs(delta)<1.e-8) return out;
    auto moving=out[picked];
    if (action==EditClip::Move) {
        auto wanted=std::max(0.,snappedSeconds(moving.clip.start+delta,grid));
        out.erase(out.begin()+picked);
        auto middle=wanted+moving.clip.length*.5;
        auto position=std::find_if(out.begin(),out.end(),[&](auto const& other) {
            return middle<other.clip.start+other.clip.length*.5;
        });
        moving.clip.start=wanted;
        out.insert(position,moving);
    } else if (action==EditClip::TrimIn) {
        auto floor=picked?out[picked-1].clip.end():0.;
        auto end=moving.clip.end();
        auto start=std::clamp(snappedSeconds(moving.clip.start+delta,grid),std::max(floor,end-maxFrame),std::max(floor,end-minFrame));
        out[picked].clip={start,duration(end-start)};
    } else {
        auto end=snappedSeconds(moving.clip.end()+delta,grid);
        out[picked].clip.length=duration(end-moving.clip.start);
    }
    double last=0.;
    for (auto& entry:out) {
        entry.clip.start=std::max(last,entry.clip.start);
        last=entry.clip.end();
    }
    return out;
}

struct View {
    double start=0.,span=8.;
    double time(double fraction) const {return start+std::clamp(fraction,0.,1.)*span;}
    double fraction(double time) const {return (time-start)/span;}
    double major() const {
        auto aim=span/7.;
        auto p=std::pow(10.,std::floor(std::log10(aim)));
        auto n=aim/p;
        return p*(n<1.5?1.:n<3.5?2.:n<7.5?5.:10.);
    }
    void fit(double end) {start=0.;span=std::clamp(end*1.12,2.,22000.);}
    void zoom(double factor,double focus,double end) {
        auto at=std::clamp(fraction(focus),0.,1.);
        span=std::clamp(span*factor,.10,std::max(8.,std::min(22000.,end*3.)));
        start=std::clamp(focus-at*span,0.,std::max(0.,end-span*.2));
    }
    void pan(double delta,double end) {start=std::clamp(start+delta,0.,std::max(0.,end-span*.2));}
};

struct Lane {std::vector<Frame> keys;double offset=0.;bool muted=false;};

inline std::vector<Frame> compose(std::span<Lane const> lanes,std::size_t maxTransforms=180000) {
    std::size_t actors=0;
    std::vector<double> times{0.};
    for (auto const& lane:lanes) {
        if (lane.muted) continue;
        if (lane.keys.size()<2 || !std::isfinite(lane.offset) || lane.offset<0. || lane.offset>600.) return {};
        auto n=lane.keys.front().poses.size();
        if (!n || actors>maxTransforms || n>maxTransforms-actors) return {};
        actors+=n;
        double prev=-1.;
        for (auto const& key:lane.keys) {
            if (!std::isfinite(key.at) || key.at<0. || key.at<=prev || key.poses.size()!=n ||
                !std::ranges::all_of(key.poses,timeline::valid)) return {};
            times.push_back(lane.offset+key.at);prev=key.at;
        }
    }
    if (!actors) return {};
    std::ranges::sort(times);
    times.erase(std::unique(times.begin(),times.end(),[](double a,double b){return b-a<.00001;}),times.end());
    if (times.size()<2 || times.size()>maxTransforms/actors) return {};
    std::vector<Frame> frames;
    for (auto const when:times) {
        Frame frame{{},when};frame.poses.reserve(actors);
        for (auto const& lane:lanes) {
            if (lane.muted) continue;
            auto pos=when-lane.offset;
            auto const& keys=lane.keys;
            auto hi=std::upper_bound(keys.begin(),keys.end(),pos,[](double t,Frame const& f){return t<f.at;});
            if (hi==keys.begin() || hi==keys.end()) {
                auto const& p=hi==keys.begin()?keys.front().poses:keys.back().poses;
                frame.poses.insert(frame.poses.end(),p.begin(),p.end());
                continue;
            }
            auto const& a=*(hi-1);auto const& b=*hi;
            double alpha=std::clamp((pos-a.at)/(b.at-a.at),0.,1.);
            for (std::size_t i=0;i<a.poses.size();++i) frame.poses.push_back(timeline::continuousMix(a.poses[i],b.poses[i],alpha));
        }
        frames.push_back(std::move(frame));
    }
    return frames;
}

enum class Mode { Position, Spawn, Touch, Other };
struct Link {
    int type=0,target=0,reference=0;
    std::vector<int> groups;
    Mode mode=Mode::Position;
    bool dispatches=false;
};
struct Connections {
    std::vector<std::size_t> receivers,dispatchers,writers,references;
};
inline Connections forGroup(std::span<Link const> links,int group) {
    Connections result;
    if (group<=0) return result;
    for (std::size_t i=0;i<links.size();++i) {
        auto const& link=links[i];
        if (std::ranges::find(link.groups,group)!=link.groups.end()) result.receivers.push_back(i);
        if (link.target==group) (link.dispatches?result.dispatchers:result.writers).push_back(i);
        if (link.reference==group) result.references.push_back(i);
    }
    return result;
}
}
