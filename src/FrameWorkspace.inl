class FrameStrip final : public CCNode {
    using Clip=picker::workspace::Clip;
    using Edit=picker::workspace::EditClip;
    struct Button {CCMenuItemSpriteExtra* item=nullptr;CCDrawNode* art=nullptr;CCLabelTTF* text=nullptr;float w=0,h=0;};
    struct Snapshot {
        std::vector<std::string> records;
        std::vector<WeakRef<GameObject>> sources;
        Ref<CCNode> monitor,isolated;
        CCRect bounds{};
        Clip clip;
        int icon=0;
        picker::workspace::SpeedCurve speed;
        double baseLength=.2;
    };
    struct Gesture {
        bool active=false,scrub=false,moved=false,speed=false;
        std::size_t index=0;
        unsigned point=0;
        picker::workspace::SpeedCurve priorSpeed;
        float x=0;
        Edit kind=Edit::Move;
        std::vector<picker::workspace::Placement> draft;
    };
    static constexpr float width=568,height=163,left=137,laneWidth=418,bottom=47,top=120;
    static constexpr std::size_t limit=160,objectBudget=12000;
    EditorUI* m_ui=nullptr;
    CCNode *body=nullptr,*labels=nullptr,*monitor=nullptr,*canvas=nullptr,*canvasImage=nullptr;
    CCMenu *launcher=nullptr,*menus=nullptr;
    CCDrawNode *timeline=nullptr,*head=nullptr;
    CCLabelTTF *message=nullptr,*clock=nullptr,*monitorInfo=nullptr,*canvasInfo=nullptr,*selectionInfo=nullptr;
    TextInput* exact=nullptr;
    Button play,alpha,layers,first,last,second,snap,loop,curve;
    std::vector<Snapshot> m_frames;
    picker::workspace::Film m_film;
    picker::workspace::View view;
    Ref<CCNode> monitorStage,canvasStage;
    Gesture drag;
    CCRect m_bounds{};
    std::size_t m_selected=0,m_showing=std::size_t(-1);
    bool m_armed=false,m_open=false,m_alpha=false,m_split=false,m_keep=false,m_first=false,m_snap=true,m_isolated=false;
    bool m_playing=false,m_inspect=false,m_loop=false,m_curves=false;
    double m_time=0.;
    float canvasZoom=1.f;
    LevelEditorLayer* layer() const {return m_ui?m_ui->m_editorLayer:nullptr;}
    bool editable() const {
        auto l=LevelEditorLayer::get();
        return l && l==layer() && editorAlive(m_ui) && l->m_objects &&
            l->m_playbackMode==PlaybackMode::Not && !m_ui->m_isPaused && !m_ui->m_uiHidden &&
            !ChildPopup::isOpen() && !PickerPanel::isOpen() && !hasNativeEditorPopup(m_ui);
    }
    static bool usable(GameObject* obj) {return obj && !obj->isTrigger() && obj->m_objectID!=31 && obj->m_objectID!=3032;}
    CCArray* selected() const {return m_ui?m_ui->getSelectedObjects():nullptr;}
    bool hasSelection() const {
        auto list=selected();
        for (unsigned i=0;list && i<list->count();++i)
            if (usable(static_cast<GameObject*>(list->objectAtIndex(i)))) return true;
        return false;
    }
    static CCRect unite(CCRect a,CCRect b) {
        auto x=std::min(a.getMinX(),b.getMinX()),y=std::min(a.getMinY(),b.getMinY());
        return {x,y,std::max(a.getMaxX(),b.getMaxX())-x,std::max(a.getMaxY(),b.getMaxY())-y};
    }
    static void paint(Button const& b,bool active=false) {
        b.art->clear();skin::round(b.art,0,0,b.w,b.h,4,active?0x4f4075:0x2a2740,active?0xc3a8ff:0x4a4767);
    }
    Button makeButton(CCMenu* menu,char const* title,float x,float y,float w,float h,int tag) {
        auto face=CCNode::create();face->setContentSize({w,h});
        auto art=CCDrawNode::create();face->addChild(art);
        auto text=skin::label(face,title,w*.5f,h*.5f,8.2f,skin::bright);
        auto item=CCMenuItemSpriteExtra::create(face,this,menu_selector(FrameStrip::action));
        item->setTag(tag);item->setPosition({x,y});item->m_scaleMultiplier=.94f;menu->addChild(item);
        Button out{item,art,text,w,h};paint(out);return out;
    }
    void status(std::string const& info) {
        message->setString(info.c_str());message->setScale(1.f);
        auto w=message->getContentSize().width;if (w>width-406) message->setScale((width-406)/w);
    }
    std::vector<Clip> layout() const {
        std::vector<Clip> out;out.reserve(m_frames.size());for (auto const& f:m_frames) out.push_back(f.clip);return out;
    }
    void marker() {
        cut_ui::playhead(head,view,m_time,left,laneWidth,bottom,top-2.f);
        clock->setString(fmt::format("{}  /  {}",cut_ui::timecode(m_time),cut_ui::timecode(m_film.end)).c_str());
    }
    static float speedY(double speed) {return 100.f+float((std::log2(std::clamp(speed,.25,4.))+2.)*5.);}
    void drawCurve(std::size_t at,Clip const& clip) {
        auto const& points=m_frames[at].speed.points;
        for (unsigned i=0;i<points.size();++i) {
            float x=cut_ui::pixel(view,clip.start+clip.length*i*.5,left,laneWidth);
            if (i>0) {
                float p=cut_ui::pixel(view,clip.start+clip.length*(i-1)*.5,left,laneWidth);
                float a=std::max(left,p),b=std::min(left+laneWidth,x);
                if (b>a && x>p) {
                    float from=speedY(points[i-1]),to=speedY(points[i]);
                    timeline->drawSegment({a,std::lerp(from,to,(a-p)/(x-p))},{b,std::lerp(from,to,(b-p)/(x-p))},
                        .65f,skin::ink(at==m_selected?0x80e9db:0x77729f));
                }
            }
            if (x>=left && x<=left+laneWidth) timeline->drawDot({x,speedY(points[i])},at==m_selected?2.25f:1.25f,skin::ink(skin::mint));
        }
    }
    void draw() {
        timeline->clear();labels->removeAllChildren();
        if (!m_curves) cut_ui::ruler(timeline,labels,view,left,laneWidth,bottom,100,top);
        else {
            cut_ui::rect(timeline,left,99,laneWidth,22,0x1e293e);
            timeline->drawSegment({left,110},{left+laneWidth,110},.25f,skin::ink(0x52657f));
        }
        cut_ui::rect(timeline,left,bottom+8,laneWidth,13,0x1d263c);
        cut_ui::text(labels,"V1   ANIMACION",left+5,bottom+7,laneWidth-12,6.2f,0x92cbd3);
        auto drawClip=[&](std::size_t at,Clip const& span) {
            auto const& frame=m_frames[at];
            cut_ui::clip(timeline,labels,view,span.start,span.end(),left,laneWidth,70,27,at==m_selected,
                at==m_selected?0x6655b2:(at%2?0x444078:0x494185),
                fmt::format("F{:02}  {:.3f}s",at+1,span.length),frame.icon);
            if (m_curves) drawCurve(at,span);
        };
        if (!drag.draft.empty()) for (auto const& item:drag.draft) drawClip(item.index,item.clip);
        else for (std::size_t i=0;i<m_frames.size();++i) drawClip(i,m_frames[i].clip);
        if (m_frames.empty()) cut_ui::text(labels,"CAPTURA LA SELECCION PARA CREAR EL PRIMER CLIP",left+8,83,laneWidth-16,9,0xaca8c7);
        marker();
    }
    void updateOptions() {
        alpha.text->setString(m_alpha?"Alpha":"Toggle");paint(alpha,m_alpha);
        first.text->setString(m_first?"Inicio: visible":"Inicio: al lanzar");paint(first,m_first);
        last.text->setString(m_keep?"Final: conservar":"Final: ocultar");paint(last,m_keep);
        layers.text->setString(m_split?"Capas: si":"Capas: no");paint(layers,m_split);
        second.text->setString(m_isolated?"Cerrar lienzo":"Lienzo aislado");paint(second,m_isolated);
        snap.text->setString(m_snap?"Snap ON":"Snap OFF");paint(snap,m_snap);
        loop.text->setString(m_loop?"Loop: sí":"Loop: no");paint(loop,m_loop);
        paint(curve,m_curves);
        last.item->setEnabled(!m_loop);
        if (m_loop) last.text->setString("Final: reinicia");
        play.text->setString(m_playing?"Pausa":"Play");paint(play,m_playing);
    }
    void syncClip(bool fit=false) {
        m_film=picker::workspace::arrange(layout(),m_keep,m_first,m_loop);
        if (fit) view.fit(m_film.end);
        m_time=std::clamp(m_time,0.,m_film.end);
        if (!m_frames.empty()) {
            m_selected=std::min(m_selected,m_frames.size()-1);
            exact->setString(fmt::format("{:.4f}",m_frames[m_selected].clip.length));
            m_bounds=m_frames.front().bounds;
            for (auto const& f:m_frames) m_bounds=unite(m_bounds,f.bounds);
        } else {m_selected=0;exact->setString("0.2000");}
        updateOptions();draw();
    }
    void clearPreview() {
        if (monitorStage.data()) monitorStage->removeFromParentAndCleanup(false);
        if (canvasStage.data()) canvasStage->removeFromParentAndCleanup(false);
        monitorStage=nullptr;canvasStage=nullptr;m_showing=std::size_t(-1);
    }
    void fitStage(CCNode* n,float w,float h,float zoom) {
        if (!n) return;
        auto factor=std::min({w/std::max(1.f,m_bounds.size.width),h/std::max(1.f,m_bounds.size.height),3.f})*zoom;
        n->setScale(factor);
        n->setPosition({-m_bounds.getMidX()*factor,-m_bounds.getMidY()*factor});
    }
    void showFrame(std::size_t at) {
        if (at!=m_showing) {
            clearPreview();m_showing=at;
            if (at<m_frames.size()) {
                monitorStage=m_frames[at].monitor;canvasStage=m_frames[at].isolated;
                if (monitorStage.data()) monitor->addChild(monitorStage.data(),1);
                if (canvasStage.data()) canvasImage->addChild(canvasStage.data(),1);
            }
        }
        if (monitorStage.data()) fitStage(monitorStage.data(),96,44,1.f);
        if (canvasStage.data()) fitStage(canvasStage.data(),210,63,canvasZoom);
        auto t=at<m_frames.size()?fmt::format("F{:02}  |  {} obj.",at+1,m_frames[at].records.size()):
            m_frames.empty()?"Sin clips":"Hueco / sin frame";
        monitorInfo->setString(t.c_str());canvasInfo->setString(t.c_str());
    }
    std::size_t visibleFrame() const {
        if (m_keep && !m_frames.empty() && m_time>=m_film.end) return m_frames.size()-1;
        return m_film.at(m_time);
    }
    void seek(double seconds) {
        m_time=std::clamp(seconds,0.,m_film.end);showFrame(visibleFrame());marker();
    }
    bool beginEdit(CCPoint p) {
        if (!m_open || !editable() || !hasSelection()) return false;
        m_playing=false;updateOptions();
        drag={};drag.active=true;drag.scrub=true;drag.x=p.x;
        if (m_curves && p.y>=51.f) {
            double best=9.0;
            for (std::size_t i=0;i<m_frames.size();++i) for (unsigned j=0;j<3;++j) {
                auto const& frame=m_frames[i];
                auto x=cut_ui::pixel(view,frame.clip.start+frame.clip.length*j*.5,0,laneWidth);
                if (x<0 || x>laneWidth) continue;
                auto d=std::hypot(double(p.x-x),double(p.y-(speedY(frame.speed.points[j])-bottom)));
                if (i==m_selected) d*=.87;
                if (d<best) {best=d;drag.index=i;drag.point=j;drag.speed=true;}
            }
            if (drag.speed) {
                drag.scrub=false;m_selected=drag.index;drag.priorSpeed=m_frames[m_selected].speed;
                if (picker::platform::held(picker::platform::Key::Ctrl)) {
                    auto& frame=m_frames[m_selected];
                    frame.speed={};applySpeed(m_selected,frame.baseLength);
                    status("Curva restablecida a 1×.");return true;
                }
                moveEdit(p,false,false);return true;
            }
        }
        if (p.y>=23.f && p.y<=49.f) for (std::size_t i=0;i<m_frames.size();++i) {
            auto c=m_frames[i].clip;
            auto a=cut_ui::pixel(view,c.start,0,laneWidth),b=cut_ui::pixel(view,c.end(),0,laneWidth);
            if (p.x<std::max(a,0.f) || p.x>std::min(b,laneWidth)) continue;
            drag.scrub=false;drag.index=i;drag.kind=cut_ui::grip(p.x,a,b,0,laneWidth);m_selected=i;
            m_time=c.start;showFrame(i);syncClip();
            status("Arrastra el centro para mover el clip o los bordes para recortar.");
            return true;
        }
        m_inspect=true;seek(cut_ui::seconds(view,p.x,0,laneWidth));return true;
    }
    void applySpeed(std::size_t at,double length) {
        auto clips=layout();picker::workspace::retime(clips,at,length);
        for (unsigned i=0;i<clips.size();++i) m_frames[i].clip=clips[i];
        auto start=m_frames[at].clip.start;drag={};syncClip();seek(start);
    }
    void moveEdit(CCPoint p,bool end,bool cancel) {
        if (!drag.active) return;
        if (drag.speed) {
            if (drag.index>=m_frames.size()) {drag={};return;}
            auto& target=m_frames[drag.index];
            if (cancel || !m_open || !editable() || !hasSelection()) {target.speed=drag.priorSpeed;drag={};draw();return;}
            auto amount=std::exp2((double(p.y)+bottom-100.)/5.-2.);
            target.speed.points[drag.point]=std::clamp(amount,.25,4.);
            auto length=picker::workspace::duration(target.baseLength*target.speed.timeFactor());
            status(fmt::format("Velocidad {:.2f}× · duración resultante {:.3f} s",target.speed.points[drag.point],length));
            if (end) applySpeed(drag.index,length);
            else draw();
            return;
        }
        if (cancel || !m_open || !editable() || !hasSelection()) {drag={};draw();return;}
        if (drag.scrub) {
            seek(cut_ui::seconds(view,p.x,0,laneWidth));
            if (end) drag={};
            return;
        }
        if (std::abs(p.x-drag.x)>2.f) drag.moved=true;
        if (drag.moved) {
            auto delta=(p.x-drag.x)*view.span/laneWidth;
            auto grid=m_snap && !picker::platform::held(picker::platform::Key::Shift)?std::min(.1,view.major()/5.):0.;
            drag.draft=picker::workspace::dragClips(layout(),drag.index,drag.kind,delta,grid);
            if (end) {
                std::vector<Snapshot> ordered;ordered.reserve(m_frames.size());
                for (auto const& d:drag.draft) {
                    if (d.index==drag.index) m_selected=ordered.size();
                    auto& snapshot=m_frames[d.index];
                    if (snapshot.clip.length!=d.clip.length) snapshot.baseLength=d.clip.length/snapshot.speed.timeFactor();
                    snapshot.clip=d.clip;ordered.push_back(std::move(snapshot));
                }
                m_frames=std::move(ordered);drag={};clearPreview();syncClip();seek(m_frames[m_selected].clip.start);
            } else draw();
        } else if (end) {drag={};draw();}
    }
    float toolbarTop(CCSize const& size) const {
        float result=std::clamp(m_ui->m_toolbarHeight,10.f,size.height*.58f);
        auto consider=[&](CCNode* n) {
            if (!n || !n->isVisible() || !n->getParent()) return;
            for (auto a=n->getParent();a && a!=m_ui;a=a->getParent()) if (!a->isVisible()) return;
            auto c=n->getContentSize();
            if (c.height<1.f) return;
            auto edge=m_ui->convertToNodeSpace(n->convertToWorldSpace({c.width*.5f,c.height})).y;
            if (std::isfinite(edge) && edge>0 && edge<size.height*.57f) result=std::max(result,edge);
        };
        consider(m_ui->m_createButtonBar);consider(m_ui->m_editButtonBar);
        for (auto id:{"build-tabs-menu","create-menu","toolbar-toggles-menu","delete-menu"})
            consider(m_ui->getChildByIDRecursive(id));
        return result+9.f;
    }
    void syncVisibility() {
        auto valid=m_armed && editable() && hasSelection();
        auto size=CCDirector::get()->getWinSize();
        auto floor=valid?toolbarTop(size):0.f;
        auto scale=std::min({1.15f,(size.width-92.f)/width,(size.height-floor-32.f)/height});
        valid=valid && scale>=.35f;
        bool expanded=valid && m_open;
        setVisible(valid);launcher->setVisible(valid && !m_open);launcher->setTouchEnabled(valid && !m_open);
        body->setVisible(expanded);menus->setTouchEnabled(expanded);
        if (!expanded) {
            if (drag.active && drag.speed && drag.index<m_frames.size()) m_frames[drag.index].speed=drag.priorSpeed;
            m_playing=false;m_inspect=false;drag={};clearPreview();
        } else if (m_showing==std::size_t(-1)) showFrame(visibleFrame());
        if (!valid) return;
        setScale(scale);setPosition({(size.width-width*scale)*.5f,floor});
        auto room=(size.height-floor-24.f)/scale-height-8.f;
        auto showCanvas=expanded && m_isolated && room>37.f;
        canvas->setVisible(showCanvas);
        if (showCanvas) {canvas->setScale(std::min(1.f,room/104.f));canvas->setPosition({width*.5f,height+7.f});}
    }
    void tick(float dt) {
        syncVisibility();
        if (!isVisible() || !m_open) return;
        if (m_playing) {
            auto until=m_time+std::clamp<double>(dt,0.,.12);
            bool wrapped=m_loop && m_film.end>0. && until>=m_film.end;
            auto t=wrapped?std::fmod(until,m_film.end):std::min(m_film.end,until);
            if (wrapped && view.start>t) {view.start=0.;draw();}
            if (t>=view.start+view.span && t<m_film.end) {view.pan(view.span*.78,m_film.end);draw();}
            seek(t);if (t>=m_film.end) {m_playing=false;updateOptions();}
        }
        auto s=selected();bool in=false;
        if (s && s->count() && s->count()<=96 && m_selected<m_frames.size()) {
            auto const& list=m_frames[m_selected].sources;
            in=list.size()==s->count() && std::ranges::all_of(list,[&](auto const& ref){auto o=ref.lock();return o && s->containsObject(o.data());});
        }
        auto caption=in?"SELECCION DEL CLIP":"SELECCION LIBRE";
        if (std::string_view(selectionInfo->getString())!=caption) selectionInfo->setString(caption);
    }
    void capture(bool replace) {
        auto l=layer();auto sel=selected();if (!l || !sel || !sel->count()) return;
        replace=replace && !m_frames.empty();
        std::size_t count=sel->count();
        for (std::size_t i=0;i<m_frames.size();++i) if (!replace || i!=m_selected) count+=m_frames[i].records.size();
        if ((!replace && m_frames.size()>=limit) || count>objectBudget) {
            status("Toma muy grande. Divide la animacion en varias secuencias.");return;
        }
        Snapshot frame;frame.monitor=CCNode::create();frame.isolated=CCNode::create();
        frame.clip=replace?m_frames[m_selected].clip:Clip{m_film.end,.2};
        if (replace) {frame.speed=m_frames[m_selected].speed;frame.baseLength=m_frames[m_selected].baseLength;}
        std::vector<picker::preview::Item> viewItems;
        unsigned skipped=0;
        for (unsigned i=0;i<sel->count();++i) {
            auto obj=static_cast<GameObject*>(sel->objectAtIndex(i));
            if (!usable(obj)) {++skipped;continue;}
            auto saved=obj->getSaveString(l);
            picker::editor::ObjectRecord record(std::string_view(saved.c_str(),saved.size()));
            if (!record.valid() || !record.number(2) || !record.number(3)) {++skipped;continue;}
            auto bounds=obj->getObjectRect();
            if (frame.records.empty()) {frame.bounds=bounds;frame.icon=obj->m_objectID;}else frame.bounds=unite(frame.bounds,bounds);
            frame.records.emplace_back(saved.c_str(),saved.size());frame.sources.emplace_back(obj);
            if (viewItems.size()<90) viewItems.push_back({obj,{},{}});
        }
        if (frame.records.empty()) {status("Selecciona geometria nativa; los triggers no forman un frame.");return;}
        std::ranges::stable_sort(viewItems,{},picker::preview::renderOrder);
        for (auto const& item:viewItems) {
            if (auto ghost=picker::preview::clone(item,l->m_effectManager)) frame.monitor->addChild(ghost);
            if (auto ghost=picker::preview::clone(item,l->m_effectManager)) frame.isolated->addChild(ghost);
        }
        clearPreview();m_playing=false;drag={};
        if (replace) m_frames[m_selected]=std::move(frame);
        else {m_frames.push_back(std::move(frame));m_selected=m_frames.size()-1;}
        syncClip(true);seek(m_frames[m_selected].clip.start);
        status(skipped?fmt::format("Clip guardado. {} elementos no compatibles omitidos.",skipped):
            "Clip guardado. Edita la seleccion o captura una forma distinta.");
    }
    void editSources() {
        auto l=layer();if (!l || m_frames.empty()) return;
        auto objects=CCArray::create();
        std::unordered_set<GameObject*> present;
        for (unsigned i=0;i<l->m_objects->count();++i) present.insert(static_cast<GameObject*>(l->m_objects->objectAtIndex(i)));
        for (auto const& ref:m_frames[m_selected].sources) if (auto obj=ref.lock();obj && present.contains(obj.data())) objects->addObject(obj.data());
        if (!objects->count()) {status("El original no existe. Otra seleccion + Actualizar lo sustituye.");return;}
        m_ui->deselectAll();m_ui->selectObjects(objects,true);m_playing=false;updateOptions();
        status("Edita en el lienzo normal. Actualizar sustituye la captura del clip.");
    }

    void exportFilm() {
        auto l=layer();
        if (m_frames.size()<2 || !l->m_objects) {status("Captura al menos dos frames para renderizar.");return;}
        GroupSlots slots(l);
        std::vector<int> group;
        double left=std::numeric_limits<double>::infinity(), right=-left, top=-left;
        for (auto const& frame:m_frames) {
            auto g=slots.take();
            if (!g) {status("No quedan IDs de grupo suficientes.");return;}
            group.push_back(g);
            left=std::min(left,double(frame.bounds.getMinX()));right=std::max(right,double(frame.bounds.getMaxX()));
            top=std::max(top,double(frame.bounds.getMaxY()));
            for (auto const& raw:frame.records) {
                picker::editor::ObjectRecord record(raw);
                auto x=record.number(2),y=record.number(3);
                if (!x||!y) {status("Un frame tiene una posicion que GD no puede recrear.");return;}
                left=std::min(left,*x);right=std::max(right,*x);top=std::max(top,*y);
            }
        }
        const auto offset=right-left+180., launch=right+120., rail=std::min(top+45.,1996000.);
        if (launch+200.>=1999900. || launch<30.) {status("Crea la toma en una zona normal del nivel.");return;}
        auto root=slots.take();if (!root) {status("No quedan grupos para el arranque.");return;}
        std::string data;
        std::vector<int> expected;
        for (std::size_t i=0;i<m_frames.size();++i) for (auto const& raw:m_frames[i].records) {
            auto copy=picker::editor::ObjectRecord(raw).animationCopy(offset,group[i],m_split?std::optional<int>(int(i)+1):std::nullopt);
            if (copy.empty()) {status("No se pudo preparar una copia de la estructura.");return;}
            data+=copy;expected.push_back(group[i]);
        }
        auto count=expected.size();
        auto appendSwitch=[&](int target,bool on,int dispatch,double x,double y) {
            auto span=dispatch?fmt::format(",57,{},62,1",dispatch):std::string{};
            if (m_alpha) data+=fmt::format("1,1007,2,{:.8g},3,{:.8g},10,0,35,{},51,{},87,1{};",x,y,on?1:0,target,span);
            else data+=fmt::format("1,1049,2,{:.8g},3,{:.8g},56,{},51,{},87,1{};",x,y,on?1:0,target,span);
            ++count;
        };
        // Prepare all copies before the launcher. Spawn delays are seconds, not X units.
        for (std::size_t i=0;i<group.size();++i) {
            if (i==0 && m_first) continue;
            appendSwitch(group[i],false,0,0.,rail+double(i%12)*7.);
        }
        const auto resets=group.size()-(m_first?1u:0u);
        const bool showAtStart=m_first || (!m_film.starts.empty() && m_film.starts.front()<=1.e-9);
        for (std::size_t i=showAtStart?1u:0u;i<group.size();++i)
            appendSwitch(group[i],false,root,launch+4.,rail+75.+double(i%17)*7.);
        const auto restartResets=group.size()-(showAtStart?1u:0u);
        auto firstAtZero=!m_film.starts.empty() && m_film.starts.front()<=1.e-9;
        const bool restartFirst=m_loop && m_first && !firstAtZero;
        if (restartFirst) appendSwitch(group.front(),true,root,launch+4.,rail+63.);
        data+=fmt::format("1,1268,2,{:.8g},3,{:.8g},51,{},63,0;",launch,rail,root);++count;
        if (m_loop) {
            data+=fmt::format("1,1268,2,{:.8g},3,{:.8g},51,{},57,{},62,1,63,{:.8g},87,1;",
                launch+4.,rail+34.,root,root,m_film.end);++count;
        }
        int dispatch=root;double time=0;std::size_t column=0;
        for (auto const& event:m_film.switches) {
            if (event.time>time) {
                time=event.time;dispatch=slots.take();++column;
                if (!dispatch) {status("No quedan grupos para los cambios de frame.");return;}
                data+=fmt::format("1,1268,2,{:.8g},3,{:.8g},51,{},57,{},62,1,63,{:.8g},87,1;",
                    launch+5.+double(column%16)*7.,rail+42.+double(column/16)*34.,dispatch,root,time);++count;
            }
            appendSwitch(group[event.frame],event.visible,dispatch,launch+5.+double(column%16)*7.,
                rail+(event.visible?53.:64.)+double(column/16)*34.);
        }
        m_playing=false;clearPreview();
        auto created=l->createObjectsFromString(NativeString(data.c_str()),true,true);
        if (!created || created->count()!=count) {rollback(l,created);status("GD no pudo crear toda la toma. No se cambiaron los originales.");return;}
        std::size_t copies=0,spawns=0,marks=0;
        for (unsigned i=0;i<created->count();++i) {
            auto obj=typeinfo_cast<GameObject*>(created->objectAtIndex(i));
            if (!obj) continue;
            if (obj->isTrigger()) {
                auto effect=typeinfo_cast<EffectGameObject*>(obj);
                if (!effect || effect->m_targetGroupID<=0) continue;
                if (effect->m_objectID==1268) ++spawns;
                if (effect->m_objectID==(m_alpha?1007:1049) && std::ranges::find(group,effect->m_targetGroupID)!=group.end()) ++marks;
            } else if (std::ranges::any_of(group,[&](int g){return member(obj,g);})) ++copies;
        }
        auto undo=UndoObject::createWithArray(created,UndoCommand::Paste);
        if (!undo || copies!=expected.size() || spawns!=column+1+std::size_t(m_loop) ||
            marks!=resets+restartResets+m_film.switches.size()+std::size_t(restartFirst)) {
            rollback(l,created);status("GD no conservo los grupos del render. Cambio cancelado.");return;
        }
        l->addToUndoList(undo,false);l->recreateGroups();l->dirtifyTriggers();
        m_ui->deselectAll();m_ui->selectObjects(created,true);
        status(fmt::format("{} frames creados a la derecha: {} objetos y triggers.",m_frames.size(),count));
        Notification::create(m_alpha?"Alpha solo cambia la vista. Usa Toggle para desactivar colisiones.":"Toma nativa creada a la derecha. Ctrl+Z para deshacer.",NotificationIcon::Success,3.f)->show();
    }
    void action(CCObject* sender) {
        auto id=static_cast<CCNode*>(sender)->getTag();
        if (!m_armed || !editable() || !hasSelection()) return;
        if (id==0) {m_open=!m_open;syncVisibility();return;}
        if (id==16) {m_armed=m_open=false;syncVisibility();return;}
        if (id==1 || id==2) capture(id==2);
        else if (id==3) editSources();
        else if (id==4 && !m_frames.empty()) {
            clearPreview();m_playing=false;m_frames.erase(m_frames.begin()+m_selected);syncClip(true);seek(m_time);
        } else if (id==5) exportFilm();
        else if (id==6 && !m_frames.empty()) {
            if (m_playing) m_playing=false;
            else {if (m_time>=m_film.end) seek(0.);m_playing=true;}
        } else if (id==7) {m_playing=false;seek(0.);}
        else if (id==8) {m_alpha=!m_alpha;status(m_alpha?"Alpha cambia solo la opacidad. Usa Toggle para colisiones.":"Toggle activa y desactiva tambien la colision.");}
        else if (id==9) m_split=!m_split;
        else if (id==10 && !m_loop) {m_keep=!m_keep;syncClip();seek(m_time);}
        else if (id==11) {m_first=!m_first;syncClip();seek(m_time);}
        else if (id==12) {view.zoom(.6,m_time,m_film.end);draw();}
        else if (id==13) {view.zoom(1.65,m_time,m_film.end);draw();}
        else if (id==14) {view.fit(m_film.end);draw();}
        else if (id==15) {m_isolated=!m_isolated;syncVisibility();}
        else if (id==17) m_snap=!m_snap;
        else if (id==18 || id==19) {view.pan(view.span*(id==18?-.6:.6),m_film.end);draw();}
        else if (id==20 && !m_frames.empty()) {
            auto s=exact->getString();double n=0.;auto v=std::from_chars(s.data(),s.data()+s.size(),n);
            if (v.ec!=std::errc{} || v.ptr!=s.data()+s.size() || !std::isfinite(n) || n<=0) {status("Escribe la duracion en segundos.");return;}
            auto clips=layout();auto& active=clips[m_selected];
            auto order=picker::workspace::dragClips(clips,m_selected,Edit::TrimOut,n-active.length,0.);
            for (auto const& entry:order) {
                auto& frame=m_frames[entry.index];
                if (frame.clip.length!=entry.clip.length) frame.baseLength=entry.clip.length/frame.speed.timeFactor();
                frame.clip=entry.clip;
            }
            syncClip();seek(m_time);
        } else if (id==21 || id==22 || id==23) {
            canvasZoom=id==23?1.f:std::clamp(canvasZoom*(id==21?.8f:1.25f),.3f,2.6f);
            if (canvasStage.data()) fitStage(canvasStage.data(),210,63,canvasZoom);
        } else if (id==24) {m_loop=!m_loop;syncClip();seek(m_time);}
        else if (id==25) {
            m_curves=!m_curves;draw();
            status(m_curves?"Arrastra los puntos encima del clip. Ctrl + clic: restablecer.":"Curvas ocultas; los tiempos editados se conservan.");
        }
        updateOptions();
    }
    bool init(EditorUI* ui) {
        if (!CCNode::init()) return false;
        m_ui=ui;setID("akiomae.editor-tools/frame-strip");
        launcher=CCMenu::create();launcher->setPosition({0,0});addChild(launcher,3);
        makeButton(launcher,"Frame por Frame  ^",width*.5f,7,122,16,0);
        body=CCNode::create();addChild(body);
        auto plate=CCDrawNode::create();body->addChild(plate);
        skin::round(plate,0,0,width,height,8,0x141424,0x615582,1.f);
        cut_ui::rect(plate,8,126,width-16,28,0x22213a);
        skin::label(body,"FRAME POR FRAME",15,145,10.4f,skin::bright,true);
        selectionInfo=skin::label(body,"",15,133.5f,6.2f,skin::mint,true);
        menus=CCMenu::create();menus->setPosition({0,0});body->addChild(menus,5);
        makeButton(menus,"+ Capturar",151,140,61,18,1);makeButton(menus,"Actualizar",215,140,61,18,2);
        makeButton(menus,"Editar",271,140,46,18,3);makeButton(menus,"Quitar",320,140,43,18,4);
        second=makeButton(menus,"Lienzo aislado",384,140,74,18,15);
        makeButton(menus,"Render",464,140,75,18,5);
        makeButton(menus,"v",522,140,23,18,0);makeButton(menus,"X",547,140,22,18,16);
        skin::round(plate,10,47,117,73,5,0x1d2035,0x454860);
        skin::label(body,"MONITOR",18,112,7,0x85dfd4,true);
        monitorInfo=skin::label(body,"Sin clips",68.5f,54,7,skin::dim);
        monitor=CCNode::create();monitor->setPosition({68.5f,81});body->addChild(monitor,2);
        timeline=CCDrawNode::create();body->addChild(timeline,1);
        labels=CCNode::create();body->addChild(labels,2);
        head=CCDrawNode::create();body->addChild(head,3);
        play=makeButton(menus,"Play",30,32,36,17,6);makeButton(menus,"Stop",68,32,33,17,7);
        clock=skin::label(body,"",109,33,7,0xe7bad7,true);
        makeButton(menus,"<",231,32,18,17,18);makeButton(menus,">",252,32,18,17,19);
        makeButton(menus,"-",274,32,18,17,13);makeButton(menus,"+",295,32,18,17,12);
        makeButton(menus,"Fit",320,32,26,17,14);
        snap=makeButton(menus,"Snap ON",362,32,51,17,17);
        exact=TextInput::create(68,"Segundos","bigFont.fnt");exact->setScale(.74f);exact->setPosition({431,32});
        exact->setFilter("0123456789.");exact->setMaxCharCount(10);body->addChild(exact,4);
        makeButton(menus,"Duracion exacta",514,32,78,17,20);
        alpha=makeButton(menus,"Toggle",35,13,47,15,8);
        first=makeButton(menus,"Inicio: al lanzar",102,13,82,15,11);
        last=makeButton(menus,"Final: ocultar",188,13,82,15,10);
        layers=makeButton(menus,"Capas: no",261,13,59,15,9);
        loop=makeButton(menus,"Loop: no",320,13,54,15,24);
        curve=makeButton(menus,"Curva",374,13,48,15,25);
        message=skin::label(body,"",405,13,7,skin::dim,true);
        canvas=CCNode::create();body->addChild(canvas,5);
        auto sheet=CCDrawNode::create();canvas->addChild(sheet);
        skin::round(sheet,-122,0,244,96,7,0x171a2e,0x8a75b3);
        skin::label(canvas,"LIENZO AISLADO / SOLO LOS OBJETOS DEL CLIP",-113,86,8,skin::mint,true);
        auto mask=CCClippingNode::create();auto stencil=CCDrawNode::create();
        cut_ui::rect(stencil,-113,11,226,66,0xffffff);mask->setStencil(stencil);canvas->addChild(mask,1);
        canvasImage=CCNode::create();canvasImage->setPosition({0,44});mask->addChild(canvasImage);
        canvasInfo=skin::label(canvas,"Sin clips",-112,7,6.7f,skin::dim,true);
        auto zoom=CCMenu::create();zoom->setPosition({0,0});canvas->addChild(zoom,4);
        makeButton(zoom,"-",60,8,17,14,21);makeButton(zoom,"+",79,8,17,14,22);makeButton(zoom,"Fit",102,8,24,14,23);
        cut_ui::TimelineTouch::attach(body,{left,bottom},{laneWidth,top-bottom},
            [this](CCPoint p){return beginEdit(p);},[this](CCPoint p,bool end,bool cancel){moveEdit(p,end,cancel);},-150);
        status("Captura un objeto o estructura para crear el primer clip.");
        syncClip(true);setVisible(false);body->setVisible(false);canvas->setVisible(false);
        launcher->setTouchEnabled(false);menus->setTouchEnabled(false);
        schedule(schedule_selector(FrameStrip::tick),1.f/35.f);return true;
    }
public:
    static void install(EditorUI* ui) {
        auto n=new FrameStrip;if (!n->init(ui)) {delete n;return;}
        ui->addChild(n,910);n->release();
    }
    static void open() {
        auto l=LevelEditorLayer::get();auto ui=l?l->m_editorUI:nullptr;
        auto n=ui?static_cast<FrameStrip*>(ui->getChildByID("akiomae.editor-tools/frame-strip")):nullptr;
        if (!n) return;
        n->m_armed=true;n->m_open=false;n->syncVisibility();
        if (!n->hasSelection()) Notification::create("Frame por Frame activado. Aparecera al seleccionar geometria.",NotificationIcon::Info,3.f)->show();
    }
    void onExit() override {clearPreview();CCNode::onExit();}
};
