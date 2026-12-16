#include "TimelineUi.inl"
#include "FrameWorkspace.inl"

inline bool liveEditor(LevelEditorLayer* level) {
    return level && level==LevelEditorLayer::get() && level->m_playbackMode==PlaybackMode::Not &&
        level->m_editorUI && level->m_objectLayer && level->m_objectLayer->getParent();
}

class TriggerMapPanel final : public WorkspacePopup {
    using Link=picker::workspace::Link;
    struct Edge {CCPoint point;int other=0,type=0;std::string label,context;};
    std::vector<Edge> edges;
    std::vector<Edge> objects;
    std::array<Chip,6> rows{};
    std::array<CCNode*,6> icons{};
    std::array<CCLabelTTF*,6> captions{};
    std::array<Chip,5> tabs{};
    CCDrawNode* tree=nullptr;
    CCNode* rootIcon=nullptr;
    CCLabelTTF* rootText=nullptr;
    int selectionIcon=0;
    TextInput* groupInput=nullptr;
    CCLabelTTF *info=nullptr,*route=nullptr;
    int group=1,view=0,selectedOther=0;
    int indexed=0;
    unsigned members=0;
    std::size_t page=0;
    std::vector<int> history;
    std::vector<Link> links;
    std::vector<CCPoint> points;
    picker::workspace::Connections map;
    static char const* name(int id) {
        switch(id) {
            case 1268:return "Spawn";case 1595:return "Touch";case 1611:return "Count";case 1811:return "Instant Count";
            case 901:return "Move";case 1049:return "Toggle";case 1007:return "Alpha";case 1346:return "Rotate";
            case 2067:return "Scale";case 1347:return "Follow";case 1006:return "Pulse";case 3033:return "Keyframe";
            case 1616:return "Stop";default:return "Trigger";
        }
    }
    static Link read(GameObject* obj) {
        auto effect=typeinfo_cast<EffectGameObject*>(obj);
        Link link;link.type=obj->m_objectID;
        auto groups=reinterpret_cast<short const*>(obj->m_groups);
        for (int i=0;groups && i<std::clamp<int>(obj->m_groupCount,0,groupLimit);++i) if (groups[i]>0) link.groups.push_back(groups[i]);
        if (effect) {
            if (!obj->isColorTrigger() && (link.type!=1006 || effect->m_pulseTargetType==1)) link.target=effect->m_targetGroupID;
            if (link.type==901 || link.type==1346 || link.type==1347 || link.type==2067 || link.type==3033) link.reference=effect->m_centerGroupID;
            using M=picker::workspace::Mode;
            link.mode=effect->m_isSpawnTriggered?M::Spawn:effect->m_isTouchTriggered?M::Touch:M::Position;
            link.dispatches=link.type==1268 || link.type==1595 || link.type==1611 || link.type==1811;
        }
        return link;
    }
    bool index() {
        auto l=LevelEditorLayer::get();if (!liveEditor(l) || !l->m_objects) return false;
        if (indexed==group) return true;
        links.clear();points.clear();objects.clear();members=0;
        for (unsigned i=0;i<l->m_objects->count();++i) {
            auto obj=static_cast<GameObject*>(l->m_objects->objectAtIndex(i));
            if (!obj) continue;
            if (member(obj,group)) {
                ++members;
                if (!obj->isTrigger()) {
                    auto at=obj->getPosition();
                    objects.push_back({at,0,obj->m_objectID,fmt::format("Objeto #{}",obj->m_objectID),
                        fmt::format("Capa {}   ·   X {:.0f}",obj->m_editorLayer,at.x)});
                }
            }
            if (!obj->isTrigger() || obj->m_objectID==31 || obj->m_objectID==3032) continue;
            auto record=read(obj);
            if (record.target!=group && record.reference!=group && std::ranges::find(record.groups,group)==record.groups.end()) continue;
            links.push_back(std::move(record));points.push_back(obj->getPosition());
        }
        map=picker::workspace::forGroup(links,group);indexed=group;
        return true;
    }
    void refresh() {
        if (!index()) return;
        edges.clear();selectedOther=0;
        auto const& entries=view==0?map.dispatchers:view==1?map.receivers:view==2?map.writers:map.references;
        if (view==4) edges=objects;
        else for (auto i:entries) {
            auto const& link=links[i];
            using M=picker::workspace::Mode;
            auto condition=link.mode==M::Spawn?"spawn":link.mode==M::Touch?"touch":"posicion";
            auto other=view==1?link.target:(!link.groups.empty()?link.groups.front():link.target);
            auto arrow=view==1?"ejecuta":view==3?"referencia":view==0?"activa":"modifica";
            auto detail=fmt::format("{} · {} · X {:.0f}",condition,arrow,points[i].x);
            if (other>0 && other!=group) detail+=fmt::format("  > G{}",other);
            edges.push_back({points[i],other,link.type,fmt::format("{} #{}",name(link.type),link.type),std::move(detail)});
        }
        groupInput->setString(std::to_string(group));
        auto pages=std::max<std::size_t>(1,(edges.size()+rows.size()-1)/rows.size());
        page=std::min(page,pages-1);
        static constexpr std::array kinds{"Activan","Contiene","Modifican","Referencias","Objetos"};
        std::array counts{map.dispatchers.size(),map.receivers.size(),map.writers.size(),map.references.size(),objects.size()};
        tree->clear();
        skin::round(tree,206,227,146,28,6,0x242443,0xa58ee2,.8f);
        rootText->setString(fmt::format("GRUPO {}   ·   {} miembros",group,members).c_str());
        cut_ui::glyph(rootIcon,selectionIcon,17.f,G::Layers);
        auto line=[this](CCPoint a,CCPoint b,bool active) {tree->drawSegment(a,b,active?.7f:.43f,skin::ink(active?0xc7b1ff:0x6d628c));};
        line({279,227},{279,220},true);
        line({58,220},{500,220},false);
        for (std::size_t i=0;i<tabs.size();++i) {
            tabs[i].text->setString(fmt::format("{} ({})",kinds[i],counts[i]).c_str());
            paint(tabs[i],view==int(i)?0x493268:skin::button,skin::bright,view==int(i));
            auto x=58.f+110.5f*float(i);
            line({x,220},{x,215},view==int(i));
            tree->drawDot({x,220},1.7f,skin::ink(view==int(i)?0xe2b8ff:0x9386ac));
        }
        auto rootX=58.f+110.5f*float(view);
        if (!edges.empty()) {line({rootX,191},{rootX,185},true);line({rootX,185},{279,185},true);}
        for (std::size_t i=0;i<rows.size();++i) {
            auto index=page*rows.size()+i;auto available=index<edges.size();
            rows[i].item->setEnabled(available);rows[i].item->setVisible(available);
            if (available) {
                auto const& e=edges[index];
                bounded(rows[i].text,e.label,163);bounded(captions[i],e.context,164);
                if (icons[i]->getTag()!=e.type) {icons[i]->setTag(e.type);cut_ui::glyph(icons[i],e.type,23.f);}
                auto y=168.f-35.f*float(i/2);
                line({279,185},{279,y},true);
                line({279,y},{i%2?290.f:268.f,y},true);
                tree->drawDot({279,y},1.6f,skin::ink(0xceaef9));
            }
        }
        bounded(route,fmt::format("G{}   /   {} de {}",group,page+1,pages),209);
        bounded(info,edges.empty()?"No hay conexiones de este tipo para el grupo.":"Pulsa una fila para centrar. Usa >G para seguir una conexion.",475);
    }
    void setGroup(int id,bool push=true) {
        if (id<1 || id>9999) return;
        if (group!=id && push) {if (history.size()>=80) history.erase(history.begin());history.push_back(group);}
        group=id;page=0;refresh();
    }
    void change(CCObject*) {indexed=0;setGroup(int(number(groupInput,group,1.,9999.)));}
    void tab(CCObject* s) {view=static_cast<CCNode*>(s)->getTag();page=0;refresh();}
    void prev(CCObject*) {if(page) --page;refresh();}
    void next(CCObject*) {if((page+1)*rows.size()<edges.size()) ++page;refresh();}
    void back(CCObject*) {if (!history.empty()) {auto id=history.back();history.pop_back();setGroup(id,false);}}
    void row(CCObject* s) {
        auto index=page*rows.size()+static_cast<std::size_t>(static_cast<CCNode*>(s)->getTag());
        if (index>=edges.size()) return;
        auto l=LevelEditorLayer::get();if (!liveEditor(l)) return;
        if (auto t=Transport::from(l)) t->inspectAt(edges[index].point);
        selectedOther=edges[index].other;
        bounded(info,selectedOther && selectedOther!=group?fmt::format("Posicion centrada. Pulsa >G para abrir el grupo {}.",selectedOther):
            "Posicion centrada. Cierra el mapa para editar el trigger.",475);
    }
    void follow(CCObject*) {if (selectedOther!=group) setGroup(selectedOther);}
    bool init() override {
        if (!surface(558,348,"Mapa de triggers","ARBOL DE GRUPOS   /   TRIGGERS Y OBJETOS NATIVOS",skin::mint)) return false;
        auto l=LevelEditorLayer::get();
        if (liveEditor(l)) {
            if (auto a=l->m_editorUI->getSelectedObjects();a && a->count()) {
                auto obj=typeinfo_cast<GameObject*>(a->objectAtIndex(0));
                if (obj) {
                    auto item=read(obj);
                    selectionIcon=obj->m_objectID;
                    if (item.target>0) group=item.target;else if (!item.groups.empty()) group=item.groups.front();
                }
            }
        }
        label("Grupo",24,271,10,skin::dim,true);groupInput=input(100,271,64,std::to_string(group));
        chip("Buscar",174,271,69,22,menu_selector(TriggerMapPanel::change));
        chip("Atras",250,271,65,22,menu_selector(TriggerMapPanel::back));
        route=label("",300,271,8,skin::mint,true);
        tree=CCDrawNode::create();m_mainLayer->addChild(tree,0);
        rootIcon=CCNode::create();rootIcon->setPosition({224,241});m_mainLayer->addChild(rootIcon,1);
        rootText=label("",238,241,8.6f,skin::bright,true);
        for (std::size_t i=0;i<tabs.size();++i) {
            tabs[i]=chip("",58.f+110.5f*float(i),203,101,22,menu_selector(TriggerMapPanel::tab));
            tabs[i].item->setTag(int(i));
        }
        for (std::size_t i=0;i<rows.size();++i) {
            rows[i]=chip("",i%2?413.5f:144.5f,168.f-35.f*float(i/2),246,29,menu_selector(TriggerMapPanel::row));
            rows[i].item->setTag(int(i));
            auto face=rows[i].item->getNormalImage();
            icons[i]=CCNode::create();icons[i]->setPosition({22,15});icons[i]->setTag(-1);face->addChild(icons[i]);
            rows[i].text->setAnchorPoint({0,.5f});rows[i].text->setPosition({43,19.6f});
            captions[i]=skin::label(face,"",43,8,7.1f,0xb7acce,true);
        }
        chip("<",48,59,43,20,menu_selector(TriggerMapPanel::prev));
        chip("Seguir grupo  >",279,59,135,20,menu_selector(TriggerMapPanel::follow));
        chip(">",512,59,43,20,menu_selector(TriggerMapPanel::next));
        info=label("",21,24,8.8f,skin::dim,true);
        if (index()) view=!map.dispatchers.empty()?0:!map.writers.empty()?2:!map.receivers.empty()?1:4;
        refresh();return true;
    }
public:
    static void open() {
        if (!liveEditor(LevelEditorLayer::get())) return;
        auto p=new TriggerMapPanel;if (!p->init()) {delete p;return;}
        p->autorelease();p->setID("akiomae.editor-tools/trigger-map");p->activate();
    }
};

