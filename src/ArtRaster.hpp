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
#include <stop_token>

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
inline void splitLongTiles(Plan& plan,unsigned maxW,unsigned maxH) {
    maxW=std::max(1u,maxW);maxH=std::max(1u,maxH);
    std::vector<Tile> split;
    for (auto const& tile:plan.tiles)
        for (unsigned y=0;y<tile.h;y+=maxH) for (unsigned x=0;x<tile.w;x+=maxW) {
            split.push_back({tile.x+x,tile.y+y,std::min(maxW,tile.w-x),std::min(maxH,tile.h-y),tile.palette});
        }
    plan.tiles=std::move(split);
}
inline unsigned distance(Color a,Color b) {
    auto d=[](unsigned x,unsigned y){auto v=int(x)-int(y);return unsigned(v*v);};
    return 2*d(a.r,b.r)+3*d(a.g,b.g)+2*d(a.b,b.b)+3*d(a.a,b.a);
}
inline unsigned colorKey(Color c) {return (c.r<<24)|(c.g<<16)|(c.b<<8)|c.a;}
inline Plan tile(std::span<unsigned char const> rgba,unsigned w,unsigned h,unsigned resolution,unsigned maxColors,
    std::stop_token stop={}) {
    if (!w || !h || w>4096 || h>4096 || rgba.size()!=std::size_t(w)*h*4) return {};
    resolution=std::clamp(resolution,4u,2048u);
    maxColors=std::clamp(maxColors,2u,384u);
    Plan out;
    auto step=std::max(1u,(std::max(w,h)+resolution-1)/resolution);
    out.width=(w+step-1)/step;out.height=(h+step-1)/step;
    std::vector<Color> sampled;
    sampled.reserve(out.width*out.height);
    struct Bucket {unsigned count=0;Color sum;};
    std::unordered_map<unsigned,Bucket> histogram;
    std::unordered_map<unsigned,unsigned> exact;
    bool keepExact=true;
    for (unsigned y=0;y<h;y+=step) {
        if (stop.stop_requested()) return {};
        for (unsigned x=0;x<w;x+=step) {
        std::uint64_t r=0,g=0,b=0,a=0,n=0;
        for (unsigned py=y;py<std::min(h,y+step);++py) for (unsigned px=x;px<std::min(w,x+step);++px) {
            auto i=(std::size_t(py)*w+px)*4;
            // The transparent render target stores composited premultiplied RGB.
            r+=rgba[i];g+=rgba[i+1];b+=rgba[i+2];a+=rgba[i+3];++n;
        }
        Color c;
        if (a>=n*(step==1?1u:12u)) {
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
            if (keepExact && !exact.contains(colorKey(c))) {
                if (out.colors.size()<maxColors) {
                    exact.emplace(colorKey(c),static_cast<unsigned>(out.colors.size()));
                    out.colors.push_back(c);
                } else keepExact=false;
            }
            auto k=(c.r/12<<15)|(c.g/12<<10)|(c.b/12<<5)|(c.a/12);
            auto& bucket=histogram[k];
            ++bucket.count;bucket.sum.r+=c.r;bucket.sum.g+=c.g;bucket.sum.b+=c.b;bucket.sum.a+=c.a;
        }
        sampled.push_back(c);
        }
    }
    if (keepExact) {
        for (auto c:sampled) out.cells.push_back(c.a?static_cast<int>(exact.at(colorKey(c))):-1);
        rectangles(out);return out;
    }
    out.colors.clear();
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
        if (stop.stop_requested()) return {};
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
    std::unordered_map<unsigned,int> assigned;
    auto closest=[&](Color c) {
        if (!c.a) return -1;
        unsigned key=colorKey({c.r&0xFC,c.g&0xFC,c.b&0xFC,c.a&0xFC});
        if (auto it=assigned.find(key);it!=assigned.end()) return it->second;
        auto color=std::ranges::min_element(out.colors,{},[&](Color p){return distance(p,c);});
        auto index=static_cast<int>(color-out.colors.begin());
        assigned.emplace(key,index);return index;
    };
    for (unsigned y=0;y<out.height;++y) {
        if (stop.stop_requested()) return {};
        for (unsigned x=0;x<out.width;++x) out.cells.push_back(closest(sampled[y*out.width+x]));
    }
    rectangles(out);
    return out;
}

