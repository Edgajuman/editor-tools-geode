#pragma once

#include <Geode/Geode.hpp>
#include <cmath>
#include <initializer_list>
#include <numbers>

namespace picker::glyphs {
using namespace geode::prelude;
enum class Icon { Dropper, Optimize, Keyframe, Physics, Object, Pattern, Rhythm, Inspect, Template, Bend,
    Ribbon, Reference, PackX, Batch, Onion, Layers, PackY, Workspace, Lock, Unlock, Play, Pause, Stop,
    Previous, Next, Gear, ZoomIn, ZoomOut, Record, Preview, Eye, Remove, Detach, ThreeD };

inline void paint(CCDrawNode* art,Icon icon,CCPoint center,float size,ccColor4F ink,ccColor4F accent) {
    auto p=[&](float x,float y) {return CCPoint{center.x+x*size,center.y+y*size};};
    auto line=[&](float x,float y,float a,float b,float sw=.061f) {
        art->drawSegment(p(x,y),p(a,b),size*sw*.5f,ink);
    };
    auto trace=[&](std::initializer_list<CCPoint> verts) {
        if (verts.size()<2) return;
        for (auto a=verts.begin(),b=a+1;b!=verts.end();++a,++b) line(a->x,a->y,b->x,b->y);
    };
    auto dot=[&](float x,float y,float radius=.09f) {art->drawDot(p(x,y),size*radius,accent);};
    auto rect=[&](float x,float y,float w,float h) {trace({{x,y},{x+w,y},{x+w,y+h},{x,y+h},{x,y}});};
    auto fill=[&](std::initializer_list<CCPoint> vertices,ccColor4F color) {
        CCPoint shape[40];
        if (vertices.size()>40) return;
        unsigned i=0;
        for (auto q:vertices) shape[i++]=p(q.x,q.y);
        art->drawPolygon(shape,i,color,0,color);
    };
    auto ring=[&](float x,float y,float radius,ccColor4F color,float width=.055f) {
        auto angle=0.f;
        auto at=[&](float a){return p(x+radius*std::cos(a),y+radius*std::sin(a));};
        for (unsigned i=0;i<20;++i) {
            auto next=std::numbers::pi_v<float>*float(i+1)/10.f;
            art->drawSegment(at(angle),at(next),size*width*.5f,color);
            angle=next;
        }
    };
    auto dial=[&](float y,float x) {line(-.40f,y,.40f,y);dot(x,y,.09f);};
    switch (icon) {
        case Icon::Workspace:
            rect(-.41f,-.35f,.82f,.70f);line(-.41f,.16f,.41f,.16f);
            for (float x:{-.26f,.03f}) for (float y:{-.23f,-.04f}) dot(x,y,.049f);
            line(.13f,-.22f,.29f,-.22f);line(.13f,-.04f,.29f,-.04f);break;
        case Icon::Dropper: trace({{-.39f,-.35f},{-.29f,-.08f},{.18f,.39f},{.39f,.18f},{-.08f,-.29f},{-.39f,-.35f}});
            line(-.05f,.18f,.18f,-.05f);dot(-.35f,-.31f,.065f);break;
        case Icon::Optimize: rect(-.39f,-.38f,.78f,.76f);trace({{-.25f,.24f},{.22f,-.23f},{-.01f,-.23f}});
            line(.22f,-.23f,.22f,0);break;
        case Icon::Keyframe: trace({{-.38f,0},{0,.39f},{.38f,0},{0,-.39f},{-.38f,0}});dot(0,0);break;
        case Icon::Physics: line(-.41f,-.36f,.41f,-.36f);trace({{-.39f,.31f},{-.08f,-.31f},{.16f,.01f},{.37f,-.28f}});dot(-.39f,.31f);break;
        case Icon::Object: trace({{0,.42f},{.37f,.20f},{.37f,-.21f},{0,-.43f},{-.37f,-.21f},{-.37f,.20f},{0,.42f}});
            trace({{-.37f,.20f},{0,-.01f},{.37f,.20f}});line(0,-.01f,0,-.43f);break;
        case Icon::Pattern: for (float x:{-.34f,0.f,.34f}) for (float y:{-.30f,0.f,.30f}) dot(x,y,.062f);break;
        case Icon::Rhythm: line(-.36f,-.13f,-.36f,.13f);line(-.18f,-.28f,-.18f,.28f);line(0,-.42f,0,.42f);
            line(.18f,-.27f,.18f,.27f);line(.36f,-.13f,.36f,.13f);break;
        case Icon::Inspect: ring(-.08f,.08f,.24f,ink);line(.10f,-.10f,.36f,-.36f,.085f);break;
        case Icon::Template: rect(-.29f,-.38f,.64f,.70f);trace({{-.38f,-.22f},{-.38f,.42f},{.23f,.42f}});
            line(-.14f,.07f,.18f,.07f);line(-.14f,-.10f,.18f,-.10f);break;
        case Icon::Bend: trace({{-.40f,-.27f},{-.26f,.02f},{-.11f,.23f},{.10f,.23f},{.25f,.02f},{.40f,-.25f}});
            dot(-.40f,-.27f);dot(.40f,-.25f);dot(0,.23f,.078f);break;
        case Icon::Ribbon: trace({{-.40f,-.26f},{-.21f,.19f},{-.04f,.32f},{.15f,.16f},{.39f,-.24f}});dot(-.40f,-.26f);dot(.39f,-.24f);break;
        case Icon::Reference: rect(-.40f,-.34f,.80f,.67f);trace({{-.34f,-.21f},{-.14f,.04f},{.08f,-.13f},{.26f,.06f},{.40f,-.09f}});dot(.18f,.18f,.069f);break;
        case Icon::PackX: case Icon::PackY:
            if (icon==Icon::PackX) {rect(-.41f,-.22f,.23f,.44f);rect(.18f,-.22f,.23f,.44f);line(-.055f,-.34f,-.055f,.34f);line(.055f,-.34f,.055f,.34f);}
            else {rect(-.22f,-.41f,.44f,.23f);rect(-.22f,.18f,.44f,.23f);line(-.34f,-.055f,.34f,-.055f);line(-.34f,.055f,.34f,.055f);}
            break;
        case Icon::Batch: rect(-.38f,-.33f,.76f,.66f);line(-.38f,.12f,.38f,.12f);line(-.11f,.12f,-.11f,-.33f);dot(-.25f,-.08f,.06f);dot(.11f,-.08f,.06f);break;
        case Icon::Onion: dial(.25f,-.12f);dial(0,.20f);dial(-.25f,-.22f);break;
        case Icon::Layers: trace({{-.40f,.13f},{0,.36f},{.40f,.13f},{0,-.09f},{-.40f,.13f}});
            trace({{-.40f,-.07f},{0,-.29f},{.40f,-.07f}});break;
        case Icon::Lock: case Icon::Unlock: rect(-.31f,-.36f,.62f,.46f);
            trace({{-.19f,.10f},{-.19f,.34f},{-.09f,.43f},{.13f,.43f},{.21f,.34f},{.21f,icon==Icon::Unlock?.23f:.10f}});
            dot(0,-.14f,.067f);break;
        case Icon::Play: fill({{-.22f,-.35f},{.37f,0},{-.22f,.35f}},ink);break;
        case Icon::Pause: line(-.16f,-.28f,-.16f,.28f,.12f);line(.16f,-.28f,.16f,.28f,.12f);break;
        case Icon::Stop: fill({{-.28f,-.28f},{.28f,-.28f},{.28f,.28f},{-.28f,.28f}},ink);break;
        case Icon::Previous: case Icon::Next: {
            float direction=icon==Icon::Next?1.f:-1.f;
            fill({{-.30f*direction,-.28f},{.18f*direction,0},{-.30f*direction,.28f}},ink);
            line(.30f*direction,-.29f,.30f*direction,.29f,.076f);
            break;
        }
        case Icon::Gear: {
            ring(0,0,.285f,ink,.072f);
            ring(0,0,.115f,accent,.06f);
            for (unsigned i=0;i<8;++i) {
                auto a=std::numbers::pi_v<float>*float(i)/4.f;
                line(.28f*std::cos(a),.28f*std::sin(a),.397f*std::cos(a),.397f*std::sin(a),.10f);
            }
            break;
        }
        case Icon::ZoomIn: case Icon::ZoomOut: ring(-.07f,.07f,.24f,ink);line(.10f,-.10f,.35f,-.35f,.078f);
            line(-.21f,.07f,.07f,.07f);if (icon==Icon::ZoomIn) line(-.07f,-.07f,-.07f,.21f);break;
        case Icon::Record: ring(0,0,.34f,ink);dot(0,0,.19f);break;
        case Icon::Preview: rect(-.40f,-.32f,.80f,.64f);fill({{-.12f,-.19f},{.22f,0},{-.12f,.19f}},accent);break;
        case Icon::Eye:
            trace({{-.46f,0},{-.28f,.18f},{0,.25f},{.28f,.18f},{.46f,0},{.28f,-.18f},{0,-.25f},{-.28f,-.18f},{-.46f,0}});
            dot(0,0,.115f);break;
        case Icon::Remove:
            trace({{-.28f,.20f},{-.22f,-.36f},{.22f,-.36f},{.28f,.20f}});
            line(-.35f,.26f,.35f,.26f);line(-.12f,.38f,.12f,.38f);line(0,.12f,0,-.22f);break;
        case Icon::Detach:
            trace({{-.36f,.18f},{-.19f,.35f},{-.01f,.35f},{.09f,.25f}});
            trace({{.36f,-.18f},{.19f,-.35f},{.01f,-.35f},{-.09f,-.25f}});
            line(-.24f,-.24f,.24f,.24f);line(.17f,.24f,.24f,.24f);line(.24f,.17f,.24f,.24f);break;
        case Icon::ThreeD:
            trace({{-.34f,-.18f},{0,-.36f},{.34f,-.18f},{0,0},{-.34f,-.18f}});
            trace({{-.34f,-.18f},{-.34f,.20f},{0,.40f},{0,0}});
            trace({{0,.40f},{.34f,.20f},{.34f,-.18f}});line(0,0,.34f,.20f);break;
    }
}

inline void rounded(CCDrawNode* node,CCPoint center,float w,float h,float radius,ccColor4F fill,ccColor4F outline,float stroke) {
    CCPoint verts[24];
    unsigned i=0;
    for (unsigned corner=0;corner<4;++corner) {
        float x=(corner==0 || corner==3)?w*.5f-radius:radius-w*.5f;
        float y=(corner<2)?h*.5f-radius:radius-h*.5f;
        for (unsigned step=0;step<6;++step) {
            auto angle=(float(corner)+float(step)/5.f)*std::numbers::pi_v<float>*.5f;
            verts[i++]=CCPoint{center.x+x+std::cos(angle)*radius,center.y+y+std::sin(angle)*radius};
        }
    }
    node->drawPolygon(verts,i,fill,stroke,outline);
}
}
