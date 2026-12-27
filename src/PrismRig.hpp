#pragma once
#include "PrismSilhouette.hpp"
#include <optional>

namespace picker::studio::trigger3d {
struct RigPose {
    Vertex position{},rotation{},scale{1.,1.,1.},shear{};
};
struct RigKey {
    double time=0.;RigPose pose;
    Vertex outgoing{},incoming{};
    bool curveOut=false,curveIn=false,smooth=false,locked=false;
    std::optional<std::array<double,2>> marker={};
};
inline Vertex mix(Vertex a,Vertex b,double t) {
    return {std::lerp(a.x,b.x,t),std::lerp(a.y,b.y,t),std::lerp(a.z,b.z,t)};
}
inline RigPose sample(std::span<RigKey const> keys,double time) {
    if (keys.empty()) return {};
    auto upper=std::ranges::upper_bound(keys,time,{},&RigKey::time);
    if (upper==keys.begin()) return upper->pose;
    if (upper==keys.end()) return keys.back().pose;
    auto& a=*(upper-1);auto& b=*upper;
    auto t=std::clamp((time-a.time)/std::max(.001,b.time-a.time),0.,1.);
    if (a.smooth) t=t*t*(3.-2.*t);
    auto position=mix(a.pose.position,b.pose.position,t);
    if (a.curveOut || b.curveIn) {
        auto control=[](Vertex p,Vertex offset){return Vertex{p.x+offset.x,p.y+offset.y,p.z+offset.z};};
        auto c1=a.curveOut?control(a.pose.position,a.outgoing):mix(a.pose.position,b.pose.position,1./3.);
        auto c2=b.curveIn?control(b.pose.position,b.incoming):mix(a.pose.position,b.pose.position,2./3.);
        position=mix(mix(mix(a.pose.position,c1,t),mix(c1,c2,t),t),mix(mix(c1,c2,t),mix(c2,b.pose.position,t),t),t);
    }
    return {position,mix(a.pose.rotation,b.pose.rotation,t),
        mix(a.pose.scale,b.pose.scale,t),mix(a.pose.shear,b.pose.shear,t)};
}
inline Vertex project(Vertex v,double depth,RigPose const& pose) {
    auto sx=std::sin(pose.rotation.x*tau/360.),cx=std::cos(pose.rotation.x*tau/360.);
    auto sy=std::sin(pose.rotation.y*tau/360.),cy=std::cos(pose.rotation.y*tau/360.);
    auto sz=std::sin(pose.rotation.z*tau/360.),cz=std::cos(pose.rotation.z*tau/360.);
    v={v.x*pose.scale.x,v.y*pose.scale.y,v.z*depth*pose.scale.z};
    v={v.x+v.y*pose.shear.x,v.y+v.z*pose.shear.y,v.z+v.x*pose.shear.z};
    v={v.x,v.y*cx-v.z*sx,v.y*sx+v.z*cx};
    v={v.x*cy+v.z*sy,v.y,-v.x*sy+v.z*cy};
    v={v.x*cz-v.y*sz,v.x*sz+v.y*cz,v.z};
    // A bounded fixed viewpoint: positive Z approaches the viewer. Depth
    // offsets affect size without translating the object in the editor plane.
    auto z=v.z+pose.position.z;
    auto zoom=720./std::clamp(720.-z,180.,2880.);
    return {v.x*zoom+pose.position.x,v.y*zoom+pose.position.y,z};
}
inline std::vector<Vertex> project(Extrusion const& mesh,double depth,RigPose const& pose) {
    std::vector<Vertex> out;out.reserve(mesh.vertices.size());
    for (auto v:mesh.vertices) out.push_back(project(v,depth,pose));
    return out;
}
inline std::vector<double> bakeTimes(std::span<RigKey const> keys,unsigned steps,bool loop,double closure) {
    if (keys.empty()) return {};
    auto start=keys.front().time;
    auto total=keys.back().time+(loop && keys.size()>1?closure:0.);
    std::vector<double> times{start};
    if (total<=start) return times;
    for (unsigned i=1;i<steps;++i) times.push_back(std::lerp(start,total,double(i)/steps));
    for (auto const& key:keys) if (key.time>start && key.time<total) times.push_back(key.time);
    for (unsigned i=0;i+1<keys.size();++i) {
        auto const& a=keys[i];auto const& b=keys[i+1];
        if (a.curveOut || b.curveIn || a.smooth)
            for (unsigned j=1;j<8;++j) times.push_back(std::lerp(a.time,b.time,j/8.));
    }
    times.push_back(total);
    std::ranges::sort(times);
    times.erase(std::unique(times.begin(),times.end(),[](double a,double b){return std::abs(a-b)<1.e-6;}),times.end());
    return times;
}
inline double playhead(double time,double start,double end,bool loop) {
    if (end<=start) return start;
    return loop?start+std::fmod(std::max(0.,time-start),end-start):std::clamp(time,start,end);
}
}
