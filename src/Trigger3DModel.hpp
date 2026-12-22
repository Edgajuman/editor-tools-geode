#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace picker::studio::trigger3d {
struct Pose {
    double x = 0.;
    double y = 0.;
    double rotation = 0.;
    double scaleX = 1.;
    double scaleY = 1.;
};
struct Point { double x = 0.; double y = 0.; };
enum class Mode { Yaw, Pitch, Spin, Prism };
inline constexpr double tau=6.28318530717958647692;
inline double flatScale(double phase,double minimum=.08) {
    return std::max(std::clamp(minimum,.01,1.),std::abs(std::cos(phase*tau)));
}
struct Vertex {double x,y,z;};
using Mesh=std::array<Vertex,8>;
inline constexpr std::array<std::array<unsigned,4>,6> faces{{
    {{0,2,1,3}},{{4,5,6,7}},{{0,1,4,5}},{{2,6,3,7}},{{0,4,2,6}},{{1,3,5,7}}
}};
inline Mesh prism(double width,double height,double depth,double phase) {
    Mesh out{};
    auto a=phase*tau,c=std::cos(a),s=std::sin(a);
    constexpr double lift=.37, tilt=.929031754;
    for (unsigned i=0;i<8;++i) {
        auto x=(i&1?1:-1)*width*.5, y=(i&2?1:-1)*height*.5,z=(i&4?1:-1)*depth*.5;
        auto rotX=x*c+z*s,rotZ=z*c-x*s;
        out[i]={rotX,y*tilt-rotZ*lift,rotZ*tilt+y*lift};
    }
    return out;
}
inline double winding(Mesh const& mesh,std::array<unsigned,4> const& face) {
    auto a=mesh[face[0]],b=mesh[face[1]],c=mesh[face[2]];
    return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
}
inline Pose project(Pose source, Point pivot, double depth, double progress,
    double turns, Mode mode, double thickness = .08) {
    auto angle = progress * turns * tau;
    auto x = source.x - pivot.x;
    auto y = source.y - pivot.y;
    auto c = std::cos(angle);
    auto s = std::sin(angle);
    auto amount = std::clamp(thickness, .01, 1.);
    Pose out = source;
    if (mode == Mode::Yaw || mode == Mode::Prism) {
        out.x = pivot.x + x * c + depth * s;
        out.scaleX = source.scaleX * std::max(amount, std::abs(c));
    } else if (mode == Mode::Pitch) {
        out.y = pivot.y + y * c + depth * s;
        out.scaleY = source.scaleY * std::max(amount, std::abs(c));
    } else {
        out.x = pivot.x + x * c + y * s;
        out.y = pivot.y - x * s + y * c;
        out.rotation += angle * 180. / 3.14159265358979323846;
    }
    return out;
}
}
