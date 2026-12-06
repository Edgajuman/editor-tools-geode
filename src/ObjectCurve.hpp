#pragma once

#include "MotionCraft.hpp"

namespace picker::timeline {
struct ObjectLine {
    Vec a,b,normal;
};
inline std::optional<ObjectLine> fitObjectLine(std::span<Pose const> poses) {
    if (poses.size()<2 || std::ranges::any_of(poses,[](auto const& pose){return !valid(pose);})) return {};
    auto origin=center(poses);
    double xx=0.,xy=0.,yy=0.;
    for (auto const& pose:poses) {
        auto delta=pose.p-origin;
        xx+=delta.x*delta.x;xy+=delta.x*delta.y;yy+=delta.y*delta.y;
    }
    auto angle=std::atan2(2.*xy,xx-yy)*.5;
    auto axis=Vec{std::cos(angle),std::sin(angle)};
    if (std::abs(axis.x)<.00001 && axis.y<0) axis=axis*-1.;
    double lo=0.,hi=0.;
    for (auto const& pose:poses) {
        auto t=dot(pose.p-origin,axis);
        lo=std::min(lo,t);hi=std::max(hi,t);
    }
    if (hi-lo<.1) return {};
    return ObjectLine{origin+axis*lo,origin+axis*hi,{-axis.y,axis.x}};
}
inline Vec curveTangent(Vec a,Vec b,Curve const& curve,double t) {
    auto p=lerp(a,b,1./3.)+curve.out;
    auto q=lerp(a,b,2./3.)+curve.in;
    auto v=lerp(lerp(p-a,q-p,t),lerp(q-p,b-q,t),t);
    return norm(v)<.00001?b-a:v;
}
inline std::vector<Pose> bendObjects(std::span<Pose const> input,ObjectLine line,Curve const& curve,
    bool orient,bool keepSpacing) {
    auto span=line.b-line.a;
    auto len=norm(span);
    if (len<.1) return {};
    auto axis=span*(1./len);
    std::array<double,129> arcs{};
    auto point=line.a;
    if (keepSpacing) for (std::size_t i=1;i<arcs.size();++i) {
        auto n=bezier(line.a,line.b,curve,double(i)/(arcs.size()-1));
        arcs[i]=arcs[i-1]+norm(n-point);
        point=n;
    }
    auto angle=bearing(axis);
    std::vector<Pose> output;
    output.reserve(input.size());
    for (auto pose:input) {
        auto delta=pose.p-line.a;
        auto t=std::clamp(dot(delta,axis)/len,0.,1.);
        if (keepSpacing && t>0. && t<1.) {
            auto d=arcs.back()*t;
            auto i=std::clamp<std::ptrdiff_t>(std::lower_bound(arcs.begin(),arcs.end(),d)-arcs.begin(),1,arcs.size()-1);
            auto fraction=arcs[i]>arcs[i-1]?(d-arcs[i-1])/(arcs[i]-arcs[i-1]):0.;
            t=(i-1+fraction)/(arcs.size()-1);
        }
        auto tangent=curveTangent(line.a,line.b,curve,t);
        auto direction=bearing(tangent)-angle;
        auto normal=rotate(line.normal,direction);
        pose.p=bezier(line.a,line.b,curve,t)+normal*dot(delta,line.normal);
        if (orient) pose.angle+=shortest(direction);
        output.push_back(pose);
    }
    return output;
}
}
