#pragma once
#include "Trigger3DModel.hpp"
#include <cstdint>
#include <map>
#include <span>
#include <tuple>
#include <vector>

namespace picker::studio::trigger3d {
inline constexpr unsigned noSourceColor=0x1000000;
struct Face {std::array<unsigned,4> ids;unsigned material;unsigned sourceColor=noSourceColor;};
struct Extrusion {std::vector<Vertex> vertices;std::vector<Face> faces;};

inline Extrusion extrude(std::span<unsigned char const> filled,int w,int h,double width,double height,
                         std::span<unsigned const> colors={}) {
    Extrusion out;
    if (w<1 || h<1 || w>96 || h>96 || filled.size()!=std::size_t(w)*h ||
        !std::isfinite(width+height) || width<=0. || height<=0.) return out;
    std::map<std::tuple<int,int,int>,unsigned> ids;
    auto id=[&](int x,int y,int z) {
        auto [it,add]=ids.try_emplace({x,y,z},unsigned(out.vertices.size()));
        if (add) out.vertices.push_back({(double(x)/w-.5)*width,(double(y)/h-.5)*height,z?.5:-.5});
        return it->second;
    };
    if (colors.size()!=filled.size()) colors={};
    auto color=[&](int x,int y){return colors.empty()?noSourceColor:colors[y*w+x];};
    auto bin=[](unsigned rgb){return rgb & 0xc0c0c0;};
    auto add=[&](unsigned a,unsigned b,unsigned c,unsigned d,unsigned material,unsigned rgb) {out.faces.push_back({{a,b,c,d},material,rgb});};
    auto at=[&](int x,int y) {return x>=0 && y>=0 && x<w && y<h && filled[y*w+x]!=0;};
    std::vector<unsigned char> front(filled.begin(),filled.end());
    for (int y=0;y<h;++y) for (int x=0;x<w;++x) {
        if (!front[y*w+x]) continue;
        int r=x+1,t=y+1;
        auto same=[&](int j,int k){return front[k*w+j] && bin(color(j,k))==bin(color(x,y));};
        for (;r<w && same(r,y);++r) {}
        for (;t<h;++t) {
            bool row=true;
            for (int j=x;j<r;++j) if (!same(j,t)) {row=false;break;}
            if (!row) break;
        }
        unsigned rgb=noSourceColor;
        if (!colors.empty()) {
            unsigned sums[3]{};
            for (int k=y;k<t;++k) for (int j=x;j<r;++j) {
                auto c=color(j,k);
                for (unsigned n=0;n<3;++n) sums[n]+=(c>>(n*8))&255;
            }
            rgb=0;
            for (unsigned n=0;n<3;++n) rgb|=(sums[n]/unsigned((r-x)*(t-y)))<<(n*8);
        }
        for (int j=y;j<t;++j) std::fill(front.begin()+j*w+x,front.begin()+j*w+r,0);
        add(id(x,y,1),id(r,y,1),id(x,t,1),id(r,t,1),1,rgb);
        add(id(x,y,0),id(x,t,0),id(r,y,0),id(r,t,0),0,rgb);
    }
    for (int y=0;y<=h;++y) for (int x=0;x<w;) {
        auto side=[&](int u){return int(at(u,y-1))-int(at(u,y));};
        int q=side(x),r=x+1;
        if (q) {
            auto j=q>0?y-1:y;
            auto rgb=color(x,j);
            for (;r<w && side(r)==q && bin(color(r,j))==bin(rgb);++r) {}
            if (q>0) add(id(x,y,0),id(x,y,1),id(r,y,0),id(r,y,1),3,rgb);
            else add(id(x,y,0),id(r,y,0),id(x,y,1),id(r,y,1),2,rgb);
        }
        x=r;
    }
    for (int x=0;x<=w;++x) for (int y=0;y<h;) {
        auto side=[&](int v){return int(at(x-1,v))-int(at(x,v));};
        int q=side(y),t=y+1;
        if (q) {
            auto j=q>0?x-1:x;
            auto rgb=color(j,y);
            for (;t<h && side(t)==q && bin(color(j,t))==bin(rgb);++t) {}
            if (q>0) add(id(x,y,0),id(x,t,0),id(x,y,1),id(x,t,1),5,rgb);
            else add(id(x,y,0),id(x,y,1),id(x,t,0),id(x,t,1),4,rgb);
        }
        y=t;
    }
    return out;
}

inline Extrusion alphaSilhouette(std::span<unsigned char const> rgba,unsigned w,unsigned h,unsigned cells,double width,double height,bool sourceColors=false) {
    if (!w || !h || w>4096 || h>4096 || rgba.size()!=std::size_t(w)*h*4) return {};
    double scale=std::min(1.,double(std::clamp(cells,8u,96u))/std::max(w,h));
    int cols=std::max(1,int(std::lround(w*scale))),rows=std::max(1,int(std::lround(h*scale)));
    std::vector<unsigned> ink(cols*rows),total(cols*rows);
    std::vector<std::array<unsigned,3>> premult(sourceColors?cols*rows:0);
    for (unsigned y=0;y<h;++y) for (unsigned x=0;x<w;++x) {
        auto i=(y*rows/h)*cols+(x*cols/w);
        auto p=(std::size_t(y)*w+x)*4;
        ink[i]+=rgba[p+3];++total[i];
        if (sourceColors) for (unsigned n=0;n<3;++n) premult[i][n]+=rgba[p+n];
    }
    std::vector<unsigned char> filled(cols*rows);
    std::vector<unsigned> colors(sourceColors?cols*rows:0);
    for (unsigned i=0;i<filled.size();++i) {
        filled[i]=total[i] && ink[i]>=total[i]*96;
        if (sourceColors && filled[i])
            for (unsigned n=0;n<3;++n) colors[i]|=unsigned(std::clamp(std::lround(255.*premult[i][n]/ink[i]),0L,255L))<<((2-n)*8);
    }
    return extrude(filled,cols,rows,width,height,colors);
}

inline std::vector<Vertex> project(Extrusion const& mesh,double depth,double phase) {
    auto a=phase*tau,c=std::cos(a),s=std::sin(a);
    constexpr double lift=.37,tilt=.929031754;
    std::vector<Vertex> out;out.reserve(mesh.vertices.size());
    for (auto p:mesh.vertices) {
        auto z=p.z*depth, x=p.x*c+z*s, rz=z*c-p.x*s;
        out.push_back({x,p.y*tilt-rz*lift,rz*tilt+p.y*lift});
    }
    return out;
}
inline std::vector<unsigned> visibleFaces(Extrusion const& mesh,std::span<Vertex const> pose) {
    std::vector<unsigned> out;out.reserve(mesh.faces.size());
    for (unsigned j=0;j<mesh.faces.size();++j) {
        auto const& f=mesh.faces[j].ids;
        auto a=pose[f[0]],b=pose[f[1]],c=pose[f[2]];
        if ((b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x)>1.e-5) out.push_back(j);
    }
    auto z=[&](unsigned id) {
        double sum=0;
        for (auto i:mesh.faces[id].ids) sum+=pose[i].z;
        return sum;
    };
    std::stable_sort(out.begin(),out.end(),[&](unsigned a,unsigned b){return z(a)<z(b);});
    return out;
}
}
