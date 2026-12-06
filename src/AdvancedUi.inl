class PatternPanel final : public WorkspacePopup {
    struct Settings {double radius=120.,end=120.,start=0.,angle=360.,seconds=2.;unsigned count=16;bool curve=false,spin=false,groups=false;};
    static Settings& prefs() {static Settings settings;return settings;}
    Transport* transport=nullptr;
    Recorder* recorder=nullptr;
    Settings options;
    TextInput *radius=nullptr,*lastRadius=nullptr,*start=nullptr,*angle=nullptr,*count=nullptr,*duration=nullptr;
    Chip circular,path,spin,groups,animate,choosePivot,clearPivot;
    CCLabelTTF *status=nullptr,*hint=nullptr,*pivotStatus=nullptr;
    CCDrawNode* diagram=nullptr;
    void read() {
        options.radius=number(radius,options.radius,0.,10000.);
        options.end=number(lastRadius,options.end,0.,10000.);
        options.start=number(start,options.start,-360.,360.);
        options.angle=number(angle,options.angle,-1440.,1440.);
        options.count=unsigned(std::lround(number(count,options.count,2.,120.)));
        options.seconds=number(duration,options.seconds,.1,30.);
        prefs()=options;
    }
    bool centerOfSelection(Vec& out) const {
        auto chosen=selection(transport->layer());
        std::vector<Pose> poses;
        for (auto obj:chosen) poses.push_back(poseOf(obj));
        out=center(poses);
        return !chosen.empty();
    }
    std::vector<picker::timeline::Anchor> calculate(bool baking=false) {
        if (options.curve) {
            auto points=pathPoints(*recorder);
            return repeat(points,options.count,options.spin,recorder->loop);
        }
        Vec picked{};
        if (!centerOfSelection(picked)) return {};
        auto pivot=transport->pivot().value_or(picked);
        auto first=options.start+(norm(picked-pivot)>.01?bearing(picked-pivot):0.);
        auto closed=std::abs(options.radius-options.end)<.01 && std::abs(options.angle)>=359.9 &&
            std::abs(std::remainder(options.angle,360.))<.01;
        auto amount=options.count;
        if (baking) amount=std::clamp(std::max<unsigned>(amount,1u+unsigned(std::ceil(std::abs(options.angle)/8.))),2u,150u);
        return orbit(pivot,options.radius,options.end,first,options.angle,amount,options.spin,baking || !closed);
    }
    void refresh() {
        paint(circular,!options.curve?0x493268:skin::button,skin::bright,!options.curve);
        paint(path,options.curve?0x493268:skin::button,skin::bright,options.curve);
        paint(spin,options.spin?0x493268:skin::button,skin::bright,options.spin);
        paint(groups,options.groups?0x493268:skin::button,skin::bright,options.groups);
        spin.text->setString(options.curve?"Orientar a la curva":"Girar cada copia");
        choosePivot.item->setEnabled(!options.curve);
        clearPivot.item->setEnabled(!options.curve && transport->pivot().has_value());
        animate.item->setEnabled(!options.curve);
        animate.item->setVisible(!options.curve);
        for (auto field:{radius,lastRadius,start,angle,duration}) field->setVisible(!options.curve);
        pivotStatus->setString(options.curve?"Distancia uniforme en el trazado":transport->pivot()?"Centro marcado en el editor":"Centro de la seleccion");
        bounded(hint,options.curve?"Usa la ruta de Keyframes (incluye las curvas).":"Combina radios para una espiral; el original queda intacto.",244);
        diagram->clear();
        auto anchors=calculate();
        if (anchors.empty()) {
            bounded(status,options.curve?"Graba primero una ruta con al menos dos posiciones diferentes.":"Selecciona los objetos que quieres repetir.",510);
            return;
        }
        auto left=anchors.front().p.x,right=left,bottom=anchors.front().p.y,top=bottom;
        for (auto const& point:anchors) {
            left=std::min(left,point.p.x);right=std::max(right,point.p.x);
            bottom=std::min(bottom,point.p.y);top=std::max(top,point.p.y);
        }
        auto scale=std::min(204./std::max(12.,right-left),103./std::max(12.,top-bottom));
        auto pos=[&](Vec p){return CCPoint{float(415+(p.x-(left+right)*.5)*scale),float(152+(p.y-(bottom+top)*.5)*scale)};};
        for (std::size_t i=0;i<anchors.size();++i) {
            auto p=pos(anchors[i].p);
            if (i) diagram->drawSegment(pos(anchors[i-1].p),p,.5f,ccc4f(.52f,.41f,.73f,.6f));
            diagram->drawDot(p,i==0?3.1f:2.15f,i==0?ccc4f(.52f,1,.82f,1):ccc4f(.82f,.68f,1,.94f));
            if (options.spin) {
                auto v=rotate({6.,0},anchors[i].angle);
                diagram->drawSegment(p,{p.x+float(v.x),p.y+float(v.y)},.45f,ccc4f(.81f,.69f,1,.7f));
            }
        }
        bounded(status,fmt::format("{} posiciones propuestas, antes de omitir duplicados o la pose original.",anchors.size()),504);
    }
    void mode(CCObject* sender) {read();options.curve=static_cast<CCNode*>(sender)->getTag()!=0;prefs()=options;refresh();}
    void toggleSpin(CCObject*) {read();options.spin=!options.spin;prefs()=options;refresh();}
    void toggleGroups(CCObject*) {read();options.groups=!options.groups;prefs()=options;refresh();}
    void previewPattern(CCObject*) {read();refresh();}
    void pivot(CCObject*) {
        if (options.curve) return;
        read();transport->pickPivot();onClose(nullptr);
        Notification::create("Haz clic en el lienzo para fijar el centro del patron.",NotificationIcon::Info,4.f)->show();
    }
    void resetPivot(CCObject*) {transport->resetPivot();refresh();}
    void apply(CCObject*) {
        read();
        auto out=copyPattern(transport->layer(),calculate(),options.groups);
        if (!out.error.empty()) {bounded(status,out.error,501);return;}
        onClose(nullptr);
        Notification::create(fmt::format("{} objetos creados. Ctrl+Z para deshacer.",out.objects),NotificationIcon::Success,4.f)->show();
    }
    void orbitTake(CCObject*) {
        read();
        Vec picked{};
        if (options.curve || !centerOfSelection(picked)) {bounded(status,"Selecciona primero los objetos para la orbita.",500);return;}
        auto pivot=transport->pivot().value_or(picked);
        auto first=options.start+(norm(picked-pivot)>.01?bearing(picked-pivot):0.);
        auto amount=std::clamp(std::max<unsigned>(options.count,1u+unsigned(std::ceil(std::abs(options.angle)/8.))),2u,150u);
        if (!prepareOrbit(*recorder,pivot,options.radius,options.end,first,options.angle,amount,options.seconds,options.spin)) {
            bounded(status,recorder->status,503);return;
        }
        onClose(nullptr);tools_ui::open(Tool::Animation);
    }
    bool init(Transport* t,Recorder* r) {
        transport=t;recorder=r;options=prefs();
        if (!surface(560,320,"Generador de patrones","CIRCULAR, ESPIRAL Y REPETICION SOBRE UNA CURVA",hues[5])) return false;
        help(GuidePage::Patterns,Tool::Patterns);
        circular=chip("Circular / espiral",147,250,266,23,menu_selector(PatternPanel::mode));circular.item->setTag(0);
        path=chip("Repetir sobre una curva",413,250,260,23,menu_selector(PatternPanel::mode));path.item->setTag(1);
        skin::round(m_background,12,49,260,182,8,skin::panel,skin::border,.4f);
        skin::round(m_background,282,49,266,182,8,skin::panel,skin::border,.4f);
        label("CONFIGURACION",24,216,8.5f,hues[5],true);
        label("VISTA PREVIA",295,216,8.5f,hues[5],true);
        label("Copias",25,190,9.f,skin::dim,true);
        count=input(111,190,67,std::to_string(options.count));
        spin=chip("",195,189,119,20,menu_selector(PatternPanel::toggleSpin));
        label("Radios   /   inicio - final",25,160,8.5f,skin::dim,true);
        radius=input(168,160,59,fmt::format("{:g}",options.radius));
        lastRadius=input(232,160,59,fmt::format("{:g}",options.end));
        label("Angulo inicial / giro / s",25,132,8.5f,skin::dim,true);
        start=input(145,131,43,fmt::format("{:g}",options.start));
        angle=input(190,131,46,fmt::format("{:g}",options.angle));
        duration=input(236,131,43,fmt::format("{:g}",options.seconds));
        groups=chip("Vincular grupos originales",103,99,158,20,menu_selector(PatternPanel::toggleGroups));
        chip("Ver",219,99,65,20,menu_selector(PatternPanel::previewPattern));
        choosePivot=chip("Marcar centro",76,69,103,20,menu_selector(PatternPanel::pivot));
        clearPivot=chip("Centrar en seleccion",191,69,120,20,menu_selector(PatternPanel::resetPivot));
        diagram=CCDrawNode::create();m_mainLayer->addChild(diagram);
        pivotStatus=label("",294,210-12,8.5f,skin::dim,true);
        hint=label("",294,94,8.f,skin::dim,true);
        animate=chip("Animar orbita",353,69,117,22,menu_selector(PatternPanel::orbitTake));
        primary(chip("Crear copias",478,69,117,22,menu_selector(PatternPanel::apply)),hues[5]);
        status=label("",24,25,8.7f,skin::dim,true);
        refresh();
        return true;
    }
public:
    static void open() {
        auto editor=LevelEditorLayer::get();
        auto t=Transport::from(editor);auto r=Recorder::from(editor);
        if (!t || !r || t->testing()) return;
        auto node=new PatternPanel;
        if (!node->init(t,r)) {delete node;return;}
        node->autorelease();node->setID("akiomae.color-picker/patterns");node->activate();
    }
};

