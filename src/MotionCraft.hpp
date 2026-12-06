#pragma once

#include "Timeline.hpp"

namespace picker::timeline {
struct Curve {
    Vec in{},out{};
    int turns=0;
};
inline Vec lerp(Vec a,Vec b,double t) {return a+(b-a)*t;}
inline Vec bezier(Vec a,Vec b,Curve const& curve,double t) {
    auto p=lerp(a,b,1./3.)+curve.out;
    auto q=lerp(a,b,2./3.)+curve.in;
    return lerp(lerp(lerp(a,p,t),lerp(p,q,t),t),lerp(lerp(p,q,t),lerp(q,b,t),t),t);
}
inline double distanceToSegment(Vec p,Vec a,Vec b,double* t=nullptr) {
    auto v=b-a;
    auto size=dot(v,v);
    auto fraction=size>1.e-8?std::clamp(dot(p-a,v)/size,0.,1.):0.;
    if (t) *t=fraction;
    return norm(p-(a+v*fraction));
}
inline double snapBeat(double seconds,double bpm,unsigned division,double offset) {
    auto step=60./(std::clamp(bpm,20.,400.)*std::clamp(division,1u,8u));
    return offset+std::round((seconds-offset)/step)*step;
}
inline std::vector<Frame> expand(std::span<Frame const> frames,std::span<Curve const> curves,
    bool smooth,bool closed=false,std::size_t limit=1800) {
    if (frames.empty() || frames.front().poses.empty() || (closed && frames.size()<2)) return {};
    auto count=frames.size()+(closed?1:0);
    auto out=std::vector<Frame>{frames.front()};
    for (std::size_t i=1;i<count;++i) {
        auto const& authored=frames[(i-1)%frames.size()];
        auto const& target=frames[i%frames.size()];
        auto begin=out.back();
        auto end=target;
        if (end.poses.size()!=begin.poses.size()) return {};
        if (i==frames.size()) end.at=authored.at+frames[1].at-frames[0].at;
        auto curve=i-1<curves.size()?curves[i-1]:Curve{};
        auto a=center(begin.poses),b=center(end.poses);
        auto reach=std::max(norm(curve.in),norm(curve.out));
        auto bend=reach>.05;
        auto turn=360.*std::clamp(curve.turns,-12,12);
        auto samples=bend?std::clamp(4+static_cast<int>(std::sqrt(reach)*2.),4,64):(smooth?10:1);
        auto delta=end.poses[0].angle-authored.poses[0].angle;
        auto ratio=end.poses[0].sx/begin.poses[0].sx;
        bool rigid=begin.poses.size()>1 && std::isfinite(ratio);
        double radius=0.;
        for (std::size_t j=0;j<begin.poses.size();++j) {
            auto const& from=begin.poses[j];
            auto& to=end.poses[j];
            auto difference=to.angle-authored.poses[j].angle;
            if (i==frames.size()) difference=shortest(difference);
            to.angle=from.angle+difference+turn;
            auto local=from.p-a;
            radius=std::max(radius,norm(local));
            rigid=rigid && std::abs(difference-delta)<.1 &&
                norm(rotate(local*ratio,delta)-(to.p-b))<.15 &&
                std::abs(to.sx/from.sx-ratio)<.002 && std::abs(to.sy/from.sy-ratio)<.002;
            samples=std::max(samples,static_cast<int>(std::ceil(std::abs(to.angle-from.angle)/(smooth?48.:75.))));
        }
        if (rigid && std::abs(delta+turn)>.5) {
            auto angleStep=std::clamp(115./std::sqrt(std::max(1.,radius*(1.+ratio))),3.,15.);
            samples=std::max(samples,static_cast<int>(std::ceil(std::abs(delta+turn)/angleStep)));
        }
        if (out.size()+static_cast<std::size_t>(samples)>limit) return {};
        for (int j=1;j<=samples;++j) {
            auto fraction=double(j)/samples;
            auto t=smooth?fraction*fraction*(3.-2.*fraction):fraction;
            Frame frame{{},std::lerp(begin.at,end.at,fraction)};
            auto guide=bezier(a,b,curve,t);
            auto linear=lerp(a,b,t);
            frame.poses.reserve(begin.poses.size());
            for (std::size_t k=0;k<begin.poses.size();++k) {
                auto pose=continuousMix(begin.poses[k],end.poses[k],t);
                if (rigid && j<samples)
                    pose.p=guide+rotate((begin.poses[k].p-a)*std::lerp(1.,ratio,t),(delta+turn)*t);
                else pose.p=pose.p+(guide-linear);
                frame.poses.push_back(pose);
            }
            out.push_back(std::move(frame));
        }
    }
    return out;
}

struct Anchor {Vec p; double angle=0;};
inline double bearing(Vec v) {return -std::atan2(v.y,v.x)*180./std::numbers::pi;}
inline std::vector<Anchor> repeat(std::span<Vec const> path,unsigned copies,bool tangent,bool closed=false) {
    if (path.size()<2 || !copies) return {};
    std::vector<double> distances{0.};
    for (std::size_t i=1;i<path.size();++i) distances.push_back(distances.back()+norm(path[i]-path[i-1]));
    if (distances.back()<.1) return {};
    std::vector<Anchor> result;
    for (unsigned i=0;i<copies;++i) {
        auto at=distances.back()*i/std::max(1u,closed?copies:copies-1);
        auto it=std::upper_bound(distances.begin(),distances.end(),at);
        auto k=std::clamp<std::size_t>(it-distances.begin(),1,distances.size()-1);
        auto length=distances[k]-distances[k-1];
        auto t=length>.00001?(at-distances[k-1])/length:1.;
        result.push_back({lerp(path[k-1],path[k],t),tangent?bearing(path[k]-path[k-1]):0.});
    }
    return result;
}
inline std::vector<Anchor> orbit(Vec pivot,double radius,double endRadius,double first,double sweep,
    unsigned count,bool orient,bool includeEnd) {
    std::vector<Anchor> result;
    for (unsigned i=0;i<count;++i) {
        auto t=i/double(std::max(1u,includeEnd?count-1:count));
        auto angle=first+sweep*t;
        result.push_back({pivot+rotate({std::lerp(radius,endRadius,t),0},angle),orient?sweep*t:0.});
    }
    return result;
}
}
