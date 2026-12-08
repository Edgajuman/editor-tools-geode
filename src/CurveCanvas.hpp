#pragma once

#include "MotionCraft.hpp"

namespace picker::studio {
using namespace geode::prelude;
using namespace picker::timeline;

inline void anchorCurveControls(CCMenu* menu,CCNode* canvas,CCPoint point,float toolbarHeight) {
    auto screen=CCDirector::sharedDirector()->getWinSize();
    auto anchor=canvas->convertToWorldSpace(point);
    if (anchor.x<0 || anchor.x>screen.width || anchor.y<0 || anchor.y>screen.height) {
        menu->setVisible(false);return;
    }
    std::array<CCNode*,12> buttons{};
    unsigned count=0;
    auto children=menu->getChildren();
    for (unsigned i=0;children && i<children->count() && count<buttons.size();++i) {
        auto button=static_cast<CCNode*>(children->objectAtIndex(i));
        if (button->isVisible()) buttons[count++]=button;
    }
    if (!count) return;
    auto parent=menu->getParent();
    if (!parent) return;
    // CCMenu has a window-sized anchor by default. When inverse-scaled on
    // the editor canvas, that anchor moves the entire row away from its point.
    menu->ignoreAnchorPointForPosition(false);
    menu->setAnchorPoint({0,0});
    menu->setContentSize({0,0});
    auto origin=parent->convertToWorldSpace({0,0});
    auto unit=parent->convertToWorldSpace({1,0});
    auto scale=std::max(.015f,std::hypot(unit.x-origin.x,unit.y-origin.y));
    menu->setRotation(std::atan2(unit.y-origin.y,unit.x-origin.x)*180.f/std::numbers::pi_v<float>);
    constexpr float pitch=20.f,edge=12.f;
    auto x=std::clamp(anchor.x,edge,std::max(edge,screen.width-edge));
    auto side=std::min(x,screen.width-x);
    auto columns=std::min(count,static_cast<unsigned>(std::max(1.f,1.f+std::floor((side-edge)*2.f/pitch))));
    // At the edge keep the arrow centered on its point. Use more rows or
    // shrink the tray uniformly instead of sliding it to another point.
    auto rows=(count+columns-1)/columns;
    auto low=std::max(12.f,toolbarHeight+9.f),high=screen.height-16.f;
    auto topRoom=high-anchor.y,bottomRoom=anchor.y-low;
    auto above=bottomRoom<28.f+(rows-1)*pitch && topRoom>bottomRoom;
    auto room=std::max(12.f,above?topRoom:bottomRoom);
    auto compact=std::clamp(room/(20.f+(rows-1)*pitch),.65f,1.f);
    auto sign=above?1.f:-1.f;
    for (unsigned i=0;i<count;++i) {
        auto row=i/columns,col=i%columns;
        auto inRow=std::min(columns,count-row*columns);
        buttons[i]->setPosition({(float(col)-float(inRow-1)*.5f)*pitch,sign*float(row)*pitch});
    }
    menu->setPosition(parent->convertToNodeSpace({x,anchor.y+sign*20.f*compact}));
    menu->setScale(compact/scale);
}
inline Vec curveControlPoint(Vec a,Vec b,Curve const& curve,CurveHit const& hit) {
    if (hit.part==CurvePart::Knot && hit.index<curve.knots.size()) return knotPoint(a,b,curve.knots[hit.index]);
    auto piece=curvePiece(a,b,curve,std::min(hit.index,curve.knots.size()));
    if (hit.part==CurvePart::In) return piece.q;
    if (hit.part==CurvePart::Out) return piece.p;
    return piece.at(hit.t);
}

inline void drawCurve(CCDrawNode* node,Vec a,Vec b,Curve const& curve,float zoom,
    ccColor4F color,bool handles) {
    auto point=[](Vec p){return CCPoint{float(p.x),float(p.y)};};
    auto shadow=ccc4f(.08f,.07f,.13f,.91f);
    auto green=ccc4f(.44f,1.f,.82f,.96f);
    auto joint=ccc4f(1.f,.78f,.43f,1.f);
    zoom=std::clamp(zoom,.08f,12.f);
    for (std::size_t i=0;i<=curve.knots.size();++i) {
        auto c=curvePiece(a,b,curve,i);
        auto bend=std::max(norm(c.p-lerp(c.a,c.b,1./3.)),norm(c.q-lerp(c.a,c.b,2./3.)));
        auto steps=bend<.03?1:std::clamp(8+static_cast<int>(std::sqrt(bend)*1.3),8,44);
        auto previous=c.a;
        for (int j=1;j<=steps;++j) {
            auto next=c.at(double(j)/steps);
            node->drawSegment(point(previous),point(next),1.48f/zoom,shadow);
            node->drawSegment(point(previous),point(next),.77f/zoom,color);
            previous=next;
        }
        if (!handles) continue;
        node->drawSegment(point(c.a),point(c.p),.48f/zoom,green);
        node->drawSegment(point(c.b),point(c.q),.48f/zoom,green);
        for (auto p:{c.p,c.q}) {
            node->drawDot(point(p),4.1f/zoom,shadow);
            node->drawDot(point(p),2.85f/zoom,green);
        }
        if (i) {
            node->drawDot(point(c.a),5.f/zoom,shadow);
            node->drawDot(point(c.a),3.6f/zoom,joint);
        }
    }
}
}