#include "SelectionInspector.inl"

class WorkMarkersPanel final : public WorkspacePopup {
    struct Bookmark {std::string name;float x=0,y=0,zoom=1;};
    WeakRef<LevelEditorLayer> m_level;
    std::string key;
    std::vector<Bookmark> marks;
    std::array<Chip,6> rows;
    TextInput* name=nullptr;
    CCLabelTTF* status=nullptr;
    std::size_t page=0,current=std::size_t(-1);
    void save() {
        std::vector<matjson::Value> values;
        for (auto const& mark:marks) {
            auto node=matjson::Value::object();
            node["name"]=mark.name;node["x"]=mark.x;node["y"]=mark.y;node["zoom"]=mark.zoom;
            values.push_back(std::move(node));
        }
        auto stored=matjson::Value::object();stored["marks"]=std::move(values);
        Mod::get()->setSavedValue<std::string>(key,stored.dump());
    }
    void refresh() {
        page=std::min(page,marks.empty()?0:(marks.size()-1)/rows.size());
        for (std::size_t i=0;i<rows.size();++i) {
            auto index=page*rows.size()+i;auto show=index<marks.size();
            rows[i].item->setEnabled(show);rows[i].item->setVisible(show);
            if (!show) continue;
            auto const& mark=marks[index];
            bounded(rows[i].text,fmt::format("{:02}   {}   |   zoom {:.0f}%",index+1,mark.name,mark.zoom*100.),470);
            paint(rows[i],index==current?0x493268:skin::button,skin::bright,index==current);
        }
        bounded(status,marks.empty()?"Guarda la vista actual para volver mas tarde. No agrega objetos al nivel.":
            fmt::format("{} marcadores  /  Pagina {}  /  Clic: seleccionar; Ir: restaurar vista.",marks.size(),page+1),494);
    }
    std::string entered(std::string fallback) const {
        auto text=name->getString();
        return text.empty()?std::move(fallback):text.substr(0,48);
    }
    void add(CCObject*) {
        auto l=m_level.lock();if (!liveEditor(l.data()) || marks.size()>=150) return;
        auto pos=l->m_objectLayer->getPosition();float zoom=l->m_objectLayer->getScaleX();
        if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(zoom) || zoom<=0.f) return;
        marks.push_back({entered(fmt::format("Marcador {}",marks.size()+1)),pos.x,pos.y,zoom});
        current=marks.size()-1;page=current/rows.size();save();refresh();
    }
    void pick(CCObject* sender) {
        current=page*rows.size()+static_cast<std::size_t>(static_cast<CCNode*>(sender)->getTag());
        if (current<marks.size()) name->setString(marks[current].name);
        refresh();
    }
    void go(CCObject*) {
        auto l=m_level.lock();if (current>=marks.size() || !liveEditor(l.data())) return;
        auto const mark=marks[current];
        auto size=CCDirector::get()->getWinSize();
        l->m_editorUI->updateZoom(mark.zoom,{size.width*.5f,size.height*.5f});
        l->m_objectLayer->setPosition({mark.x,mark.y});
        l->updateVisibility(0.f);onClose(nullptr);
    }
    void rename(CCObject*) {if(current<marks.size()) {marks[current].name=entered(marks[current].name);save();refresh();}}
    void remove(CCObject*) {if(current<marks.size()) {marks.erase(marks.begin()+current);current=std::size_t(-1);save();refresh();}}
    void prev(CCObject*) {if(page) --page;refresh();}
    void next(CCObject*) {if((page+1)*rows.size()<marks.size()) ++page;refresh();}
    bool init(LevelEditorLayer* l) {
        m_level=WeakRef<LevelEditorLayer>(l);
        auto level=l->m_level;
        auto manager=GameLevelManager::sharedState();
        if (level->m_M_ID>0 && manager && manager->getLocalLevel(level->m_M_ID)==level)
            key=fmt::format("work-bookmarks:v1:native:{}",level->m_M_ID);
        else key=fmt::format("work-bookmarks:v1:{}:{}:{}",static_cast<int>(level->m_levelID),level->m_levelIndex,level->m_levelName.c_str());
        auto stored=matjson::parse(Mod::get()->getSavedValue<std::string>(key,"{}")).unwrapOrDefault();
        if (auto array=stored.get("marks");array.isOk()) {
            auto data=array.unwrap().asArray();
            if (data.isOk()) for (auto const& item:data.unwrap()) {
                if (marks.size()>=150) break;
                auto label=item.get<std::string>("name").unwrapOrDefault();
                auto a=item.get<double>("x").unwrapOrDefault(), b=item.get<double>("y").unwrapOrDefault(), z=item.get<double>("zoom").unwrapOr(1.);
                if (label.empty() || !std::isfinite(a) || !std::isfinite(b) || !std::isfinite(z) || z<.05||z>20.||std::abs(a)>5e7||std::abs(b)>5e7) continue;
                marks.push_back({label.substr(0,48),float(a),float(b),float(z)});
            }
        }
        if (!surface(525,325,"Marcadores de trabajo","SOLO EN TU EDITOR   /   GUARDA POSICION Y ZOOM",skin::mint)) return false;
        name=TextInput::create(185,"Nombre del marcador","bigFont.fnt");
        name->setPosition({124,254});name->setMaxCharCount(48);m_mainLayer->addChild(name,2);
        chip("Guardar vista",292,254,113,22,menu_selector(WorkMarkersPanel::add));
        chip("Renombrar",423,254,107,22,menu_selector(WorkMarkersPanel::rename));
        for (std::size_t i=0;i<rows.size();++i) {
            rows[i]=chip("",262,218.f-23.f*float(i),476,20,menu_selector(WorkMarkersPanel::pick));rows[i].item->setTag(int(i));
        }
        chip("<",49,64,46,20,menu_selector(WorkMarkersPanel::prev));
        primary(chip("Ir al marcador",226,64,135,22,menu_selector(WorkMarkersPanel::go)),skin::mint);
        chip("Eliminar",359,64,85,22,menu_selector(WorkMarkersPanel::remove));
        chip(">",478,64,46,20,menu_selector(WorkMarkersPanel::next));
        status=label("",23,24,8.7f,skin::dim,true);refresh();return true;
    }
