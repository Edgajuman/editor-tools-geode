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
inline std::vector<Pose> bendObjects(std::span<Pose const> input,ObjectLine line,Curve const& curve,
    bool orient,bool keepSpacing) {
    auto span=line.b-line.a;
    auto len=norm(span);
    if (len<.1) return {};
    auto axis=span*(1./len);
    struct Arc {double t,length;};
    std::vector<Arc> arcs;
    if (keepSpacing) {
        arcs.reserve(130+curve.knots.size()*12);
        arcs.push_back({0.,0.});
        auto previous=line.a;
        for (std::size_t i=0;i<=curve.knots.size();++i) {
            auto c=curvePiece(line.a,line.b,curve,i);
            auto n=std::max(12,static_cast<int>(std::ceil(128.*(c.last-c.first))));
            for (int j=1;j<=n;++j) {
                auto t=double(j)/n;
                auto point=c.at(t);
                arcs.push_back({std::lerp(c.first,c.last,t),arcs.back().length+norm(point-previous)});
                previous=point;
            }
        }
    }
    auto angle=bearing(axis);
    std::vector<Pose> output;
    output.reserve(input.size());
    for (auto pose:input) {
        auto delta=pose.p-line.a;
        auto t=std::clamp(dot(delta,axis)/len,0.,1.);
        if (keepSpacing && t>0. && t<1.) {
            auto d=arcs.back().length*t;
            auto it=std::lower_bound(arcs.begin()+1,arcs.end(),d,[](auto const& a,double length){return a.length<length;});
            if (it==arcs.end()) --it;
            auto const& previous=*(it-1);
            auto reach=it->length-previous.length;
            if (reach>1.e-9) t=std::lerp(previous.t,it->t,(d-previous.length)/reach);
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

inline std::vector<Anchor> sampleCurve(Vec a,Vec b,Curve const& curve,double spacing,bool tangent) {
    if (!valid(Pose{a,0,1,1}) || !valid(Pose{b,0,1,1}) || !std::isfinite(spacing) || spacing<1.) return {};
    std::vector<std::pair<double,Vec>> arc{{0.,a}};
    Vec previous=a;
    double length=0.;
    for (std::size_t i=0;i<=curve.knots.size();++i) {
        auto piece=curvePiece(a,b,curve,i);
        auto bend=std::max(norm(piece.p-lerp(piece.a,piece.b,1./3.)),norm(piece.q-lerp(piece.a,piece.b,2./3.)));
        auto steps=std::clamp(24+static_cast<int>(std::sqrt(bend)*2.),24,256);
        for (int j=1;j<=steps;++j) {
            auto point=piece.at(double(j)/steps);
            length+=norm(point-previous);
            arc.push_back({length,point});
            previous=point;
        }
    }
    if (length<1.) return {};
    auto count=std::clamp(static_cast<unsigned>(std::ceil(length/spacing)),1u,1200u);
    auto baseline=bearing(curveTangent(a,b,curve,0.));
    std::vector<Anchor> result;
    result.reserve(count+1);
    for (unsigned i=0;i<=count;++i) {
        auto distance=length*double(i)/count;
        auto it=std::lower_bound(arc.begin()+1,arc.end(),distance,[](auto const& point,double d){return point.first<d;});
        if (it==arc.end()) it=arc.end()-1;
        auto const& left=*(it-1);
        auto span=it->first-left.first;
        auto t=span>.000001?std::clamp((distance-left.first)/span,0.,1.):1.;
        auto point=lerp(left.second,it->second,t);
        auto phase=length>0.?distance/length:0.;
        auto angle=tangent?shortest(bearing(curveTangent(a,b,curve,phase))-baseline):0.;
        result.push_back({point,angle});
    }
    return result;
}
}
