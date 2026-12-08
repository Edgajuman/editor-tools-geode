#pragma once

namespace picker::studio {
struct SpectrumSettings {
    int layout=0,palette=0;
    double start=0,duration=8,size=120,gain=1;
    double bass=1.35;
    bool spin=false;
    std::optional<Vec> position;
};
inline constexpr std::array<std::array<RGB,4>,2> spectrumPalettes{{
    {{{115,255,207},{112,189,255},{177,139,255},{249,157,233}}},
    {{{255,106,95},{255,163,87},{255,217,129},{221,110,199}}}
}};
inline Vec spectrumDirection(int layout,unsigned band) {
    return layout==1?rotate({0,1},45.*band):Vec{0,1};
}
inline Vec spectrumOrigin(SpectrumSettings const& settings,unsigned band) {
    auto u=(double(band)-3.5)/7.;
    return settings.layout==1?spectrumDirection(1,band)*settings.size*.42 :
        Vec{u*settings.size,settings.layout==2?u*settings.size*.13:0.};
}
inline double spectrumValue(audio::Analysis const& audio,SpectrumSettings const& settings,unsigned band,double offset) {
    if (offset<0 || offset>=audio.duration()) return 0.;
    double envelope=0.,weight=0.;
    for (int i=-2;i<=2;++i) if (auto slice=audio.at(offset+i*audio.step)) {
        auto w=3-std::abs(i);
        envelope+=w*slice->bands[band];weight+=w;
    }
    auto energy=weight?envelope/weight:0.;
    if (band<2) energy*=settings.bass;
    return std::clamp(std::pow(energy,1.25)*settings.gain,0.,1.)*settings.size*.48;
}
inline Inserted exportSpectrum(Transport* transport,audio::Analysis const& data,SpectrumSettings const& settings,
    GameObject* templateObject=nullptr) {
    auto level=transport?transport->layer():nullptr;
    if (!level || level->m_isPlatformer || transport->testing() || !level->m_levelSettings)
        return {0,0,"El espectro se genera en niveles clasicos, fuera del playtest."};
    auto selected=templateObject?std::vector<GameObject*>{templateObject}:selection(level);
    if (selected.size()!=1 || selected[0]->getType()==GameObjectType::Solid || selected[0]->getType()==GameObjectType::Hazard ||
        selected[0]->m_isHide) return {0,0,"Selecciona una sola decoracion visible, sin colision."};
    auto sample=audio::offset(level)+settings.start;
    if (sample<0 || sample>=data.duration()) return {0,0,"El inicio queda fuera de la cancion."};
    auto end=std::min(settings.duration,data.duration()-sample);
    if (end<.30) return {0,0,"El intervalo tiene menos de 0,3 segundos de audio."};
    auto source=selected.front();
    auto raw=source->getSaveString(level);
    editor::ObjectRecord record(std::string_view(raw.c_str(),raw.size()));
    auto bias=saveOrigin(source,level);
    if (!record.valid() || !bias) return {0,0,"No se pudo leer la decoracion."};
    auto pose=poseOf(source);
    auto position=settings.position.value_or(pose.p);
    auto launch=transport->chartPosition(settings.start);
    auto x=std::max(15.,double(launch.x)),y=std::clamp(position.y+settings.size+100.,-1900000.,1900000.);
    if (!std::isfinite(x+y) || x>=1900000.) return {0,0,"El inicio queda fuera del editor."};
    GroupSlots slots(level);
    auto root=slots.take();
    if (!root) return {0,0,"No quedan grupos libres."};
    std::array<int,8> bands{};
    std::array<Vec,8> last{};
    auto body=fmt::format("1,1268,2,{:.8g},3,{:.8g},51,{};",x,y,root);
    unsigned count=1;
    // Native clones retain the geometry and object ID of the source. Temporary
    // control groups are not copied from the selection.
    for (unsigned band=0;band<bands.size();++band) {
        auto group=slots.take();
        if (!group) return {0,0,"No quedan grupos libres."};
        bands[band]=group;
        auto base=position+spectrumOrigin(settings,band)+*bias;
        auto ratio=std::clamp(settings.size/240.,.25,2.);
        auto sx=std::clamp(pose.sx*ratio*(settings.layout==0?.48:.64),.02,30.);
        auto sy=std::clamp(pose.sy*ratio*(settings.layout==0?1.6:.64),.02,30.);
        auto row=record.copyAt(base.x,base.y,pose.angle+(settings.layout==1?45.*band:0.),false,std::pair{sx,sy});
        if (row.empty()) return {0,0,"Una pieza quedaria fuera del lienzo."};
        row.pop_back();body+=row+fmt::format(",57,{};",group);++count;
        if (settings.spin && settings.layout==1) {
            body+=fmt::format("1,1346,2,{:.8g},3,{:.8g},10,{:.7g},51,{},57,{},62,1,68,360,71,{},87,1;",
                x+8.+4.*band,y+12.,end,group,root,group);
            ++count;
        }
    }
    auto steps=std::clamp<unsigned>(static_cast<unsigned>(std::ceil(end/.32)),1,94);
    auto interval=end/steps;
    for (unsigned frame=0;frame<=steps;++frame) {
        auto t=frame*interval;
        auto dispatch=slots.take();
        if (!dispatch) return {0,0,"No quedan IDs para los fotogramas de movimiento."};
        auto tx=x+16.+7.*(frame%14),ty=y+38.+22.*(frame/14);
        std::string moves;
        for (unsigned band=0;band<bands.size();++band) {
            auto strength=frame==steps?0.:spectrumValue(data,settings,band,sample+t);
            auto p=spectrumDirection(settings.layout,band)*strength;
            // Round absolute targets, not individual deltas: repeated updates
            // must return exactly to the starting position without drift.
            p={std::round(p.x),std::round(p.y)};
            auto delta=p-last[band];last[band]=p;
            if (norm(delta)<.1) continue;
            moves+=fmt::format("1,901,2,{:.8g},3,{:.8g},10,{:.8g},28,{:.0f},29,{:.0f},51,{},57,{},62,1,87,1;",
                tx+band*2.,ty+8.,interval,delta.x,delta.y,bands[band],dispatch);
            ++count;
        }
        if (moves.empty()) continue;
        body+=fmt::format("1,1268,2,{:.8g},3,{:.8g},51,{},57,{},62,1,63,{:.7g},87,1;",tx,ty,dispatch,root,t);
        body+=moves;++count;
    }
    if (count>900) return {0,0,"El espectro supera 900 objetos. Reduce la duracion."};
    auto result=insertPattern(level,body,count);
    if (!result.error.empty() || !settings.palette || !level->m_effectManager ||
        !level->m_levelSettings->m_effectManager) return result;
    auto placed=selection(level);
    for (unsigned lane=0;lane<4;++lane) {
        auto id=editor::newChannel(level);
        if (!id) break;
        auto rgb=spectrumPalettes[settings.palette-1][lane];
        auto live=ColorAction::create(editor::native(rgb),false,-1);
        auto saved=ColorAction::create(editor::native(rgb),false,-1);
        if (!live || !saved) break;
        editor::installColor(level->m_effectManager,live,id,rgb);
        if (level->m_levelSettings->m_effectManager!=level->m_effectManager)
            editor::installColor(level->m_levelSettings->m_effectManager,saved,id,rgb);
        for (auto object:placed) if (member(object,bands[lane*2]) || member(object,bands[lane*2+1])) {
            if (auto part=editor::spriteFor(object,editor::Part::Base)) {
                part->m_colorID=id;part->m_hsv=cchsv(0,1,1,false,false);
                object->updateHSVState();object->saveActiveColors();level->manualUpdateObjectColors(object);
            }
        }
    }
    return result;
}

class SpectrumCanvas final : public CCNode {
    WeakRef<GameObject> source;
    std::shared_ptr<audio::Analysis const> track;
    SpectrumSettings options;
    Ref<CCDrawNode> view;
    CCLabelTTF* label=nullptr;
    CCMenu* tools=nullptr;
    double time=0.;
    int grip=0;
    Vec anchor;
    bool shown=false;
    static constexpr float w=23.f;
    static CCPoint pt(Vec p) {return {float(p.x),float(p.y)};}
    Ref<LevelEditorLayer> activeEditor() {
        auto layer=LevelEditorLayer::get();
        return layer && layer->m_editorUI==getParent() ? Ref<LevelEditorLayer>(layer) : Ref<LevelEditorLayer>{};
    }
    static Vec map(CCPoint p,LevelEditorLayer* layer) {
        auto at=layer->m_objectLayer->convertToNodeSpace(p);return {at.x,at.y};
    }
    void action(CCObject* sender) {
        auto tag=static_cast<CCNode*>(sender)->getTag();
        if (tag==0) {shown=false;tick(0);return;}
        auto layer=activeEditor();auto object=source.lock();
        if (!layer || !object || !layer->m_objects->containsObject(object.data()) || !track) return;
        auto result=exportSpectrum(Transport::from(layer.data()),*track,options,object.data());
        if (!result.error.empty()) {Notification::create(result.error,NotificationIcon::Warning)->show();return;}
        shown=false;tick(0);
        Notification::create(fmt::format("{} piezas y triggers nativos.",result.objects),NotificationIcon::Success)->show();
    }
    void tick(float dt) {
        auto layer=activeEditor();
        auto active=shown && layer && layer->m_objectLayer && layer->m_playbackMode==PlaybackMode::Not && track && options.position;
        if (!view) return;
        view->setVisible(bool(active));
        if (!active) return;
        time=std::fmod(time+std::clamp<double>(dt,0,.1),options.duration);
        auto pos=*options.position;
        auto zoom=std::max(.08f,std::abs(layer->m_objectLayer->getScaleX()));
        auto half=options.size*.86;
        auto d=view.data();
        d->clear();
        CCPoint rect[]{pt(pos+Vec{-half,-half}),pt(pos+Vec{half,-half}),pt(pos+Vec{half,half}),pt(pos+Vec{-half,half})};
        d->drawPolygon(rect,4,ccc4f(.05f,.06f,.13f,.37f),.75f/zoom,ccc4f(.65f,.57f,.91f,.9f));
        for (unsigned i=0;i<8;++i) {
            auto root=pos+spectrumOrigin(options,i);
            auto energy=spectrumValue(*track,options,i,options.start+audio::offset(layer.data())+time);
            auto tip=root+spectrumDirection(options.layout,i)*energy;
            auto rgb=options.palette?spectrumPalettes[options.palette-1][i/2]:RGB{108,236,205};
            auto c=ccc4f(rgb.r/255.f,rgb.g/255.f,rgb.b/255.f,.93f);
            if (options.layout!=2) d->drawSegment(pt(root),pt(tip),float(options.size*.025),c);
            d->drawDot(pt(tip),float(options.size*.022),c);
        }
        d->drawDot(pt(pos+Vec{half,half}),4.7f/zoom,ccc4f(.67f,.53f,1.f,1));
        d->drawDot(pt(pos+Vec{half,-half}),4.7f/zoom,ccc4f(.51f,1.f,.85f,1));
        d->drawDot(pt(pos+Vec{-half,-half}),4.7f/zoom,ccc4f(1.f,.61f,.36f,1));
        label->setString(fmt::format("{:.0f} u  /  {:.1f} s  /  Graves x{:.2f}",options.size,options.duration,options.bass).c_str());
        label->setScale(1.f/zoom);label->setPosition(pt(pos+Vec{0,half+7/zoom}));
        tools->setScale(1.f/zoom);tools->setPosition(pt(pos+Vec{0,half+24/zoom}));
    }
public:
    static SpectrumCanvas* from(LevelEditorLayer* level) {
        return level && level->m_editorUI?
            typeinfo_cast<SpectrumCanvas*>(level->m_editorUI->getChildByID("akiomae.editor-tools/spectrum-canvas")):nullptr;
    }
    static bool open(LevelEditorLayer* layer,SpectrumSettings options,std::shared_ptr<audio::Analysis const> track) {
        auto picked=selection(layer);
        if (picked.size()!=1 || !layer || !layer->m_editorUI || !layer->m_objectLayer || !track ||
            picked[0]->m_isHide || picked[0]->getType()==GameObjectType::Solid || picked[0]->getType()==GameObjectType::Hazard) return false;
        auto node=from(layer);
        if (!node) {
            node=new SpectrumCanvas;
            if (!node->init()) {delete node;return false;}
            node->setID("akiomae.editor-tools/spectrum-canvas");layer->m_editorUI->addChild(node);node->release();
            node->view=CCDrawNode::create();node->view->setID("akiomae.editor-tools/spectrum-overlay");
            layer->m_objectLayer->addChild(node->view.data(),203);
            node->label=CCLabelTTF::create("","Arial",8.f);node->view->addChild(node->label,2);
            node->tools=CCMenu::create();node->tools->setPosition({0,0});node->view->addChild(node->tools,3);
            for (int i=0;i<2;++i) {
                auto face=CCNode::create();face->setContentSize({w,w});
                auto ink=CCDrawNode::create();face->addChild(ink);
                glyphs::rounded(ink,{w/2,w/2},22,22,5.f,ccc4f(.15f,.12f,.24f,1),ccc4f(.58f,.55f,.82f,1),.5f);
                glyphs::paint(ink,i?glyphs::Icon::Play:glyphs::Icon::Stop,{w/2,w/2},14,
                    ccc4f(.95f,.92f,1,1),ccc4f(.58f,1,.84f,1));
                auto item=CCMenuItemSpriteExtra::create(face,node,menu_selector(SpectrumCanvas::action));
                item->setPosition({i?14.f:-14.f,0});item->setTag(i);item->m_scaleMultiplier=.94f;node->tools->addChild(item);
            }
            node->schedule(schedule_selector(SpectrumCanvas::tick),1.f/25.f);
        }
        node->source=WeakRef<GameObject>(picked.front());node->track=std::move(track);
        options.position=poseOf(picked.front()).p;
        node->options=options;node->time=0;node->shown=true;node->tick(0);return true;
    }
    bool active() const {return shown;}
    bool begin(CCPoint world) {
        if (!shown || !view || !view->isVisible() || !options.position) return false;
        auto layer=activeEditor();if (!layer || !layer->m_objectLayer) return false;
        auto p=map(world,layer.data()),pos=*options.position;
        auto half=options.size*.86;
        auto hit=10./std::max(.08f,std::abs(layer->m_objectLayer->getScaleX()));
        if (norm(p-(pos+Vec{half,half}))<hit) grip=2;
        else if (norm(p-(pos+Vec{half,-half}))<hit) grip=3;
        else if (norm(p-(pos+Vec{-half,-half}))<hit) grip=4;
        else if (std::abs(p.x-pos.x)<half && std::abs(p.y-pos.y)<half) grip=1;
        else return false;
        anchor=p;return true;
    }
    void drag(CCPoint world) {
        if (!grip || !options.position || !shown) return;
        auto layer=activeEditor();if (!layer || !layer->m_objectLayer) return;
        auto p=map(world,layer.data()),d=p-anchor;anchor=p;
        if (grip==1) options.position=*options.position+d;
        if (grip==2) options.size=std::clamp(options.size+(d.x+d.y)*.55,30.,640.);
        if (grip==3) options.duration=std::clamp(options.duration+d.x*.07,.5,30.);
        if (grip==4) options.bass=std::clamp(options.bass-d.x*.017,.2,4.);
        tick(0);
    }
    void end() {grip=0;}
    void onExit() override {
        if (view) view->setVisible(false);
        shown=false;grip=0;track.reset();CCNode::onExit();
    }
};
}
