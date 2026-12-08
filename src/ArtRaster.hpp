#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace picker::art {
struct Color {
    unsigned r=0,g=0,b=0,a=0;
    bool operator==(Color const&) const=default;
};
struct Tile {unsigned x,y,w,h,palette;};
struct Plan {unsigned width=0,height=0;std::vector<Color> colors;std::vector<Tile> tiles;};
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
    while (out.colors.size()<maxColors && out.colors.size()<points.size()) {
        auto score=[&](Sample const& p) {
            unsigned nearest=~0u;
            for (auto c:out.colors) nearest=std::min(nearest,distance(c,p.c));
            return nearest*std::sqrt(double(p.n));
        };
        auto p=std::ranges::max_element(points,{},score);
        if (score(*p)<=0) break;
        out.colors.push_back(p->c);
    }
    auto closest=[&](Color c) {
        if (!c.a) return -1;
        auto color=std::ranges::min_element(out.colors,{},[&](Color p){return distance(p,c);});
        return static_cast<int>(color-out.colors.begin());
    };
    std::vector<int> cells;
    for (auto c:sampled) cells.push_back(closest(c));
    // Merge identical runs horizontally and vertically. Never cover a
    // transparent cell or a cell of another reconstructed color.
    std::unordered_map<std::uint64_t,std::size_t> prior;
    for (unsigned y=0;y<out.height;++y) {
        std::unordered_map<std::uint64_t,std::size_t> row;
        for (unsigned x=0;x<out.width;) {
            auto n=x+1;auto c=cells[y*out.width+x];
            while (n<out.width && cells[y*out.width+n]==c) ++n;
            if (c>=0) {
                auto key=(std::uint64_t(unsigned(c))<<32)|(std::uint64_t(x)<<16)|(n-x);
                if (auto it=prior.find(key);it!=prior.end()) {++out.tiles[it->second].h;row[key]=it->second;}
                else {row[key]=out.tiles.size();out.tiles.push_back({x,y,n-x,1,static_cast<unsigned>(c)});}
            }
            x=n;
        }
        prior=std::move(row);
    }
    return out;
}
}
