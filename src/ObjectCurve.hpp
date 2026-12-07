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
    struct Sample {double length,t;Vec point;};
    std::vector<Sample> arc{{0.,0.,a}};
    Vec previous=a;
    double length=0.;
    for (std::size_t i=0;i<=curve.knots.size();++i) {
        auto piece=curvePiece(a,b,curve,i);
        auto bend=std::max(norm(piece.p-lerp(piece.a,piece.b,1./3.)),norm(piece.q-lerp(piece.a,piece.b,2./3.)));
        auto steps=std::clamp(24+static_cast<int>(std::sqrt(bend)*2.),24,256);
        for (int j=1;j<=steps;++j) {
            auto t=double(j)/steps;
            auto point=piece.at(t);
            length+=norm(point-previous);
            arc.push_back({length,std::lerp(piece.first,piece.last,t),point});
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
        auto it=std::lower_bound(arc.begin()+1,arc.end(),distance,[](auto const& point,double d){return point.length<d;});
        if (it==arc.end()) it=arc.end()-1;
        auto const& left=*(it-1);
        auto span=it->length-left.length;
        auto t=span>.000001?std::clamp((distance-left.length)/span,0.,1.):1.;
        auto point=lerp(left.point,it->point,t);
        auto phase=std::lerp(left.t,it->t,t);
        auto angle=tangent?shortest(bearing(curveTangent(a,b,curve,phase))-baseline):0.;
        result.push_back({point,angle});
    }
    return result;
}

struct RibbonStamp {Vec center;double angle,length,thickness;};
inline std::vector<RibbonStamp> curveRibbon(Vec a,Vec b,Curve const& curve,double thickness,unsigned quality) {
    if (thickness<=0. || !std::isfinite(thickness)) return {};
    auto q=std::clamp(quality,1u,100u)/100.;
    auto error=std::lerp(std::max(.7,thickness*.8),.14,q*q);
    auto turnLimit=std::lerp(42.,7.,q*q);
    auto maxLength=std::lerp(70.,18.,q);
    constexpr std::size_t maxPieces=1200;
    std::vector<Vec> points{a};
    auto flatten=[&](auto&& self,Cubic const& c,double l,double r,unsigned depth)->bool {
        auto from=c.at(l),to=c.at(r);
        auto chord=to-from;
        auto length=norm(chord);
        auto m=(l+r)*.5;
        auto deviation=std::max({distanceToSegment(c.at(std::lerp(l,r,.25)),from,to),
            distanceToSegment(c.at(m),from,to),distanceToSegment(c.at(std::lerp(l,r,.75)),from,to)});
        auto angle=bearing(chord);
        auto turn=std::max(std::abs(shortest(bearing(c.at(std::lerp(l,r,.12))-from)-angle)),
            std::abs(shortest(bearing(to-c.at(std::lerp(l,r,.88)))-angle)));
        if (depth<13 && (length>maxLength || deviation>error || (length>.25 && turn>turnLimit))) {
            return self(self,c,l,m,depth+1) && self(self,c,m,r,depth+1);
        }
        if (length>.005) points.push_back(to);
        return points.size()<=maxPieces+1;
    };
    for (std::size_t i=0;i<=curve.knots.size();++i)
        if (!flatten(flatten,curvePiece(a,b,curve,i),0.,1.,0)) return {};
    std::vector<RibbonStamp> result;
    for (std::size_t i=1;i<points.size();++i) {
        auto from=points[i-1],to=points[i],delta=to-from;
        auto length=norm(delta);
        if (length<.005) continue;
        auto angle=bearing(delta);
        auto seam=[&](Vec neighbor) {return std::min(85.,std::abs(shortest(bearing(neighbor)-angle)));};
        auto left=i>1?seam(from-points[i-2]):0.;
        auto right=i+1<points.size()?seam(points[i+1]-to):0.;
        auto width=thickness*(1.-.20*std::max(left,right)/85.);
        auto overlap=[&](double degrees) {
            return std::min(width*.65,(width*.5)*std::tan(degrees*std::numbers::pi/360.)+.12);
        };
        auto before=i>1?overlap(left):0.;
        auto after=i+1<points.size()?overlap(right):0.;
        result.push_back({(from+to)*.5+delta*((after-before)*.5/length),angle,length+before+after,width});
    }
    return result;
}
}
