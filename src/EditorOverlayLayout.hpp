#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <span>

namespace picker::overlay_layout {
struct Point {float x=0,y=0;};
struct Box {float x=0,y=0,w=0,h=0;};
inline Box bounds(Point at,float w,float h) {return {at.x-w*.5f,at.y-h*.5f,w,h};}
inline bool overlaps(Box a,Box b) {
    return a.x<b.x+b.w && b.x<a.x+a.w && a.y<b.y+b.h && b.y<a.y+a.h;
}
inline bool available(Point at,float w,float h,Point screen,std::span<Box const> obstacles) {
    auto box=bounds(at,w,h);
    return box.x>=3 && box.y>=3 && box.x+box.w<=screen.x-3 && box.y+box.h<=screen.y-3 &&
        std::ranges::none_of(obstacles,[&](Box const& b){return overlaps(box,b);});
}
inline std::optional<Point> nearest(Point wanted,float w,float h,Point screen,std::span<Box const> obstacles) {
    auto minX=w*.5f+3,maxX=screen.x-minX,minY=h*.5f+3,maxY=screen.y-minY;
    if (minX>maxX || minY>maxY) return std::nullopt;
    wanted={std::clamp(wanted.x,minX,maxX),std::clamp(wanted.y,minY,maxY)};
    if (available(wanted,w,h,screen,obstacles)) return wanted;
    float best=std::numeric_limits<float>::infinity();
    std::optional<Point> answer;
    auto consider=[&](Point p) {
        auto d=std::abs(p.x-wanted.x)*1.45f+std::abs(p.y-wanted.y);
        if (d<best && available(p,w,h,screen,obstacles)) {best=d;answer=p;}
    };
    auto grid=std::clamp(std::min(screen.x,screen.y)/85.f,3.5f,9.f);
    // Try exact clearances around native items as well as a screen grid.
    for (auto const& box:obstacles) {
        consider({wanted.x,box.y-h*.5f-.25f});consider({wanted.x,box.y+box.h+h*.5f+.25f});
        consider({box.x-w*.5f-.25f,wanted.y});consider({box.x+box.w+w*.5f+.25f,wanted.y});
    }
    for (auto y=minY;y<=maxY;y+=grid) {
        consider({wanted.x,y});
        for (auto x=minX;x<=maxX;x+=grid) consider({x,y});
        consider({maxX,y});
    }
    return answer;
}
struct Strip {std::array<Point,3> items{};float scale=1.f;bool horizontal=false;};
inline std::optional<Strip> clipboardStrip(Point first,Point screen,float size,float gap,unsigned count,
    std::span<Box const> obstacles) {
    if (!count || count>3) return std::nullopt;
    for (auto horizontal:{false,true}) for (float scale:{1.f,.88f,.76f}) {
        auto side=size*scale,step=side+gap;
        auto extra=(count-1)*step*.5f;
        Point wanted{first.x+(horizontal?extra:0),first.y-(horizontal?0:extra)};
        auto center=nearest(wanted,side+(horizontal?extra*2:0),side+(horizontal?0:extra*2),screen,obstacles);
        if (!center) continue;
        Strip result{{},scale,horizontal};
        for (unsigned i=0;i<count;++i) {
            auto delta=i*step-extra;
            result.items[i]={center->x+(horizontal?delta:0),center->y-(horizontal?0:delta)};
        }
        return result;
    }
    return std::nullopt;
}
inline std::optional<Point> underSidebar(float x,float bottom,float width,float height,Point screen,
    std::span<Box const> obstacles) {
    auto y=bottom-height*.5f-3.f;
    if (available({x,y},width,height,screen,obstacles)) return Point{x,y};
    std::optional<Point> answer;
    for (auto const& box:obstacles) {
        if (box.x>=x+width*.5f || box.x+box.w<=x-width*.5f) continue;
        auto candidate=box.y-height*.5f-.25f;
        if (candidate<y && (!answer || candidate>answer->y) &&
            available({x,candidate},width,height,screen,obstacles)) answer=Point{x,candidate};
    }
    return answer;
}
}