class RhythmPanel final : public WorkspacePopup {
    TextInput *bpm=nullptr,*offset=nullptr,*division=nullptr;
    Chip visible,snap;
    CCLabelTTF* status=nullptr;
    bool on=false,quantize=false;
    void refresh() {
        visible.text->setString(on?"Marcadores visibles":"Marcadores ocultos");
        snap.text->setString(quantize?"Ajuste al pulso: si":"Ajuste al pulso: no");
        paint(visible,on?0x493268:skin::button,skin::bright,on);
        paint(snap,quantize?0x493268:skin::button,skin::bright,quantize);
    }
    void showMarks(CCObject*) {on=!on;refresh();}
    void snapPose(CCObject*) {quantize=!quantize;refresh();}
    void save(CCObject*) {
        auto speed=number(bpm,120.,20.,400.);
        auto phase=number(offset,0.,-120.,120.);
        auto div=int(std::lround(number(division,1.,1.,8.)));
        auto mod=Mod::get();
        mod->setSavedValue<double>("rhythm-bpm",speed);
        mod->setSavedValue<double>("rhythm-offset",phase);
        mod->setSavedValue<int>("rhythm-division",div);
        mod->setSavedValue<bool>("rhythm-visible",on);
        mod->setSavedValue<bool>("rhythm-snap",quantize);
        Notification::create("Preferencias de ritmo guardadas.",NotificationIcon::Success)->show();
        onClose(nullptr);
    }
    bool init(Transport* transport) {
        if (!surface(460,248,"Marcadores de ritmo","TEMPO MANUAL   /   GUIAS EN EL LIENZO",hues[6])) return false;
        help(GuidePage::Studio,Tool::Rhythm);
        auto mod=Mod::get();
        on=mod->getSavedValue<bool>("rhythm-visible",false);
        quantize=mod->getSavedValue<bool>("rhythm-snap",false);
        skin::round(m_background,12,51,436,133,8,skin::panel,skin::border,.4f);
        label("BPM",90,164,9.3f,skin::dim);
        label("Primer pulso (s)",229,164,9.3f,skin::dim);
        label("Subdivisiones",370,164,9.3f,skin::dim);
        bpm=input(90,140,91,fmt::format("{:g}",mod->getSavedValue<double>("rhythm-bpm",120.)));
        offset=input(229,140,91,fmt::format("{:g}",mod->getSavedValue<double>("rhythm-offset",0.)));
        division=input(370,140,91,std::to_string(mod->getSavedValue<int>("rhythm-division",1)));
        visible=chip("",119,106,176,21,menu_selector(RhythmPanel::showMarks));
        snap=chip("",340,106,176,21,menu_selector(RhythmPanel::snapPose));
        primary(chip("Guardar y volver al editor",230,70,392,23,menu_selector(RhythmPanel::save)),hues[6]);
        status=label("",23,25,8.2f,skin::dim,true);
        bounded(status,transport->layer()->m_isPlatformer?"Las guias del lienzo requieren un nivel clasico; el ajuste de poses sigue disponible.":
            "Indica el BPM de la cancion y su desfase. Las guias respetan los portales de velocidad.",406);
        refresh();return true;
    }
public:
    static void open() {
        auto transport=Transport::from(LevelEditorLayer::get());
        if (!transport) return;
        auto node=new RhythmPanel;
        if (!node->init(transport)) {delete node;return;}
        node->autorelease();node->setID("akiomae.color-picker/rhythm");node->activate();
    }
};

