#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>
#include <numbers>
#include <optional>

namespace picker::art {
struct Color {
    unsigned r=0,g=0,b=0,a=0;
    bool operator==(Color const&) const=default;
};
struct Tile {unsigned x,y,w,h,palette;};
inline constexpr unsigned maskSize=24;
struct Mask {int key; double width,height; std::array<std::uint32_t,maskSize> rows;};
struct Shape {int key;unsigned palette;double x,y,w,h,angle;};
struct Plan {
    unsigned width=0,height=0;
    std::vector<Color> colors;
    std::vector<Tile> tiles;
    std::vector<Shape> shapes;
    std::vector<int> cells;
    std::size_t pieces() const {return tiles.size()+shapes.size();}
};
inline bool hit(Mask const& mask,double u,double v) {
    return u>=0 && u<1 && v>=0 && v<1 &&
        (mask.rows[unsigned(v*maskSize)]&(1u<<unsigned(u*maskSize)));
}
inline void rectangles(Plan& out) {
    out.tiles.clear();
    std::unordered_map<std::uint64_t,std::size_t> prior;
    for (unsigned y=0;y<out.height;++y) {
        std::unordered_map<std::uint64_t,std::size_t> row;
        for (unsigned x=0;x<out.width;) {
            auto n=x+1;auto c=out.cells[y*out.width+x];
            while (n<out.width && out.cells[y*out.width+n]==c) ++n;
            if (c>=0) {
                auto key=(std::uint64_t(unsigned(c))<<32)|(std::uint64_t(x)<<16)|(n-x);
                if (auto it=prior.find(key);it!=prior.end()) {++out.tiles[it->second].h;row[key]=it->second;}
                else {row[key]=out.tiles.size();out.tiles.push_back({x,y,n-x,1,static_cast<unsigned>(c)});}
            }
            x=n;
        }
        prior=std::move(row);
    }
}
inline void splitLongTiles(Plan& plan,unsigned maxW,unsigned maxH,std::size_t limit=1401) {
    maxW=std::max(1u,maxW);maxH=std::max(1u,maxH);
    std::vector<Tile> split;
    for (auto const& tile:plan.tiles)
        for (unsigned y=0;y<tile.h;y+=maxH) for (unsigned x=0;x<tile.w;x+=maxW) {
            split.push_back({tile.x+x,tile.y+y,std::min(maxW,tile.w-x),std::min(maxH,tile.h-y),tile.palette});
            if (split.size()>=limit) {plan.tiles=std::move(split);return;}
        }
    plan.tiles=std::move(split);
}
inline unsigned distance(Color a,Color b) {
    auto d=[](unsigned x,unsigned y){auto v=int(x)-int(y);return unsigned(v*v);};
    return 2*d(a.r,b.r)+3*d(a.g,b.g)+2*d(a.b,b.b)+3*d(a.a,b.a);
}
inline Plan tile(std::span<unsigned char const> rgba,unsigned w,unsigned h,unsigned resolution,unsigned maxColors) {
    if (!w || !h || w>4096 || h>4096 || rgba.size()!=std::size_t(w)*h*4) return {};
    resolution=std::clamp(resolution,4u,180u);
    maxColors=std::clamp(maxColors,2u,40u);
    Plan out;
    auto step=std::max(1u,(std::max(w,h)+resolution-1)/resolution);
    out.width=(w+step-1)/step;out.height=(h+step-1)/step;
    std::vector<Color> sampled;
    sampled.reserve(out.width*out.height);
    struct Bucket {unsigned count=0;Color sum;};
    std::unordered_map<unsigned,Bucket> histogram;
    for (unsigned y=0;y<h;y+=step) for (unsigned x=0;x<w;x+=step) {
        std::uint64_t r=0,g=0,b=0,a=0,n=0;
        for (unsigned py=y;py<std::min(h,y+step);++py) for (unsigned px=x;px<std::min(w,x+step);++px) {
            auto i=(std::size_t(py)*w+px)*4;
            // The transparent render target stores composited premultiplied RGB.
            r+=rgba[i];g+=rgba[i+1];b+=rgba[i+2];a+=rgba[i+3];++n;
        }
        Color c;
        if (a>=n*24) {
            auto straight=[&](auto col) {return static_cast<unsigned>(std::min<std::uint64_t>(255,(col*255+a/2)/a));};
            c={straight(r),straight(g),straight(b),static_cast<unsigned>((a+n/2)/n)};
            if (step>1) {
                auto ex=std::min(w,x+step),ey=std::min(h,y+step);
                auto best=~0u;
                Color representative=c;
                // Snap to an observed color across a high-contrast edge
                // rather than introducing a fringe made of mixed hues.
                for (unsigned j=0;j<3;++j) for (unsigned i=0;i<3;++i) {
                    auto px=x+(ex-x-1)*i/2,py=y+(ey-y-1)*j/2;
                    auto idx=(std::size_t(py)*w+px)*4;
                    unsigned alpha=rgba[idx+3];
                    if (alpha<80) continue;
                    auto component=[&](unsigned k){return std::min(255u,(rgba[idx+k]*255u+alpha/2)/alpha);};
                    Color p{component(0),component(1),component(2),c.a};
                    auto d=distance(p,c);
                    if (d<best) {best=d;representative=p;}
                }
                if (best!=~0u && best>1500) c=representative;
            }
            auto k=(c.r/24<<12)|(c.g/24<<8)|(c.b/24<<4)|(c.a/24);
            auto& bucket=histogram[k];
            ++bucket.count;bucket.sum.r+=c.r;bucket.sum.g+=c.g;bucket.sum.b+=c.b;bucket.sum.a+=c.a;
        }
        sampled.push_back(c);
    }
    struct Sample {Color c;unsigned n,key;};
    std::vector<Sample> points;
    for (auto const& [key,b]:histogram)
        points.push_back({{b.sum.r/b.count,b.sum.g/b.count,b.sum.b/b.count,b.sum.a/b.count},b.count,key});
    if (points.empty()) return out;
    std::ranges::sort(points,[](auto a,auto b){return a.n!=b.n?a.n>b.n:a.key<b.key;});
    out.colors.push_back(points.front().c);
    std::vector<unsigned> nearest(points.size(),~0u);
    std::vector<double> weights;
    for (auto const& point:points) weights.push_back(std::sqrt(double(point.n)));
    while (out.colors.size()<maxColors && out.colors.size()<points.size()) {
        double best=0.;
        std::size_t winner=0;
        for (std::size_t i=0;i<points.size();++i) {
            nearest[i]=std::min(nearest[i],distance(out.colors.back(),points[i].c));
            auto score=nearest[i]*weights[i];
            if (score>best) {best=score;winner=i;}
        }
        if (!best) break;
        out.colors.push_back(points[winner].c);
    }
    auto closest=[&](Color c) {
        if (!c.a) return -1;
        auto color=std::ranges::min_element(out.colors,{},[&](Color p){return distance(p,c);});
        return static_cast<int>(color-out.colors.begin());
    };
    for (auto c:sampled) out.cells.push_back(closest(c));
    rectangles(out);
    return out;
}

// Replace a monochrome component with a deformed native mask only when it
// covers the same silhouette, does not overlap other colors and saves pieces.
inline void fitMasks(Plan& out,std::span<Mask const> masks,double tolerance,double cellAspect=1.) {
    if (!out.width || !out.height || out.cells.size()!=std::size_t(out.width)*out.height || masks.empty()) return;
    auto original=out.tiles;
    auto cells=out.cells;
    std::vector<int> visited(cells.size(),-1);
    std::vector<unsigned> pieceCount;
    std::vector<std::vector<unsigned>> components;
    auto w=out.width,h=out.height;
    for (unsigned i=0;i<cells.size();++i) {
        if (cells[i]<0 || visited[i]>=0) continue;
        auto k=static_cast<int>(components.size());
        auto& queue=components.emplace_back(1,i);visited[i]=k;
        for (std::size_t j=0;j<queue.size();++j) {
            auto p=queue[j],x=p%w,y=p/w;
            auto add=[&](unsigned next) {
                if (cells[next]==cells[i] && visited[next]<0) {visited[next]=k;queue.push_back(next);}
            };
            if (x) add(p-1);
            if (x+1<w) add(p+1);
            if (y) add(p-w);
            if (y+1<h) add(p+w);
        }
    }
    pieceCount.resize(components.size());
    for (auto tile:original) ++pieceCount[visited[tile.y*w+tile.x]];
    unsigned budget=3600000;
    for (std::size_t component=0;component<components.size();++component) {
        auto const& set=components[component];
        if (set.size()<12 || pieceCount[component]<2) continue;
        double meanX=0,meanY=0,varX=0,varY=0,cov=0;
        for (auto p:set) {meanX+=(p%w+.5)*cellAspect;meanY+=p/w+.5;}
        meanX/=set.size();meanY/=set.size();
        for (auto p:set) {
            auto x=(p%w+.5)*cellAspect-meanX,y=p/w+.5-meanY;
            varX+=x*x;varY+=y*y;cov+=x*y;
        }
        auto pca=.5*std::atan2(2*cov,varX-varY);
        constexpr auto right=std::numbers::pi/2;
        std::array angles{0.,right,2*right,3*right,pca,pca+right,pca+2*right,pca+3*right};
        double best=std::clamp(tolerance,.015,.10)*set.size()+.01;
        std::optional<Shape> selected;
        for (auto angle:angles) {
            auto c=std::cos(angle),s=std::sin(angle);
            double lx=1e8,ly=1e8,hx=-1e8,hy=-1e8;
            for (auto p:set) {
                auto x=(p%w+.5)*cellAspect,y=p/w+.5;
                auto u=c*x+s*y,v=-s*x+c*y;
                lx=std::min(lx,u);hx=std::max(hx,u);ly=std::min(ly,v);hy=std::max(hy,v);
            }
            auto sw=hx-lx+cellAspect,sh=hy-ly+1.;
            if (sw<2. || sh<2.) continue;
            auto u=(lx+hx)*.5,v=(ly+hy)*.5;
            auto cx=u*c-v*s,cy=u*s+v*c;
            auto rx=(std::abs(c)*sw+std::abs(s)*sh)*.5,ry=(std::abs(s)*sw+std::abs(c)*sh)*.5;
            if (cx-rx<-.52*cellAspect || cy-ry<-.52 || cx+rx>(w+.52)*cellAspect || cy+ry>h+.52) continue;
            auto x0=std::clamp(int(std::floor((cx-rx)/cellAspect)),0,int(w));
            auto x1=std::clamp(int(std::ceil((cx+rx)/cellAspect)),0,int(w));
            auto y0=std::clamp(int(std::floor(cy-ry)),0,int(h));
            auto y1=std::clamp(int(std::ceil(cy+ry)),0,int(h));
            auto area=unsigned((x1-x0)*(y1-y0));
            for (auto const& mask:masks) {
                if (area>budget) break;
                budget-=area;
                unsigned extra=0,matched=0;
                bool overlap=false;
                for (int y=y0;y<y1 && !overlap;++y) for (int x=x0;x<x1;++x) {
                    auto dx=(x+.5)*cellAspect-cx,dy=y+.5-cy;
                    if (!hit(mask,.5+(c*dx+s*dy)/sw,.5+(-s*dx+c*dy)/sh)) continue;
                    auto index=y*w+x;
                    if (visited[index]==int(component)) ++matched;
                    else if (cells[index]>=0) {overlap=true;break;}
                    else ++extra;
                }
                auto error=double(set.size()-matched)+extra*1.6;
                if (!overlap && error<best) {
                    best=error;
                    selected=Shape{mask.key,unsigned(cells[set.front()]),cx/cellAspect,cy,sw/cellAspect,sh,
                        -angle*180./std::numbers::pi};
                }
            }
            if (!budget) break;
        }
        if (selected) {
            for (auto p:set) out.cells[p]=-1;
            out.shapes.push_back(*selected);
        }
        if (!budget) break;
    }
    if (!out.shapes.empty()) rectangles(out);
}
}