public:
    static void open() {
        auto l=LevelEditorLayer::get();if (!liveEditor(l) || !l->m_level) return;
        auto p=new WorkMarkersPanel;if (!p->init(l)) {delete p;return;}
        p->autorelease();p->setID("akiomae.editor-tools/work-markers");p->activate();
    }
};

class TimelineBank final : public CCNode {
public:
    struct Track {
        Recorder::Recording take;
        std::string name;
        double delay=0.;
        bool mute=false,locked=false;
        double overrideLength=0.;
        double length() const {return overrideLength>0.?overrideLength:take.frames.back().at;}
    };
    std::vector<Track> tracks;
    static TimelineBank* forEditor(EditorUI* ui) {
        constexpr auto id="akiomae.editor-tools/timeline-bank";
        if (auto present=static_cast<TimelineBank*>(ui->getChildByID(id))) return present;
        auto node=new TimelineBank;
        if (!node->init()) {delete node;return nullptr;}
        node->setID(id);ui->addChild(node);node->release();return node;
    }
};

class MultitrackPanel final : public WorkspacePopup {
    WeakRef<LevelEditorLayer> level;
    TimelineBank* bank=nullptr;
    std::size_t current=0;
    double cursor=0.;
    TextInput *name=nullptr,*delay=nullptr;
    CCLabelTTF *status=nullptr,*ruler=nullptr;
    CCDrawNode* clips=nullptr;
    CCDrawNode* head=nullptr;
    CCNode* clipLabels=nullptr;
    cut_ui::View view;
    struct Gesture {
        int lane=-1;
        cut_ui::EditClip mode=cut_ui::EditClip::Move;
        double press=0.,delay=0.,length=0.,previous=0.,cursor=0.;
    } drag;
    Chip muted,locked;
    std::array<Chip,6> rows{};
    std::string wavePath;
    std::shared_ptr<audio::Analysis const> wave;
    double duration() const {
        double end=.025;
        for (auto const& track:bank->tracks) end=std::max(end,track.delay+track.length());
        return end;
    }
    void putInputs() {
        if (current>=bank->tracks.size()) return;
        auto const& t=bank->tracks[current];name->setString(t.name);delay->setString(fmt::format("{:.3f}",t.delay));
    }
    Vec launch(std::span<Frame const> take) const {
        auto start=center(take.front().poses);return {std::max(15.,start.x-90.),std::min(1990000.,start.y+55.)};
    }
    void draw() {
        clips->clear();
        auto end=duration();
        clipLabels->removeAllChildren();
        constexpr float left=184.f,width=344.f;
        cut_ui::ruler(clips,clipLabels,view,left,width,103,250,267);
        ruler->setString(fmt::format("{} / {}",cut_ui::timecode(cursor),cut_ui::timecode(end)).c_str());
        cut_ui::rect(clips,left,230,width,18,0x17373f);
        double origin=0.;
        auto l=level.lock();
        auto t=l?Transport::from(l.data()):nullptr;
        if (t && !l->m_isPlatformer && !bank->tracks.empty()) {
            auto p=launch(bank->tracks.front().take.frames);
            origin=t->chartTime({float(p.x),float(p.y)})+audio::offset(l.data());
        }
        if (wave) {
            for (int i=0;i<170;++i) {
                auto fraction=float(i)/169.f,x=left+width*fraction;
                if (auto sample=wave->at(origin+view.time(fraction))) {
                    auto lift=std::clamp(std::max(-sample->low,sample->high)*8.f,.3f,8.f);
                    clips->drawSegment({x,239-lift},{x,239+lift},.45f,ccc4f(.47f,.91f,.80f,.66f));
                }
            }
        } else clips->drawSegment({left,239},{left+width,239},.45f,ccc4f(.46f,.40f,.59f,1.f));
        for (std::size_t i=0;i<bank->tracks.size();++i) {
            auto const& track=bank->tracks[i];auto y=218.f-23.f*float(i);
            cut_ui::clip(clips,clipLabels,view,track.delay,track.delay+track.length(),left,width,y-9,18,i==current,
                track.mute?0x424253:i==current?0x654baf:0x48407b,track.name,0,track.locked);
            for (auto const& f:track.take.frames) {
                auto px=cut_ui::pixel(view,track.delay+f.at*track.length()/track.take.frames.back().at,left,width);
                if (px>=left+1.f && px<=left+width-1.f)
                    clips->drawDot({px,y-6},1.1f,skin::ink(track.mute?0x777787:0xadf2e2));
            }
        }
        cut_ui::playhead(head,view,cursor,left,width,103,267);
    }
    bool takeTouch(CCPoint p) {
        drag={};drag.press=view.time(p.x/344.f);drag.cursor=cursor;
        auto row=int(std::floor((229.f-(p.y+92.f))/23.f));
        if (p.y+92.f>=92.f && p.y+92.f<229.f && row>=0 && std::size_t(row)<bank->tracks.size()) {
            auto const& t=bank->tracks[row];
            auto a=cut_ui::pixel(view,t.delay,0,344),b=cut_ui::pixel(view,t.delay+t.length(),0,344);
            if (p.x>=a-2 && p.x<=b+2) {
                current=std::size_t(row);putInputs();refresh();
                if (t.locked) return false;
                drag.lane=row;drag.mode=cut_ui::grip(p.x,a,b,0,344);drag.delay=t.delay;drag.length=t.length();
                drag.previous=t.overrideLength;return true;
            }
        }
        cursor=std::clamp(drag.press,0.,duration());draw();return true;
    }
    void moveTouch(CCPoint p,bool done,bool canceled) {
        auto t=view.time(std::clamp(p.x/344.f,0.f,1.f));
        if (drag.lane<0) {cursor=canceled?drag.cursor:std::clamp(t,0.,duration());draw();return;}
        if (std::size_t(drag.lane)>=bank->tracks.size()) return;
        auto& item=bank->tracks[drag.lane];auto delta=t-drag.press;
        auto quant=[](double v){return std::round(v*100.)/100.;};
        auto last=drag.delay+drag.length;
        if (canceled) {item.delay=drag.delay;item.overrideLength=drag.previous;}
        else if (std::abs(delta)>1.e-6 || !done) {
            if (drag.mode==cut_ui::EditClip::Move) item.delay=std::clamp(quant(drag.delay+delta),0.,600.);
            if (drag.mode==cut_ui::EditClip::TrimIn) {
                item.delay=std::clamp(quant(drag.delay+delta),0.,std::min(600.,std::max(0.,last-.025)));
                item.overrideLength=last-item.delay;
            }
            if (drag.mode==cut_ui::EditClip::TrimOut)
                item.overrideLength=std::clamp(quant(drag.length+delta),.025,600.);
        }
        if (done) {putInputs();refresh("Clip actualizado. Los bordes ajustan la duracion de la toma.");}
        else draw();
    }
    void refresh(std::string msg={}) {
        if (current>=bank->tracks.size()) current=bank->tracks.empty()?0:bank->tracks.size()-1;
        auto exists=!bank->tracks.empty();
        muted.text->setString(exists && bank->tracks[current].mute?"Silenciada":"Activa");
        locked.text->setString(exists && bank->tracks[current].locked?"Bloqueada":"Editable");
        for (std::size_t i=0;i<rows.size();++i) {
            bool visible=i<bank->tracks.size();
            rows[i].item->setVisible(visible);rows[i].item->setEnabled(visible);
            if (!visible) continue;
            auto const& t=bank->tracks[i];
            bounded(rows[i].text,fmt::format("{}  {}{}{}",i+1,t.name,t.mute?" [M]":"",t.locked?" [L]":""),146);
            paint(rows[i],i==current?0x493268:skin::button,skin::bright,i==current);
        }
        bounded(status,msg.empty()?"Arrastra el clip para moverlo; sus bordes ajustan la duracion. Pulsa la regla para recorrerla.":msg,520);
        draw();
    }
    void newTake(CCObject*) {
        auto l=level.lock();auto r=liveEditor(l.data())?Recorder::from(l.data()):nullptr;
        if (!r || !r->begin()) {if (r) refresh(r->status);return;}
        onClose(nullptr);
        Notification::create("Primera pose capturada. Usa F6 para las siguientes y luego agrega la pista.",NotificationIcon::Info,4)->show();
    }
    void add(CCObject*) {
        auto l=level.lock();auto r=liveEditor(l.data())?Recorder::from(l.data()):nullptr;
        auto take=r?r->recording():std::nullopt;
        if (!take) {refresh("La toma actual necesita dos poses normales y objetos disponibles.");return;}
        if (bank->tracks.size()>=rows.size()) {refresh("Hay seis pistas. Divide la escena o quita una pista.");return;}
        bank->tracks.push_back({std::move(*take),fmt::format("Pista {}",bank->tracks.size()+1)});
        current=bank->tracks.size()-1;view.fit(duration());putInputs();refresh("Pista agregada. Arrastrala para sincronizarla.");
    }
    void updateTake(CCObject*) {
        if (current>=bank->tracks.size() || bank->tracks[current].locked) return;
        auto l=level.lock();auto r=liveEditor(l.data())?Recorder::from(l.data()):nullptr;
        auto take=r?r->recording():std::nullopt;
        if (!take) {refresh("No hay una toma valida para actualizar.");return;}
        bank->tracks[current].take=std::move(*take);refresh("Poses de la pista actualizadas.");
    }
    void edit(CCObject*) {
        if (current>=bank->tracks.size() || bank->tracks[current].locked) {refresh("Elige una pista editable.");return;}
        auto l=level.lock();auto r=liveEditor(l.data())?Recorder::from(l.data()):nullptr;
        if (!r || !r->restoreRecording(bank->tracks[current].take)) {refresh("Algunos objetos de la pista ya no existen.");return;}
        onClose(nullptr);AnimationPanel::open();
    }
    void remove(CCObject*) {
        if (current>=bank->tracks.size() || bank->tracks[current].locked) return;
        bank->tracks.erase(bank->tracks.begin()+current);refresh("Pista retirada. Los objetos no se tocaron.");putInputs();
    }
    void pick(CCObject* sender) {
        current=static_cast<std::size_t>(static_cast<CCNode*>(sender)->getTag());putInputs();refresh();
    }
    void mute(CCObject*) {if (current<bank->tracks.size()) bank->tracks[current].mute=!bank->tracks[current].mute;refresh();}
    void lock(CCObject*) {if (current<bank->tracks.size()) bank->tracks[current].locked=!bank->tracks[current].locked;refresh();}
    void settings(CCObject*) {
        if (current>=bank->tracks.size() || bank->tracks[current].locked) {refresh("Desbloquea la pista para editar su nombre o desfase.");return;}
        auto& t=bank->tracks[current];auto caption=name->getString();
        if (!caption.empty()) t.name=caption.substr(0,40);
        t.delay=number(delay,t.delay,0.,600.);refresh("Pista ajustada.");
    }
    void nav(CCObject* sender) {
        switch (static_cast<CCNode*>(sender)->getTag()) {
        case 0:view.pan(-view.span*.30,duration());break;
        case 1:view.pan(view.span*.30,duration());break;
        case 2:view.zoom(1.35,cursor,duration());break;
        case 3:view.zoom(.72,cursor,duration());break;
        default:view.fit(duration());break;
        }
        draw();
    }
    void monitor(float) {
        if (wavePath.empty()) return;
        auto available=audio::Service::get().state(wavePath).data;
        if (available!=wave) {wave=std::move(available);draw();}
    }
    struct Combined {std::vector<Ref<GameObject>> actors;std::vector<Frame> frames;std::string error;};
    Combined combine(LevelEditorLayer* l) {
        if (!l || !l->m_objects) return {{},{},"El editor no esta listo."};
        Combined out;
        std::vector<picker::workspace::Lane> lanes;
        std::unordered_set<GameObject*> used;
        for (auto const& track:bank->tracks) {
            if (track.mute) continue;
            for (auto const& ref:track.take.actors) {
                auto obj=ref.lock();
                if (!obj || !l->m_objects->containsObject(obj.data())) return {{},{},"Falta un objeto de una pista activa."};
                if (!used.insert(obj.data()).second) return {{},{},"El mismo objeto aparece en dos pistas activas. Silencia una o usa otra seleccion."};
                out.actors.push_back(std::move(obj));
            }
            auto keys=expand(track.take.frames,track.take.curves,track.take.easing==1,false);
            if (keys.size()<2) return {{},{},"Una pista necesita demasiados puntos de curva."};
            auto factor=track.length()/keys.back().at;
            for (auto& key:keys) key.at*=factor;
            lanes.push_back({std::move(keys),track.delay,false});
        }
        out.frames=picker::workspace::compose(lanes);
        if (out.frames.empty()) out.error="No hay pistas activas o la secuencia es demasiado grande.";
        return out;
    }
    void preview(CCObject*) {
        auto l=level.lock();if (!liveEditor(l.data())) return;
        auto data=combine(l.data());
        if (!data.error.empty()) {refresh(data.error);return;}
        if (auto r=Recorder::from(l.data());r && r->previewSequence(data.actors,std::move(data.frames),false,cursor)) onClose(nullptr);
        else refresh("No se pudo crear la vista previa.");
    }
    void render(CCObject*) {
        auto l=level.lock();if (!liveEditor(l.data())) return;
        auto data=combine(l.data());
        if (!data.error.empty()) {refresh(data.error);return;}
        std::vector<GameObject*> items;for (auto const& ref:data.actors) items.push_back(ref.data());
        auto result=bake(l.data(),items,data.frames,launch(data.frames),false,0);
        if (!result.error.empty()) {refresh(result.error);return;}
        Notification::create(fmt::format("{} triggers nativos creados.",result.objects),NotificationIcon::Success,3)->show();
        onClose(nullptr);
    }
    bool init(LevelEditorLayer* l,TimelineBank* state) {
        level=WeakRef<LevelEditorLayer>(l);bank=state;
        if (!surface(550,336,"Linea de tiempo multipista","KEYFRAMES   /   MEZCLA DE TOMAS Y EXPORTACION NATIVA",skin::mint)) return false;
        ruler=label("",97,248,8.5f,skin::mint);
        clips=CCDrawNode::create();m_mainLayer->addChild(clips,1);
        clipLabels=CCNode::create();m_mainLayer->addChild(clipLabels,2);
        head=CCDrawNode::create();m_mainLayer->addChild(head,3);
        for (std::size_t i=0;i<rows.size();++i) {
            rows[i]=chip("",101,218.f-23.f*float(i),157,19,menu_selector(MultitrackPanel::pick));
            rows[i].item->setTag(int(i));
        }
        constexpr std::array<const char*,5> navs={"<",">","+","-","Ajustar"};
        for (unsigned i=0;i<navs.size();++i)
            chip(navs[i],345.f+39.f*i,278,36,15,menu_selector(MultitrackPanel::nav)).item->setTag(i);
        label("PISTAS",33,271,9,skin::mint,true);
        label("AUDIO",144,235,8,skin::mint);
        cut_ui::TimelineTouch::attach(m_mainLayer,{184,92},{344,175},[this](CCPoint p){return takeTouch(p);},
            [this](CCPoint p,bool done,bool canceled){moveTouch(p,done,canceled);});
        name=TextInput::create(95,"Nombre","bigFont.fnt");name->setMaxCharCount(40);
        name->setPosition({68,82});m_mainLayer->addChild(name,2);
        delay=input(152,82,56,"0");label("Desfase (s)",151,103,8,skin::dim);
        chip("Guardar",215,82,60,20,menu_selector(MultitrackPanel::settings));
        muted=chip("",281,82,65,20,menu_selector(MultitrackPanel::mute));
        locked=chip("",353,82,72,20,menu_selector(MultitrackPanel::lock));
        chip("Editar poses",438,82,86,20,menu_selector(MultitrackPanel::edit));
        chip("Quitar",511,82,55,20,menu_selector(MultitrackPanel::remove));
        chip("Nueva toma",65,53,81,20,menu_selector(MultitrackPanel::newTake));
        chip("+ Pista",147,53,72,20,menu_selector(MultitrackPanel::add));
        chip("Actualizar pista",237,53,103,20,menu_selector(MultitrackPanel::updateTake));
        chip("Vista previa",345,53,97,20,menu_selector(MultitrackPanel::preview));
        primary(chip("Crear triggers",470,53,124,22,menu_selector(MultitrackPanel::render)),skin::mint);
        status=label("",22,24,9.f,skin::dim,true);
        if (auto t=Transport::from(l);t && !l->m_isPlatformer) {
            wavePath=t->audioPath();
            if (!wavePath.empty()) audio::Service::get().start(wavePath);
            schedule(schedule_selector(MultitrackPanel::monitor),.25f);
        }
        view.fit(duration());putInputs();refresh();return true;
    }
public:
    static void open() {
        auto l=LevelEditorLayer::get();if (!liveEditor(l)) return;
        auto bank=TimelineBank::forEditor(l->m_editorUI);if (!bank) return;
        auto p=new MultitrackPanel;if (!p->init(l,bank)) {delete p;return;}
        p->autorelease();p->setID("akiomae.editor-tools/multitrack");p->activate();
    }
};