class InspectorPanel final : public WorkspacePopup {
    Transport* transport=nullptr;
    TextInput* filter=nullptr;
    CCLabelTTF* status=nullptr;
    std::array<Chip,6> rows{};
    std::vector<Transport::Trigger> hits;
    std::size_t page=0;
    static char const* name(int id) {
        switch(id) {
            case 901:return "Move";case 1346:return "Rotate";case 1007:return "Alpha";
            case 1006:return "Pulse";case 899:return "Color";case 1268:return "Spawn";
            case 1049:return "Toggle";case 1347:return "Follow";case 1616:return "Stop";
            case 2067:return "Scale";case 3033:return "Keyframe Animation";case 3602:return "Song";
            default:return "Trigger";
        }
    }
    static std::string lower(std::string text) {
        for (auto& c:text) if (c>='A' && c<='Z') c=static_cast<char>(c-'A'+'a');
        return text;
    }
    void refresh(float=0.f) {
        hits.clear();
        auto query=lower(filter->getString());
        for (auto i=transport->trace().rbegin();i!=transport->trace().rend();++i) {
            auto row=lower(fmt::format("{} #{} grupo {}",name(i->id),i->id,i->group));
            if (query.empty() || row.find(query)!=std::string::npos) hits.push_back(*i);
        }
        auto pages=std::max<std::size_t>(1,(hits.size()+rows.size()-1)/rows.size());
        page=std::min(page,pages-1);
        for (std::size_t i=0;i<rows.size();++i) {
            auto at=page*rows.size()+i;
            auto& row=rows[i];
            row.item->setVisible(at<hits.size());row.item->setEnabled(at<hits.size());
            if (at>=hits.size()) continue;
            auto const& hit=hits[at];
            bounded(row.text,fmt::format("{:.3f} s    {} #{}    /    Grupo {}    /    X {:.0f}",hit.at,name(hit.id),hit.id,hit.group,hit.point.x),470);
        }
        bounded(status,hits.empty()?"No hay coincidencias. Ejecuta la vista previa naranja para registrar triggers.":
            fmt::format("{} activaciones   /   Pagina {}/{}   /   Pulsa un evento para centrarlo",hits.size(),page+1,pages),490);
    }
    void pick(CCObject* sender) {
        auto at=page*rows.size()+std::size_t(static_cast<CCNode*>(sender)->getTag());
        if (at<hits.size()) {transport->inspectAt(hits[at].point);onClose(nullptr);}
    }
    void prev(CCObject*) {if (page) --page;refresh();}
    void next(CCObject*) {if ((page+1)*rows.size()<hits.size()) ++page;refresh();}
    void clear(CCObject*) {transport->clearTrace();page=0;refresh();}
    void testSelected(CCObject*) {
        auto level=transport->layer();
        auto chosen=level && level->m_editorUI?level->m_editorUI->getSelectedObjects():nullptr;
        auto trigger=chosen && chosen->count()==1?typeinfo_cast<EffectGameObject*>(chosen->objectAtIndex(0)):nullptr;
        if (transport->testing()) {bounded(status,"Deten el playtest antes de probar un trigger aislado.",490);return;}
        if (!trigger || !trigger->isTrigger()) {bounded(status,"Selecciona un solo trigger en el editor y vuelve al inspector.",490);return;}
        auto player=transport;
        if (!player->probe(trigger)) {bounded(status,"Este trigger necesita la prueba del nivel completo.",490);return;}
        onClose(nullptr);
    }
    bool init(Transport* t) {
        transport=t;
        if (!surface(529,318,"Inspector de triggers","ACTIVACIONES REALES   /   ULTIMOS 512 EVENTOS",hues[7])) return false;
        help(GuidePage::Test,Tool::Inspector);
        label("Filtrar por nombre, ID o grupo",24,245,9.f,skin::dim,true);
        filter=input(365,246,232,"",false);
        filter->setFilter("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 #_-");
        for (std::size_t i=0;i<rows.size();++i) {
            rows[i]=chip("",264,216.f-float(i)*26.f,501,21,menu_selector(InspectorPanel::pick));
            rows[i].item->setTag(static_cast<int>(i));
        }
        chip("<",49,55,55,19,menu_selector(InspectorPanel::prev));
        chip("Limpiar",144,55,102,19,menu_selector(InspectorPanel::clear));
        primary(chip("Probar seleccion",324,55,217,19,menu_selector(InspectorPanel::testSelected)),hues[7]);
        chip(">",482,55,55,19,menu_selector(InspectorPanel::next));
        status=label("",24,24,8.5f,skin::dim,true);
        refresh();
        schedule(schedule_selector(InspectorPanel::refresh),.22f);
        return true;
    }
public:
    static void open() {
        auto t=Transport::from(LevelEditorLayer::get());
        if (!t) return;
        auto node=new InspectorPanel;
        if (!node->init(t)) {delete node;return;}
        node->autorelease();node->setID("akiomae.color-picker/trigger-inspector");node->activate();
    }
};

