#pragma once

#include "MotionCraft.hpp"

namespace picker::studio {
using namespace geode::prelude;
using namespace picker::timeline;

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
