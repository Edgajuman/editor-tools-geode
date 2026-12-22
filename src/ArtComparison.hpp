#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <stop_token>
#include <vector>

namespace picker::art::comparison {
struct Pixels {
    std::span<unsigned char const> rgba;
    unsigned width,height;
    bool topDown=false,straight=false;
    bool valid() const {
        return width && height && width<=4096 && height<=4096 && rgba.size()==std::size_t(width)*height*4;
    }
    std::array<double,4> point(unsigned x,unsigned y) const {
        auto row=topDown?y:height-1-y;
        auto p=rgba.data()+(std::size_t(row)*width+x)*4;
        double a=p[3]/255.,m=straight?a:1.;
        return {p[0]*m/255.,p[1]*m/255.,p[2]*m/255.,a};
    }
    std::array<double,4> at(double x,double y) const {
        x=std::clamp(x*width-.5,0.,double(width-1));y=std::clamp(y*height-.5,0.,double(height-1));
        unsigned l=unsigned(x),b=unsigned(y),r=std::min(l+1,width-1),t=std::min(b+1,height-1);
        auto a=point(l,b),u=point(r,b),v=point(l,t),z=point(r,t);
        for (unsigned i=0;i<4;++i) a[i]=std::lerp(std::lerp(a[i],u[i],x-l),std::lerp(v[i],z[i],x-l),y-b);
        return a;
    }
};
struct Difference {
    std::vector<unsigned char> rgba;
    unsigned width=0,height=0;
    double changed=0,mean=0;
};
inline Difference compare(Pixels a,Pixels b,std::stop_token stop={}) {
    Difference out;
    if (!a.valid() || !b.valid()) return out;
    auto ratio=std::min(1.,512./std::max(a.width,a.height));
    auto w=std::max(1u,unsigned(std::lround(a.width*ratio))),h=std::max(1u,unsigned(std::lround(a.height*ratio)));
    out.width=w;out.height=h;out.rgba.resize(std::size_t(w)*h*4);
    unsigned visible=0,changed=0;
    double total=0.;
    for (unsigned y=0;y<h;++y) {
        if (stop.stop_requested()) return {};
        for (unsigned x=0;x<w;++x) {
            auto p=a.at((x+.5)/w,(y+.5)/h),q=b.at((x+.5)/w,(y+.5)/h);
            if (std::max(p[3],q[3])<.035) continue;
            double diff=0.;
            // Compare over both black and white so alpha holes cannot disappear
            // from the map just because their RGB matches the checkerboard.
            for (unsigned k=0;k<3;++k)
                diff+=std::max(std::abs(p[k]-q[k]),std::abs(p[k]-q[k]+q[3]-p[3]))/3.;
            ++visible;changed+=diff>.075;total+=diff;
            auto index=(std::size_t(y)*w+x)*4;
            auto heat=std::clamp(diff*2.1,0.,1.);
            out.rgba[index]=static_cast<unsigned char>(std::lround(std::lerp(28.,255.,heat)));
            out.rgba[index+1]=static_cast<unsigned char>(std::lround(std::lerp(103.,65.,heat)));
            out.rgba[index+2]=static_cast<unsigned char>(std::lround(std::lerp(143.,30.,heat)));
            out.rgba[index+3]=255;
        }
    }
    if (visible) {out.changed=100.*changed/visible;out.mean=100.*total/visible;}
    return out;
}
}