// Replace a monochrome component with a deformed native mask only when it
// covers the same silhouette, does not overlap other colors and saves pieces.
inline void fitMasks(Plan& out,std::span<Mask const> masks,double tolerance,double cellAspect=1.,
    std::stop_token stop={}) {
    if (!out.width || !out.height || out.cells.size()!=std::size_t(out.width)*out.height || masks.empty()) return;
    auto original=out.tiles;
    auto cells=out.cells;
    std::vector<int> visited(cells.size(),-1);
    std::vector<unsigned> queue;
    std::vector<unsigned char> starts(cells.size(),0);
    auto w=out.width,h=out.height;
    for (auto t:out.tiles) starts[t.y*w+t.x]=1;
    unsigned budget=6200000;
    int component=0;
    for (unsigned i=0;i<cells.size();++i) {
        if (stop.stop_requested() || budget==0) break;
        if (cells[i]<0 || visited[i]>=0) continue;
        ++component;
        queue.clear();queue.push_back(i);visited[i]=component;
        unsigned pieceCount=0;
        for (std::size_t j=0;j<queue.size();++j) {
            auto p=queue[j],x=p%w,y=p/w;
            pieceCount+=starts[p];
            auto add=[&](unsigned next) {
                if (cells[next]==cells[i] && visited[next]<0) {visited[next]=component;queue.push_back(next);}
            };
            if (x) add(p-1);
            if (x+1<w) add(p+1);
            if (y) add(p-w);
            if (y+1<h) add(p+w);
        }
        auto const& set=queue;
        if (set.size()<12 || pieceCount<2) continue;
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
        double best=std::clamp(tolerance,.001,.10)*set.size()+.01;
        std::optional<Shape> selected;
        Mask const* bestMask=nullptr;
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
                    if (visited[index]==component) ++matched;
                    else if (cells[index]>=0) {overlap=true;break;}
                    else ++extra;
                }
                auto error=double(set.size()-matched)+extra*1.6;
                if (!overlap && error<best) {
                    best=error;
                    selected=Shape{mask.key,unsigned(cells[set.front()]),cx/cellAspect,cy,sw/cellAspect,sh,
                        -angle*180./std::numbers::pi};
                    bestMask=&mask;
                }
            }
            if (!budget) break;
        }
        if (selected) {
            const auto a=-selected->angle*std::numbers::pi/180.,c=std::cos(a),s=std::sin(a);
            for (auto p:set) {
                auto x=(p%w+.5-selected->x)*cellAspect,y=p/w+.5-selected->y;
                if (hit(*bestMask,.5+(c*x+s*y)/(selected->w*cellAspect),.5+(-s*x+c*y)/selected->h))
                    out.cells[p]=-1;
            }
            out.shapes.push_back(*selected);
        }
        if (!budget) break;
    }
    if (!out.shapes.empty()) {
        rectangles(out);
        if (out.pieces()>=original.size()) {out.tiles=std::move(original);out.cells=std::move(cells);out.shapes.clear();}
    }
}

struct Preview { unsigned w=0,h=0;std::vector<unsigned char> rgba; };

inline Preview rasterPreview(Plan const& plan,std::span<Mask const> masks,double aspect,std::stop_token stop={}) {
    Preview pixels;
    if (!plan.width || !plan.height || plan.cells.empty()) return pixels;
    auto k=std::min(1.,768./std::max(plan.width,plan.height));
    pixels.w=std::max(1u,static_cast<unsigned>(std::lround(plan.width*k)));
    pixels.h=std::max(1u,static_cast<unsigned>(std::lround(plan.height*k)));
    auto dx=double(plan.width)/pixels.w,dy=double(plan.height)/pixels.h;
    pixels.rgba.resize(std::size_t(pixels.w)*pixels.h*4);
    auto blend=[&](unsigned x,unsigned y,Color color) {
        auto dst=pixels.rgba.data()+(std::size_t(y)*pixels.w+x)*4;
        unsigned inv=255u-color.a;
        for(unsigned i=0;i<3;++i) dst[i]=static_cast<unsigned char>(
            ((i==0?color.r:i==1?color.g:color.b)*color.a+unsigned(dst[i])*inv+127)/255);
        dst[3]=static_cast<unsigned char>(color.a+(unsigned(dst[3])*inv+127)/255);
    };
    for(unsigned y=0;y<pixels.h;++y) {
        if (stop.stop_requested()) return {};
        for(unsigned x=0;x<pixels.w;++x) {
            auto index=plan.cells[std::min(plan.height-1,unsigned((y+.5)*dy))*plan.width+
                std::min(plan.width-1,unsigned((x+.5)*dx))];
            if(index>=0) blend(x,y,plan.colors[unsigned(index)]);
        }
    }
    for (auto const& shape:plan.shapes) {
        if (stop.stop_requested()) return {};
        auto mask=std::ranges::find(masks,shape.key,&Mask::key);
        if (mask==masks.end()) continue;
        auto a=-shape.angle*std::numbers::pi/180.,c=std::cos(a),s=std::sin(a);
        auto rx=(std::abs(c)*shape.w+std::abs(s)*shape.h/aspect)*.5;
        auto ry=(std::abs(s)*shape.w*aspect+std::abs(c)*shape.h)*.5;
        for (int y=std::max(0,int(std::floor((shape.y-ry)/dy)));y<std::min(int(pixels.h),int(std::ceil((shape.y+ry)/dy)));++y)
            for (int x=std::max(0,int(std::floor((shape.x-rx)/dx)));x<std::min(int(pixels.w),int(std::ceil((shape.x+rx)/dx)));++x) {
                unsigned covered=0;
                for (double oy:{.25,.75}) for (double ox:{.25,.75}) {
                    auto u=((x+ox)*dx-shape.x)*aspect,v=(y+oy)*dy-shape.y;
                    covered+=hit(*mask,.5+(c*u+s*v)/(shape.w*aspect),.5+(-s*u+c*v)/shape.h);
                }
                if (covered) {auto color=plan.colors[shape.palette];color.a=color.a*covered/4;blend(x,y,color);}
            }
    }
    return pixels;
}
}
