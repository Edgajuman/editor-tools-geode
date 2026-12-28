#pragma once

#include <Geode/Geode.hpp>
#include <cmath>
#include <initializer_list>
#include <numbers>
#include "PanelAppearance.hpp"

namespace picker::glyphs {
using namespace geode::prelude;
enum class Icon { Dropper, Optimize, Keyframe, Physics, Object, Pattern, Rhythm, Inspect, Template, Bend,
    Ribbon, Reference, PackX, Batch, Onion, Layers, PackY, Workspace, Lock, Unlock, Play, Pause, Stop,
    Previous, Next, Gear, ZoomIn, ZoomOut, Record, Preview, Eye, Remove, Detach, ThreeD,
    EyeOff, Copy, Paste, Reset, Update, Link, Credits };

inline constexpr auto atlasLayer="akiomae.editor-tools/svg-glyph-layer";
inline void clear(CCDrawNode* art) {
    art->clear();
    if (auto group=art->getChildByID(atlasLayer)) group->removeFromParentAndCleanup(true);
}
inline bool paintAtlas(CCDrawNode* art,Icon icon,CCPoint center,float size,ccColor4F ink,ccColor4F accent,int style) {
    static const std::array files{"editor-icons-outline.png"_spr,"editor-icons-duotone.png"_spr,
        "editor-icons-solid.png"_spr,"editor-icons-technical.png"_spr};
    if (style<=0 || style>int(files.size())) return false;
    auto cache=CCTextureCache::sharedTextureCache();
    auto create=[&](char const* file,ccColor4F tint)->CCSprite* {
        auto texture=cache->addImage(file,false);
        if (!texture) return nullptr;
        constexpr unsigned cols=8,rows=(unsigned(Icon::Credits)+cols)/cols;
        auto dimensions=texture->getContentSize();
        auto w=dimensions.width/float(cols),h=dimensions.height/float(rows);
        if (w<=0 || h<=0) return nullptr;
        auto i=unsigned(icon);
        auto sprite=CCSprite::createWithTexture(texture,{float(i%cols)*w,float(i/cols)*h,w,h});
        if (!sprite) return nullptr;
        auto byte=[](float value){return static_cast<GLubyte>(std::lround(255.f*std::clamp(value,0.f,1.f)));};
        sprite->setPosition(center);sprite->setScale(size*1.09f/std::max(w,h));
        sprite->setColor(ccc3(byte(tint.r),byte(tint.g),byte(tint.b)));sprite->setOpacity(byte(tint.a));
        return sprite;
    };
    auto main=create(files[style-1],ink);
    if (!main) return false;
    auto group=art->getChildByID(atlasLayer);
    if (!group) {group=CCNode::create();group->setID(atlasLayer);art->addChild(group,1);}
    if (style==2) if (auto secondary=create("editor-icons-duotone-accent.png"_spr,accent)) group->addChild(secondary);
    group->addChild(main);
    return true;
}

inline void paint(CCDrawNode* art,Icon icon,CCPoint center,float size,ccColor4F ink,ccColor4F accent,int style=-1) {
    if (style<0) style=appearance::iconStyle();
    if (paintAtlas(art,icon,center,size,ink,accent,style)) return;
    auto shade=ccc4f(.05f,.035f,.09f,ink.a*.90f);
    auto p=[&](float x,float y) {return CCPoint{center.x+x*size,center.y+y*size};};
    auto line=[&](float x,float y,float a,float b,float sw=.061f) {
        auto from=p(x,y),to=p(a,b);
        if (style==2) art->drawSegment(from,to,size*(sw*.65f+.035f),shade);
        art->drawSegment(from,to,size*sw*(style==0?.5f:style==1?.85f:.69f),ink);
    };
    auto trace=[&](std::initializer_list<CCPoint> verts) {
        if (verts.size()<2) return;
        for (auto a=verts.begin(),b=a+1;b!=verts.end();++a,++b) line(a->x,a->y,b->x,b->y);
    };
    auto dot=[&](float x,float y,float radius=.09f) {
        if (style==2) art->drawDot(p(x,y),size*(radius+.026f),shade);
        art->drawDot(p(x,y),size*(style==1?radius*1.12f:radius),accent);
    };
    auto rect=[&](float x,float y,float w,float h) {trace({{x,y},{x+w,y},{x+w,y+h},{x,y+h},{x,y}});};
    auto fill=[&](std::initializer_list<CCPoint> vertices,ccColor4F color) {
        CCPoint shape[40];
        if (vertices.size()>40) return;
        unsigned i=0;
        for (auto q:vertices) shape[i++]=p(q.x,q.y);
        art->drawPolygon(shape,i,color,style==2?size*.028f:0.f,shade);
    };
    auto ring=[&](float x,float y,float radius,ccColor4F color,float width=.055f) {
        auto angle=0.f;
        auto at=[&](float a){return p(x+radius*std::cos(a),y+radius*std::sin(a));};
        for (unsigned i=0;i<20;++i) {
            auto next=std::numbers::pi_v<float>*float(i+1)/10.f;
            if (style==2) art->drawSegment(at(angle),at(next),size*(width*.65f+.035f),shade);
            art->drawSegment(at(angle),at(next),size*width*(style==0?.5f:.78f),color);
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
        case Icon::Eye: case Icon::EyeOff:
            if (style==0) trace({{-.46f,0},{-.28f,.18f},{0,.25f},{.28f,.18f},{.46f,0},{.28f,-.18f},{0,-.25f},{-.28f,-.18f},{-.46f,0}});
            else {
                // Smooth, symmetric vector outline matching the eye SVG source.
                for (float direction:{-1.f,1.f}) for (int i=0;i<12;++i) {
                    auto a=i/12.f,b=(i+1)/12.f;
                    line(.9f*a-.45f,direction*.29f*std::sin(a*std::numbers::pi_v<float>),
                         .9f*b-.45f,direction*.29f*std::sin(b*std::numbers::pi_v<float>),.07f);
                }
            }
            dot(0,0,.115f);
            if (icon==Icon::EyeOff) {art->drawSegment(p(-.35f,-.35f),p(.35f,.35f),size*.076f,shade);line(-.35f,-.35f,.35f,.35f,.075f);}
            break;
        case Icon::Copy:
            trace({{-.37f,-.23f},{-.37f,.37f},{.19f,.37f},{.19f,.23f}});
            rect(-.18f,-.37f,.56f,.60f);line(-.05f,-.03f,.24f,-.03f);line(-.05f,-.17f,.13f,-.17f);break;
        case Icon::Paste:
            trace({{-.18f,.28f},{-.34f,.28f},{-.34f,-.38f},{.34f,-.38f},{.34f,.28f},{.18f,.28f}});
            rect(-.18f,.20f,.36f,.20f);line(-.16f,-.04f,.16f,-.04f);line(-.16f,-.19f,.16f,-.19f);break;
        case Icon::Reset:
            for (int i=0;i<20;++i) {
                auto a=.72f+i*.264f,b=a+.264f;
                line(.33f*std::cos(a),.33f*std::sin(a),.33f*std::cos(b),.33f*std::sin(b),.07f);
            }
            trace({{.04f,.19f},{.35f,.17f},{.34f,.43f}});break;
        case Icon::Update:
            line(0,.39f,0,-.13f,.10f);trace({{-.22f,.07f},{0,-.17f},{.22f,.07f}});
            trace({{-.39f,-.15f},{-.39f,-.36f},{.39f,-.36f},{.39f,-.15f}});dot(.35f,.34f,.075f);break;
        case Icon::Link:
            trace({{.04f,.36f},{.37f,.36f},{.37f,.03f}});line(.37f,.36f,-.04f,-.06f,.075f);
            trace({{-.08f,.24f},{-.36f,.24f},{-.36f,-.34f},{.24f,-.34f},{.24f,-.06f}});break;
        case Icon::Credits:
            ring(0,.17f,.154f,ink,.072f);trace({{-.34f,-.31f},{-.24f,-.13f},{.24f,-.13f},{.34f,-.31f}});
            dot(-.33f,.15f,.072f);dot(.33f,.15f,.072f);break;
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