class TemplatePanel final : public WorkspacePopup {
    Recorder* recorder=nullptr;
    TextInput* field=nullptr;
    CCLabelTTF* status=nullptr;
    std::vector<SavedTake> library;
    std::array<Chip,5> rows{};
    Chip loadButton,removeButton;
    std::size_t page=0;
    std::optional<std::size_t> picked,confirm;
    void refresh() {
        auto pages=std::max<std::size_t>(1,(library.size()+rows.size()-1)/rows.size());
        page=std::min(page,pages-1);
        for (std::size_t i=0;i<rows.size();++i) {
            auto at=page*rows.size()+i;
            auto& row=rows[i];
            row.item->setVisible(at<library.size());row.item->setEnabled(at<library.size());
            if (at>=library.size()) continue;
            auto const& take=library[at];
            bounded(row.text,fmt::format("{}   /   {} poses   /   {:.2f} s   /   {} objetos",take.name,take.frames.size(),
                take.frames.back().at,take.frames.front().poses.size()),487);
            paint(row,picked==at?0x493268:skin::button,skin::bright,picked==at);
        }
        auto enabled=picked && *picked<library.size();
        loadButton.item->setEnabled(enabled);
        removeButton.item->setEnabled(enabled);
        removeButton.text->setString(confirm?"Confirmar borrado":"Borrar");
        bounded(status,fmt::format("{} plantillas locales   /   Pagina {}/{}   /   La carga no modifica el nivel.",library.size(),page+1,pages),493);
    }
    void pick(CCObject* sender) {
        auto at=page*rows.size()+std::size_t(static_cast<CCNode*>(sender)->getTag());
        if (at<library.size()) {picked=at;confirm.reset();refresh();}
    }
    void prev(CCObject*) {if (page) --page;confirm.reset();refresh();}
    void next(CCObject*) {if ((page+1)*rows.size()<library.size()) ++page;confirm.reset();refresh();}
    void save(CCObject*) {
        std::string error;
        if (!Takes::store(field->getString(),*recorder,error)) {bounded(status,error,492);return;}
        library=Takes::load();picked.reset();confirm.reset();page=(library.size()-1)/rows.size();refresh();
        bounded(status,"Plantilla guardada. Puedes aplicarla en otro nivel.",492);
    }
    void restore(CCObject*) {
        if (!picked || *picked>=library.size()) return;
        std::string error;
        if (!Takes::apply(library[*picked],*recorder,error)) {bounded(status,error,492);return;}
        onClose(nullptr);openTool();
    }
    static void openTool() {tools_ui::open(Tool::Animation);}
    void erase(CCObject*) {
        if (!picked || *picked>=library.size()) return;
        if (confirm!=picked) {confirm=picked;refresh();return;}
        auto next=library;
        next.erase(next.begin()+static_cast<std::ptrdiff_t>(*picked));
        if (!Takes::write(next)) {bounded(status,"No se pudo actualizar la biblioteca.",492);return;}
        library=std::move(next);picked.reset();confirm.reset();refresh();
    }
    bool init(Recorder* r) {
        recorder=r;library=Takes::load();
        if (!surface(530,309,"Plantillas reutilizables","BIBLIOTECA LOCAL DE ANIMACIONES   /   SIN IDS DE GRUPO",hues[8])) return false;
        help(GuidePage::Studio,Tool::Templates);
        field=input(164,235,322,"",false);
        field->setPlaceholder("Nombre de la plantilla");
        primary(chip("Guardar toma actual",419,235,177,22,menu_selector(TemplatePanel::save)),hues[8]);
        for (std::size_t i=0;i<rows.size();++i) {
            rows[i]=chip("",265,205.f-float(i)*27.f,501,22,menu_selector(TemplatePanel::pick));
            rows[i].item->setTag(static_cast<int>(i));
        }
        chip("<",40,57,49,21,menu_selector(TemplatePanel::prev));
        primary(loadButton=chip("Cargar en seleccion",175,57,200,21,menu_selector(TemplatePanel::restore)),hues[8]);
        removeButton=chip("Borrar",366,57,169,21,menu_selector(TemplatePanel::erase));
        chip(">",488,57,49,21,menu_selector(TemplatePanel::next));
        status=label("",23,25,8.4f,skin::dim,true);
        refresh();return true;
    }
public:
    static void open() {
        auto r=Recorder::current();
        if (!r || !r->layer() || r->layer()->m_playbackMode!=PlaybackMode::Not) return;
        auto node=new TemplatePanel;
        if (!node->init(r)) {delete node;return;}
        node->autorelease();node->setID("akiomae.color-picker/templates");node->activate();
    }
};
