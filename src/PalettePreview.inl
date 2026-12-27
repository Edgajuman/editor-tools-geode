namespace tools_ui {
#include "PaletteDetail.inl"
#include "SelectionQuickMenu.inl"

class PalettePreview final : public WorkspacePopup {
    using Record=picker::editor::ObjectRecord;
    struct Pose {CCPoint position;float angle=0,opacity=1;ccColor3B tint=ccc3(255,255,255),accent=ccc3(255,255,255);};
    struct Piece {
        CCNode* node=nullptr;
        CCSprite* sprite=nullptr;
        Pose original,live;
        CCSprite *accent=nullptr,*glow=nullptr;
        CCParticleSystemQuad* particle=nullptr;
        int baseChannel=0,accentChannel=0;
        float baseOpacity=1,accentOpacity=1;
        ccHSVValue baseHSV=cchsv(0,1,1,false,false),accentHSV=cchsv(0,1,1,false,false);
        palette_detail::Animation animation;
        int lastAnimationFrame=-1;
    };
    struct Trigger {
        int id=0,target=0,center=0,copyColor=0;
        bool spawned=false,touch=false,channel=false;
        double x=0,delay=0,duration=0,pulseIn=0,pulseHold=0;
        float a=0,b=0,c=0,radius=.47f,offsetX=0,offsetY=0,power=0;
        ccHSVValue copyHSV=cchsv(0,1,1,false,false);
        std::vector<int> groups;
    };
    struct Event {
        Trigger const* trigger=nullptr;
        double time=0;
        std::vector<unsigned> const* targets=nullptr;
    };
    static constexpr float left=23,bottom=88,width=464,height=172;
    static constexpr std::size_t maxRecords=4096,maxActions=320,maxTargetOps=70000;
    std::vector<Piece> pieces;
    std::vector<Trigger> triggers;
    std::vector<Event> events;
    std::map<int,std::vector<unsigned>> groups,channels;
    std::unordered_map<int,ccColor3B> baseColors,liveColors;
    CCNode* scene=nullptr;
    CCClippingNode* clip=nullptr;
    Ref<CCNode> renderWorld;
    CCSprite* gameBackground=nullptr;
    palette_detail::Surface* screen=nullptr;
    WeakRef<LevelEditorLayer> owner;
    std::string snapshot;
    CCLabelTTF *readout=nullptr,*status=nullptr,*caption=nullptr;
    Slider* seek=nullptr;
    Chip playChip,stopChip,detailChip;
    CCPoint middle{},pan{},panSeed{};
    float fit=1,zoom=1;
    double cursor=0,length=.5;
    bool playing=false,truncated=false,detail=false,customObject=false;
    int objectId=0;
    unsigned unhandled=0,particles=0,shaders=0,animated=0;
    ccColor3B initialBG=ccc3(21,24,40),currentBG=initialBG;
    palette_detail::Effects effects{};

    static double key(Record const& r,int id,double fallback=0) {return r.number(id).value_or(fallback);}
    static int integer(Record const& r,int id,int fallback=0) {
        return int(std::clamp(key(r,id,fallback),-100000.,100000.));
    }
    static std::vector<int> groupIds(std::string_view fields) {
        std::vector<int> out;
        while (!fields.empty() && out.size()<64) {
            auto dot=fields.find('.');
            auto part=fields.substr(0,dot);int group=0;
            auto n=std::from_chars(part.data(),part.data()+part.size(),group);
            if (n.ec==std::errc{} && n.ptr==part.data()+part.size() && group>0 && group<=9999 &&
                std::find(out.begin(),out.end(),group)==out.end()) out.push_back(group);
            if (dot==fields.npos) break;
            fields.remove_prefix(dot+1);
        }
        return out;
    }
    static unsigned char byte(float f) {return static_cast<unsigned char>(std::clamp(std::lround(f),0l,255l));}
    static ColorActionSprite* colorSprite(LevelEditorLayer* l,int id) {
        auto fx=l?l->m_effectManager:nullptr;
        if (fx && id>0 && std::size_t(id)<fx->m_colorActionSpriteVector.size())
            return fx->m_colorActionSpriteVector[id];
        return nullptr;
    }
    static ccColor3B paletteColor(LevelEditorLayer* l,int id,ccColor3B fallback=ccc3(255,255,255)) {
        if (auto sprite=colorSprite(l,id)) return sprite->m_color;
        auto fx=l?l->m_effectManager:nullptr;
        if (fx && id>0 && std::size_t(id)<fx->m_colorActionVector.size())
            if (auto color=fx->m_colorActionVector[id]) return color->m_color;
        if (id==1010) return ccc3(0,0,0);
        if (id==1011) return ccc3(255,255,255);
        if (id==1005 || id==1006) if (auto gm=GameManager::sharedState())
            return gm->colorForIdx(id==1005?int(gm->m_playerColor):int(gm->m_playerColor2));
        return fallback;
    }
    static ccHSVValue hsv(std::string_view text) {
        auto fallback=cchsv(0,1,1,false,false);
        if (text.empty() || text.size()>90 || text.find_first_not_of("0123456789.a+-eE")!=text.npos) return fallback;
        try {
            auto h=GameToolbox::hsvFromString(std::string(text),"a");
            if (!std::isfinite(h.h) || !std::isfinite(h.s) || !std::isfinite(h.v)) return fallback;
            h.h=std::clamp(h.h,-360.f,360.f);h.s=std::clamp(h.s,-2.f,2.f);h.v=std::clamp(h.v,-2.f,2.f);
            return h;
        } catch (...) {return fallback;}
    }
    static bool triggerId(int id) {
        if (palette_detail::shaderId(id)) return true;
        switch(id) {
        case 29:case 30:case 104:case 105:case 221:case 717:case 718:case 743:
        case 899:case 901:case 1006:case 1007:case 1049:case 1268:case 1346:case 2067:return true;
        default:return false;
        }
    }
    static bool legacyColor(int id) {
        switch(id) {case 29:case 30:case 104:case 105:case 221:case 717:case 718:case 743:return true;default:return false;}
    }
    static bool supported(int id) {return (triggerId(id) && !legacyColor(id) && id!=2067) || id==29;}
    static int targetColor(Record const& r) {return integer(r,23);}
    void readTrigger(LevelEditorLayer* editor,Record const& r,int id) {
        if (!supported(id) || triggers.size()>=maxActions) {++unhandled;return;}
        Trigger t;
        t.id=id==29?899:id;t.target=id==29?1000:id==899?targetColor(r):integer(r,51);
        t.channel=t.id==899 || (id==1006 && integer(r,52)==0);
        t.center=integer(r,71);
        t.x=std::clamp(key(r,2),-1999900.,1999900.);
        t.delay=std::clamp(key(r,63),0.,90.);
        t.duration=std::clamp(key(r,10),0.,60.);
        t.spawned=integer(r,62)!=0;t.touch=integer(r,11)!=0;
        t.groups=groupIds(r.value(57));
        if (palette_detail::shaderId(id)) {
            if (!detail) return;
            if (id==2923) {++unhandled;return;}
            if (id==2904 && !integer(r,192)) return;
            t.a=float(std::clamp(key(r,180),-1440.,1440.));
            t.b=float(std::clamp(key(r,189),-1440.,1440.));
            t.power=float(std::clamp(key(r,176),-1440.,1440.));
            t.radius=float(std::clamp(std::abs(key(r,191,.47)),.08,3.));
            t.offsetX=float(std::clamp(key(r,290),-.95,.95));
            t.offsetY=float(std::clamp(key(r,291),-.95,.95));
            if (id==2905 || id==2907)
                t.duration=std::clamp(key(r,181)+key(r,182),.4,12.);
            if (!t.touch) triggers.push_back(std::move(t));else ++unhandled;
            return;
        }
        switch(t.id) {
        case 899:case 1006:
            t.a=float(std::clamp(key(r,7,255),0.,255.));t.b=float(std::clamp(key(r,8,255),0.,255.));t.c=float(std::clamp(key(r,9,255),0.,255.));
            t.copyColor=integer(r,15)?1005:integer(r,16)?1006:integer(r,50);
            t.copyHSV=hsv(r.value(49));
            if (t.channel && t.target>0) baseColors.try_emplace(t.target,paletteColor(editor,t.target));
            if (t.copyColor>0) baseColors.try_emplace(t.copyColor,paletteColor(editor,t.copyColor));
            if (id==1006) {
                t.pulseIn=std::clamp(key(r,45),0.,60.);
                t.pulseHold=std::clamp(key(r,46),0.,60.);
                t.duration=std::clamp(t.pulseIn+t.pulseHold+key(r,47),0.,120.);
            }
            break;
        case 901:t.a=float(std::clamp(key(r,28),-30000.,30000.));t.b=float(std::clamp(key(r,29),-30000.,30000.));break;
        case 1346:t.a=float(std::clamp(key(r,68)+360.*key(r,69),-36000.,36000.));break;
        case 1007:t.a=float(std::clamp(key(r,35,1),0.,1.));break;
        case 1049:t.a=integer(r,56)!=0?1.f:0.f;t.duration=0;break;
        }
        if (t.target<=0 || t.touch) {++unhandled;return;}
        triggers.push_back(std::move(t));
    }
    void readPiece(LevelEditorLayer* editor,Record const& r,int id) {
        if (id<=0 || id>99999) {++unhandled;return;}
        auto box=ObjectToolbox::sharedState();
        auto name=box?box->intKeyToFrame(id):nullptr;
        auto frame=name && *name?CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name):nullptr;
        auto slot=unsigned(pieces.size());
        Pose p;
        p.position=CCPoint{float(std::clamp(key(r,2),-1999900.,1999900.)),float(std::clamp(key(r,3),-1999900.,1999900.))};
        p.angle=float(std::fmod(key(r,6),360.));
        if (detail && !r.value(145).empty()) {
            if (particles>=20) {truncated=true;return;}
            auto particle=palette_detail::emitter(r.value(145),100);
            if (!particle) {++unhandled;return;}
            particle->setContentSize({20,20});
            auto factor=float(std::clamp(key(r,32,1),.05,20.));
            particle->setScale(factor);particle->setPosition(p.position);particle->setRotation(p.angle);
            scene->addChild(particle,integer(r,24)*1000+integer(r,25));
            Piece entry{particle,nullptr,p,p};entry.particle=particle;
            for (auto g:groupIds(r.value(57))) groups[g].push_back(slot);
            pieces.push_back(entry);++particles;
            length=std::max(length,3.);
            return;
        }
        auto node=frame?CCSprite::createWithSpriteFrame(frame):nullptr;
        if (!node) {++unhandled;return;}
        CCSprite *accent=nullptr,*glow=nullptr;
        auto channel=integer(r,21),accentChannel=integer(r,22);auto mainFallback=ccc3(255,255,255),accentFallback=mainFallback;
        float stockRotation=0.f;
        auto paintLayer=[&](CCSprite* sprite,int id,float& opacity) {
            if (auto swatch=colorSprite(editor,id)) {
                opacity=std::clamp(float(swatch->m_opacity)/255.f,0.f,1.f);
                if (sprite && swatch->m_colorAction && swatch->m_colorAction->m_blending)
                    sprite->setBlendFunc({GL_SRC_ALPHA,GL_ONE});
            }
        };
        if (detail && slot<1500) {
            if (auto stock=GameObject::createWithKey(id)) {
                if (stock->isTrigger()) {++unhandled;return;}
                if (channel<=0 && stock->m_baseColor) channel=stock->m_baseColor->getColorMode();
                if (accentChannel<=0 && stock->m_detailColor) accentChannel=stock->m_detailColor->getColorMode();
                mainFallback=stock->getColor();
                if (stock->m_colorSprite) accentFallback=stock->m_colorSprite->getColor();
                if (auto animated=typeinfo_cast<EnhancedGameObject*>(stock);animated && animated->getHasRotateAction()) {
                    auto speed=animated->m_rotationAnimationSpeed;
                    if (std::isfinite(speed)) stockRotation=std::clamp(speed,-720.f,720.f);
                }
                auto add=[&](CCSprite* s,int layer) -> CCSprite* {
                    if (!s || s==stock) return nullptr;
                    auto clone=picker::preview::cloneSprite(s);
                    if (!clone) return nullptr;
                    auto size=node->getContentSize();
                    clone->setPosition({size.width*.5f,size.height*.5f});
                    clone->setRotation(0);
                    node->addChild(clone,layer);
                    return clone;
                };
                accent=add(stock->m_colorSprite,1);
                if (!integer(r,96)) glow=add(stock->m_glowSprite,-1);
            }
        }
        auto base=key(r,32,1);
        node->setScaleX(float(std::clamp(key(r,128,base),.01,120.))*(integer(r,4)?-1.f:1.f));
        node->setScaleY(float(std::clamp(key(r,129,base),.01,120.))*(integer(r,5)?-1.f:1.f));
        if (channel<=0 && !accent) channel=accentChannel;
        if (channel>0) baseColors.try_emplace(channel,paletteColor(editor,channel));
        if (accentChannel>0) baseColors.try_emplace(accentChannel,paletteColor(editor,accentChannel));
        if (channel>0) channels[channel].push_back(slot);
        if (accentChannel>0 && accentChannel!=channel && accent) channels[accentChannel].push_back(slot);
        p.tint=paletteColor(editor,channel,mainFallback);
        p.accent=paletteColor(editor,accentChannel,accentFallback);
        for (auto g:groupIds(r.value(57))) groups[g].push_back(slot);
        scene->addChild(node,integer(r,24)*1000+integer(r,25));
        Piece entry{node,node,p,p};entry.accent=accent;entry.glow=glow;
        entry.baseChannel=channel;entry.accentChannel=accentChannel;
        paintLayer(node,channel,entry.baseOpacity);paintLayer(accent,accentChannel,entry.accentOpacity);
        if (integer(r,41)) entry.baseHSV=hsv(r.value(43));
        if (integer(r,42)) entry.accentHSV=hsv(r.value(44));
        if (detail) if (auto gm=GameManager::sharedState()) {
            auto count=std::clamp(gm->framesForAnimation(id),0,240);
            auto& animation=entry.animation;
            if (count>1) {
                animation.main=palette_detail::animationFrames(gm->m_mainFramesForAnimation,id,count);
                animation.accent=palette_detail::animationFrames(gm->m_detailFramesForAnimation,id,count);
                animation.fixed=integer(r,462)>0?integer(r,462)-1:integer(r,123)?0:-1;
                auto speed=integer(r,122)?std::clamp(key(r,107,1),.025,24.):1.;
                auto frameTime=gm->frameTimeForAnimation(id)/speed;
                animation.frameTime=std::isfinite(frameTime)?float(std::clamp(frameTime,.015,3.)):.08f;
                if (integer(r,106)) animation.phase=float(slot%17)*.23f;
                if (!entry.accent && !animation.accent.empty()) {
                    auto first=std::ranges::find_if(animation.accent,[](auto f){return f!=nullptr;});
                    if (first!=animation.accent.end()) if (auto layer=CCSprite::createWithSpriteFrame(*first)) {
                        auto size=node->getContentSize();
                        layer->setPosition({size.width*.5f,size.height*.5f});node->addChild(layer,1);entry.accent=layer;
                        if (accentChannel>0 && accentChannel!=channel) channels[accentChannel].push_back(slot);
                        paintLayer(layer,accentChannel,entry.accentOpacity);
                    }
                }
            }
            if (!integer(r,98))
                animation.rotation=r.number(97)?float(std::clamp(key(r,97),-12.,12.))*45.f:stockRotation;
            if (animation.active()) {++animated;length=std::max(length,4.);}
        }
        pieces.push_back(entry);
    }
    void scheduleTriggers() {
        if (triggers.empty()) return;
        std::map<int,std::vector<unsigned>> waiting;
        struct Item {double when;unsigned index;unsigned depth;};
        std::vector<Item> queue;
        double initial=1.e10;
        for (unsigned i=0;i<triggers.size();++i) {
            auto const& t=triggers[i];
            if (t.spawned) {for (int g:t.groups) waiting[g].push_back(i);}
            else initial=std::min(initial,t.x);
        }
        for (unsigned i=0;i<triggers.size();++i) if (!triggers[i].spawned)
            queue.push_back({(triggers[i].x-initial)/311.58,i,0});
        if (queue.empty()) {
            for (unsigned i=0;i<triggers.size();++i)
                if (triggers[i].id==1268) {queue.push_back({0,i,0});break;}
        }
        if (queue.empty()) {unhandled+=unsigned(triggers.size());return;}
        std::size_t targetOps=0;
        for (unsigned i=0;i<queue.size();++i) {
            auto next=std::min_element(queue.begin()+i,queue.end(),[](Item const& a,Item const& b){return a.when<b.when;});
            std::iter_swap(queue.begin()+i,next);
            auto [at,index,depth]=queue[i];auto const& t=triggers[index];
            if (at>120. || events.size()>=maxActions) {truncated=true;break;}
            if (t.id==1268) {
                if (depth>=16 || queue.size()>=maxActions) {truncated=true;continue;}
                auto branch=waiting.find(t.target);
                if (branch!=waiting.end()) for (auto child:branch->second) {
                    if (queue.size()>=maxActions) {truncated=true;break;}
                    queue.push_back({at+t.delay,child,depth+1});
                }
                continue;
            }
            if (palette_detail::shaderId(t.id)) {
                events.push_back({&t,at,nullptr});
                ++shaders;
                length=std::max(length,at+t.duration+.45);
                continue;
            }
            auto const& list=t.channel?channels:groups;
            auto target=list.find(t.target);
            if (target==list.end()) {
                if (t.channel) {
                    events.push_back({&t,at,nullptr});length=std::max(length,at+t.duration+.3);
                } else ++unhandled;
                continue;
            }
            targetOps+=target->second.size();
            if (targetOps>maxTargetOps) {truncated=true;break;}
            events.push_back({&t,at,&target->second});
            length=std::max(length,at+t.duration+.30);
        }
    }
    static void dye(ccColor3B& color,ccColor3B dest,float f) {
        color=ccc3(byte(std::lerp(float(color.r),float(dest.r),f)),byte(std::lerp(float(color.g),float(dest.g),f)),
            byte(std::lerp(float(color.b),float(dest.b),f)));
    }
    void applyShader(Trigger const& t,float mix,float life) {
        auto normal=[](float f){return std::clamp(f,-1.f,1.f);};
        auto mag=[&] (float fallback=0) {return std::clamp(std::abs(t.a!=0?t.a:t.power!=0?t.power:fallback),0.f,1.f);};
        auto blend=[&](float& v,float next){v=std::lerp(v,next,mix);};
        effects.time=float(cursor);
        switch (t.id) {
        case 2904:effects={};break;
        case 2905:effects.wave=mag(.6f)*std::sin(life*std::numbers::pi_v<float>);break;
        case 2907:effects.line=mag(.6f)*std::sin(life*std::numbers::pi_v<float>);break;
        case 2909:case 2911:blend(effects.glitch,mag(.3f));if (t.id==2911) blend(effects.chromaX,mag(.24f));break;
        case 2910:blend(effects.chromaX,normal(t.a));blend(effects.chromaY,normal(t.b));break;
        case 2912:blend(effects.pixels,std::clamp(std::max(std::abs(t.a),std::abs(t.b))*3.f,0.f,80.f));break;
        case 2913:effects.x=.5f+t.offsetX*.5f;effects.y=.5f+t.offsetY*.5f;blend(effects.bulge,-mag(.18f));break;
        case 2914:case 2915:blend(effects.blur,mag(.3f));break;
        case 2916:effects.x=.5f+t.offsetX*.5f;effects.y=.5f+t.offsetY*.5f;effects.radius=t.radius;blend(effects.bulge,-normal(t.a)*.8f);break;
        case 2917:effects.x=.5f+t.offsetX*.5f;effects.y=.5f+t.offsetY*.5f;effects.radius=t.radius;blend(effects.pinch,normal(t.a)*.8f);break;
        case 2919:blend(effects.gray,mag());break;
        case 2920:blend(effects.sepia,mag());break;
        case 2921:blend(effects.invert,mag());break;
        case 2922:blend(effects.hue,t.a*std::numbers::pi_v<float>/180.f);break;
        case 2924:blend(effects.split,std::clamp(std::abs(t.a),0.f,8.f));break;
        }
        effects.time=float(cursor);
    }
    void drawDetail() {
        if (!screen || !renderWorld) return;
        if (gameBackground) gameBackground->setColor(currentBG);
        screen->render(renderWorld.data(),currentBG,effects);
    }
    void compose(float dt=0.f) {
        effects={};currentBG=initialBG;liveColors=baseColors;
        for (auto& item:pieces) item.live=item.original;
        for (auto const& e:events) {
            if (cursor<e.time) break;
            auto& t=*e.trigger;
            float f=t.duration<=0?1.f:float(std::clamp((cursor-e.time)/t.duration,0.,1.));
            if (palette_detail::shaderId(t.id)) {
                applyShader(t,f,f);
                continue;
            }
            if (t.id==1006) {
                auto age=cursor-e.time;
                if (age<t.pulseIn) f=float(age/t.pulseIn);
                else if (age<t.pulseIn+t.pulseHold) f=1.f;
                else if (age>=t.duration) f=0.f;
                else f=float((t.duration-age)/std::max(.001,t.duration-t.pulseIn-t.pulseHold));
            }
            auto pigment=ccc3(255,255,255);
            if (t.id==899 || t.id==1006) {
                pigment=ccc3(byte(t.a),byte(t.b),byte(t.c));
                if (t.copyColor>0) if (auto found=liveColors.find(t.copyColor);found!=liveColors.end())
                    pigment=GameToolbox::transformColor(found->second,t.copyHSV);
                if (t.channel) {
                    if (t.target==1000) dye(currentBG,pigment,f);
                    if (auto found=liveColors.find(t.target);found!=liveColors.end()) dye(found->second,pigment,f);
                }
            }
            if (!e.targets) continue;
            CCPoint pivot{};
            auto const& list=*e.targets;
            if (t.id==1346 && !list.empty()) {
                auto center=groups.find(t.center);
                if (center!=groups.end() && !center->second.empty()) pivot=pieces[center->second.front()].live.position;
                else {
                    for (auto index:list) pivot=pivot+pieces[index].live.position;
                    pivot=pivot/float(list.size());
                }
            }
            for (auto index:list) {
                auto& item=pieces[index];auto& p=item.live;
                switch(t.id) {
                case 899:case 1006:
                    if (!t.channel || item.baseChannel==t.target) dye(p.tint,pigment,f);
                    if (!t.channel || item.accentChannel==t.target) dye(p.accent,pigment,f);
                    break;
                case 901:p.position=p.position+CCPoint{t.a*f,t.b*f};break;
                case 1346:{
                    auto radians=-t.a*f*std::numbers::pi_v<float>/180.f;
                    auto delta=p.position-pivot;
                    p.position=pivot+CCPoint{std::cos(radians)*delta.x-std::sin(radians)*delta.y,
                        std::sin(radians)*delta.x+std::cos(radians)*delta.y};
                    p.angle+=t.a*f;break;
                }
                case 1007:p.opacity=std::lerp(p.opacity,t.a,f);break;
                case 1049:p.opacity=t.a;break;
                }
            }
        }
        for (auto& item:pieces) {
            auto& p=item.live;
            auto const& animation=item.animation;
            item.node->setPosition(p.position);
            item.node->setRotation(p.angle+float(std::fmod(cursor*animation.rotation,360.)));
            if (!animation.main.empty() || !animation.accent.empty()) {
                auto frame=animation.fixed>=0?animation.fixed:int((cursor+animation.phase)/animation.frameTime);
                if (frame!=item.lastAnimationFrame) {
                    auto show=[&](CCSprite* sprite,std::vector<CCSpriteFrame*> const& frames) {
                        if (sprite && !frames.empty()) {
                            auto at=animation.fixed>=0?std::min(std::size_t(frame),frames.size()-1):std::size_t(frame)%frames.size();
                            if (auto tex=frames[at]) sprite->setDisplayFrame(tex);
                        }
                    };
                    show(item.sprite,animation.main);show(item.accent,animation.accent);
                    item.lastAnimationFrame=frame;
                }
            }
            auto mainAlpha=byte(p.opacity*item.baseOpacity*255.f);
            auto accentAlpha=byte(p.opacity*item.accentOpacity*255.f);
            auto mainColor=GameToolbox::transformColor(p.tint,item.baseHSV);
            if (item.sprite) {item.sprite->setColor(mainColor);item.sprite->setOpacity(mainAlpha);}
            if (item.accent) {item.accent->setColor(GameToolbox::transformColor(p.accent,item.accentHSV));item.accent->setOpacity(accentAlpha);}
            if (item.glow) {item.glow->setColor(mainColor);item.glow->setOpacity(mainAlpha);}
            if (item.particle) {
                item.particle->setVisible(p.opacity>.005f);
                if (dt>0.f) item.particle->update(dt);
            }
        }
        readout->setString(fmt::format("{}  /  {}",cut_ui::timecode(cursor),cut_ui::timecode(length)).c_str());
        drawDetail();
    }
    void layoutStage() {
        auto scale=fit*zoom;
        auto start=detail && screen?CCPoint{width*.5f,height*.5f}:CCPoint{left+width*.5f,bottom+height*.5f};
        scene->setScale(scale);scene->setPosition(start+pan-middle*scale);
        drawDetail();
    }
    void fitStage() {
        if (pieces.empty()) return;
        float x1=1.e10f,y1=x1,x2=-x1,y2=x2;
        for (auto const& piece:pieces) {
            auto r=piece.node->boundingBox();auto s=piece.node->getContentSize();
            auto w=std::max(9.f,std::max(s.width,r.size.width))*.5f,h=std::max(9.f,std::max(s.height,r.size.height))*.5f;
            auto p=piece.original.position;
            x1=std::min(x1,p.x-w);x2=std::max(x2,p.x+w);y1=std::min(y1,p.y-h);y2=std::max(y2,p.y+h);
        }
        middle=CCPoint{(x1+x2)*.5f,(y1+y2)*.5f};
        fit=std::clamp(std::min((width-30)/std::max(1.f,x2-x1),(height-26)/std::max(1.f,y2-y1)),.005f,8.f);
        layoutStage();
    }
    void transport() {playChip.text->setString(playing?"Pausar":"Reproducir");}
    bool hasPlayback() const {return !events.empty() || particles>0 || animated>0;}
    void resetParticles(double phase) {
        for (auto& item:pieces) if (auto particle=item.particle) {
            particle->resetSystem();
            for (float warm=0;warm<float(std::clamp(phase,.18,.70));warm+=.04f) particle->update(.04f);
        }
    }
    void play(CCObject*) {
        if (!hasPlayback()) return;
        if (cursor>=length) {cursor=0;resetParticles(0);}
        playing=!playing;transport();
    }
    void stop(CCObject*) {playing=false;cursor=0;seek->setValue(0);resetParticles(0);compose();transport();}
    void jump(CCObject*) {playing=false;cursor=length*seek->getValue();resetParticles(cursor);compose();transport();}
    void zoomTap(CCObject* sender) {
        auto action=static_cast<CCNode*>(sender)->getTag();
        if (!action) {zoom=1;pan=CCPoint{};}
        else zoom=std::clamp(zoom*(action>0?1.25f:.8f),.2f,8.f);
        layoutStage();
    }
    void tick(float dt) {
        if (!playing || !std::isfinite(dt)) return;
        dt=std::clamp(dt,0.f,.1f);
        cursor=std::min(length,cursor+double(dt));
        if (cursor>=length) {playing=false;transport();}
        seek->setValue(float(cursor/length));compose(dt);
    }
    static bool hits(CreateMenuItem* item,CCPoint mouse,EditorUI* ui) {
        if (!item || !item->isRunning() || !item->isEnabled()) return false;
        auto size=item->getContentSize();
        if (!CCRectMake(0,0,size.width,size.height).containsPoint(item->convertToNodeSpace(mouse))) return false;
        for (auto it=static_cast<CCNode*>(item);it;it=it->getParent()) {
            if (!it->isVisible()) return false;
            if (it==ui) return true;
        }
        return false;
    }
    static CreateMenuItem* underCursor(EditorUI* ui,CCPoint mouse) {
        auto scan=[&](CCArray* items)->CreateMenuItem* {
            for (unsigned i=0;items && i<std::min(items->count(),12000u);++i) {
                auto item=typeinfo_cast<CreateMenuItem*>(items->objectAtIndex(i));
                if (hits(item,mouse,ui)) return item;
            }
            return nullptr;
        };
        auto bar=[&](EditButtonBar* b){return b && b->isVisible()?scan(b->m_buttonArray):nullptr;};
        if (auto item=bar(ui->m_createButtonBar)) return item;
        if (auto item=bar(ui->m_customTabBar)) return item;
        auto bars=ui->m_createButtonBars;
        for (unsigned i=0;bars && i<bars->count();++i) if (auto item=bar(typeinfo_cast<EditButtonBar*>(bars->objectAtIndex(i)))) return item;
        return scan(ui->m_customObjectButtonArray);
    }
    void releaseContent() {
        events.clear();triggers.clear();groups.clear();channels.clear();pieces.clear();baseColors.clear();liveColors.clear();
        if (scene) {scene->removeFromParentAndCleanup(true);scene=nullptr;}
        if (screen) {screen->removeFromParentAndCleanup(true);screen=nullptr;}
        gameBackground=nullptr;renderWorld=nullptr;
    }
    void rebuild(LevelEditorLayer* editor) {
        releaseContent();
        playing=false;particles=0;shaders=0;unhandled=0;animated=0;length=.5;truncated=false;
        scene=CCNode::create();
        bool lostDetail=false;
        if (detail) {
            auto records=std::string_view(snapshot);
            // No shader is needed for a saved object without effects.
            bool mayUseEffects=false;
            for (int id=2904;id<=2924 && !mayUseEffects;++id)
                if (palette_detail::shaderId(id)) mayUseEffects=records.contains(fmt::format("1,{},",id));
            screen=palette_detail::Surface::create(int(width),int(height),mayUseEffects);
            if (!screen) {detail=false;lostDetail=true;}
        }
        if (detail) {
            renderWorld=CCNode::create();renderWorld->addChild(scene,1);
            screen->setPosition({left+width*.5f,bottom+height*.5f});clip->addChild(screen);
            auto bg=editor?editor->m_background:nullptr;
            initialBG=paletteColor(editor,1000,bg?bg->getColor():ccc3(25,32,57));
            baseColors.emplace(1000,initialBG);
            gameBackground=picker::preview::cloneSprite(bg);
            if (gameBackground) {
                auto size=gameBackground->getContentSize();
                gameBackground->setAnchorPoint({.5f,.5f});
                gameBackground->setRotation(0);gameBackground->setSkewX(0);gameBackground->setSkewY(0);
                gameBackground->setScale(std::max(width/std::max(1.f,size.width),height/std::max(1.f,size.height)));
                gameBackground->setOpacity(255);gameBackground->setPosition({width*.5f,height*.5f});
                renderWorld->addChild(gameBackground,0);
            }
        } else clip->addChild(scene);
        if (customObject) {
            auto records=std::string_view(snapshot);
            for (std::size_t i=0;!records.empty();++i) {
                if (i>=maxRecords) {truncated=true;break;}
                auto end=records.find(';');auto raw=records.substr(0,end);
                if (!raw.empty()) {
                    Record r(raw);
                    if (r.valid()) {
                        auto type=integer(r,1);
                        if (triggerId(type)) readTrigger(editor,r,type);
                        else readPiece(editor,r,type);
                    } else ++unhandled;
                }
                if (end==records.npos) break;
                records.remove_prefix(end+1);
            }
            scheduleTriggers();
        } else {
            Record r(fmt::format("1,{},2,0,3,0",objectId));
            readPiece(editor,r,objectId);
        }
        auto displayed=pieces.size();
        if (pieces.empty()) {
            auto icon=CCNode::create();scene->addChild(icon);
            cut_ui::glyph(icon,objectId,56.f,G::Inspect);
            if (customObject) icon->setVisible(false);
            pieces.push_back({icon,nullptr,{},{}});
        }
        bounded(caption,customObject?
            (detail?fmt::format("{} objetos  |  {} particulas  |  {} efectos",displayed,particles,shaders):
                fmt::format("{} objetos  |  {} acciones de trigger",displayed,events.size())):
            fmt::format("ID nativo #{}",objectId),265);
        if (customObject) {
            detailChip.text->setString(detail?"Detalle: si":"Detalle");
            paint(detailChip,detail?0x4d3870:skin::button,skin::bright,detail);
        }
        playChip.item->setEnabled(hasPlayback());stopChip.item->setEnabled(hasPlayback());
        seek->setVisible(hasPlayback());readout->setVisible(hasPlayback());
        cursor=std::clamp(cursor,0.,length);seek->setValue(float(cursor/length));
        fitStage();resetParticles(cursor);compose();transport();
        bounded(status,lostDetail?"No se pudo iniciar el render aislado. Se mantiene la vista basica.":
            detail && shaders && screen && !screen->supportsEffects()?"Este equipo no pudo cargar el shader del visor. El resto del detalle sigue disponible.":
            truncated?"Vista parcial: el contenido supera el presupuesto seguro de la vista previa.":
            unhandled?fmt::format("{} elemento(s) sin vista compatible o con dependencias externas.",unhandled):
            detail?"Fondo, color, particulas y efectos compatibles. Nada se guarda al cerrar.":
            "Arrastra para recorrer la vista. El nivel no se modifica.",460);
    }
    void toggleDetail(CCObject*) {
        auto editor=owner.lock();
        if (!customObject || !liveEditor(editor.data()) || !editorAlive(editor->m_editorUI)) return;
        detail=!detail;rebuild(editor.data());
    }
    void onExit() override {
        unschedule(schedule_selector(PalettePreview::tick));
        releaseContent();
        std::string{}.swap(snapshot);
        ChildPopup::onExit();
    }
    bool init(LevelEditorLayer* editor,int id,std::string_view records,bool custom) {
        if (!surface(510,343,custom?"Objeto guardado":"Objeto de Geometry Dash","VISTA PREVIA AISLADA  /  SOLO LECTURA",skin::mint)) return false;
        owner=WeakRef<LevelEditorLayer>(editor);
        snapshot.assign(records);
        objectId=id;customObject=custom;
        auto backdrop=CCDrawNode::create();m_mainLayer->addChild(backdrop,0);
        skin::round(backdrop,left-1,bottom-1,width+2,height+2,7,0x15182b,0x514a65);
        for (auto x=left+20;x<left+width;x+=20)
            backdrop->drawSegment({x,bottom+2},{x,bottom+height-2},.25f,skin::ink(0x222740));
        for (auto y=bottom+20;y<bottom+height;y+=20)
            backdrop->drawSegment({left+2,y},{left+width-2,y},.25f,skin::ink(0x222740));
        auto stencil=CCDrawNode::create();cut_ui::rect(stencil,left+1,bottom+1,width-2,height-2,0xffffff);
        clip=CCClippingNode::create(stencil);m_mainLayer->addChild(clip,1);
        caption=label("",26,274,9,skin::mint,true);
        if (custom) detailChip=chip("Detalle",329,274,69,19,menu_selector(PalettePreview::toggleDetail));
        auto zoomOut=chip("-",383,274,24,19,menu_selector(PalettePreview::zoomTap));zoomOut.item->setTag(-1);
        auto zoomIn=chip("+",413,274,24,19,menu_selector(PalettePreview::zoomTap));zoomIn.item->setTag(1);
        auto zoomFit=chip("Ajustar",459,274,57,19,menu_selector(PalettePreview::zoomTap));zoomFit.item->setTag(0);
        cut_ui::TimelineTouch::attach(m_mainLayer,{left,bottom},{width,height},[this](CCPoint p){panSeed=p-pan;return true;},
            [this](CCPoint p,bool,bool canceled){if (!canceled) {pan=p-panSeed;layoutStage();}});
        playChip=chip("Reproducir",67,59,84,20,menu_selector(PalettePreview::play));
        stopChip=chip("Reiniciar",148,59,69,20,menu_selector(PalettePreview::stop));
        seek=Slider::create(this,menu_selector(PalettePreview::jump),.76f);
        if (!seek) return false;
        seek->setPosition({277,59});seek->setLiveDragging(true);seek->setValue(0);
        m_mainLayer->addChild(seek,3);
        readout=label("",436,59,9,skin::mint);
        status=label("",24,25,8.5f,skin::dim,true);
        rebuild(editor);schedule(schedule_selector(PalettePreview::tick),1.f/30.f);return true;
    }
public:
    static void install() {
        static auto listener=geode::MouseInputEvent().listen([](geode::MouseInputData& input) {
            using Mouse=geode::MouseInputData;
            static bool captured=false;
            if (input.button!=Mouse::Button::Right) return false;
            if (input.action==Mouse::Action::Release) return std::exchange(captured,false);
            captured=false;
            if (SelectionActionsPopup::dismiss()) return captured=true;
            auto l=LevelEditorLayer::get();
            if (!liveEditor(l) || !editorAlive(l->m_editorUI) || hasNativeEditorPopup(l->m_editorUI) ||
                ChildPopup::isOpen() || PickerPanel::isOpen()) return false;
            auto ui=l->m_editorUI;
            if (tools_ui::shortcuts::Capture::rightClick(ui,geode::cocos::getMousePos())) return captured=true;
            auto item=underCursor(ui,geode::cocos::getMousePos());
            if (!item) return captured=SelectionActionsPopup::open(l);
            bool saved=ui->m_customObjectButtonArray && ui->m_customObjectButtonArray->containsObject(item);
            int id=item->m_objectID;
            if (!saved && id<=0) return false;
            std::string data;
            if (saved) {
                auto gm=GameManager::sharedState();
                if (!gm) return false;
                data=gm->stringForCustomObject(id);
                if (data.empty()) return false;
                if (data.size()>16*1024*1024) {
                    Notification::create("El objeto guardado es demasiado grande para la vista previa.",NotificationIcon::Info,3)->show();
                    return captured=true;
                }
            }
            Loader::get()->queueInMainThread([owner=WeakRef<LevelEditorLayer>(l),id,saved,data=std::move(data)] {
                auto target=owner.lock();
                if (!liveEditor(target.data()) || !editorAlive(target->m_editorUI) ||
                    hasNativeEditorPopup(target->m_editorUI) || ChildPopup::isOpen() || PickerPanel::isOpen()) return;
                auto p=new PalettePreview;
                if (!p->init(target.data(),id,data,saved)) {delete p;return;}
                p->autorelease();p->setID("akiomae.editor-tools/palette-preview");p->activate();
            });
            return captured=true;
        },-20);
    }
};
}
