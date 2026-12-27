class SpacingPanel final : public WorkspacePopup {
    std::vector<Ref<GameObject>> actors;
    std::vector<Pose> original;
    Slider *horizontal=nullptr,*vertical=nullptr;
    Chip alignX,alignY;
    CCDrawNode* preview=nullptr;
    CCLabelTTF *count=nullptr,*status=nullptr,*hValue=nullptr,*vValue=nullptr;
    std::vector<Pose> result() const {
        auto out=distributeAxis(original,0,std::max(1.,horizontal?horizontal->getValue()*320.:80.));
        if (vertical) out=distributeAxis(out,1,std::max(1.,vertical->getValue()*320.));
        return out;
    }
    double averageGap(unsigned axis) const {
        std::vector<double> values;
        values.reserve(original.size());
        for (auto const& pose:original) values.push_back(axis?pose.p.y:pose.p.x);
        std::ranges::sort(values);
        double total=0.;
        unsigned count=0;
        for (std::size_t i=1;i<values.size();++i) {
            auto gap=values[i]-values[i-1];
            if (gap>1.) {total+=gap;++count;}
        }
        return count?total/count:0.;
    }
    void refresh() {
        if (!preview) return;
        preview->clear();
        auto poses=result();
        count->setString(fmt::format("{} objetos",actors.size()).c_str());
        hValue->setString(fmt::format("{:.0f}",horizontal->getValue()*320.).c_str());
        vValue->setString(fmt::format("{:.0f}",vertical->getValue()*320.).c_str());
        auto all=original;
        all.insert(all.end(),poses.begin(),poses.end());
        if (all.empty()) return;
        auto left=all.front().p.x,right=left,bottom=all.front().p.y,top=bottom;
        for (auto const& pose:all) {left=std::min(left,pose.p.x);right=std::max(right,pose.p.x);bottom=std::min(bottom,pose.p.y);top=std::max(top,pose.p.y);}
        auto scale=std::min(145./std::max(20.,right-left),66./std::max(20.,top-bottom));
        auto centerPoint=Vec{(left+right)*.5,(bottom+top)*.5};
        auto at=[&](Vec p){return CCPoint{float(414+(p.x-centerPoint.x)*scale),float(138+(p.y-centerPoint.y)*scale)};};
        for (std::size_t i=0;i<original.size();++i) {
            auto from=at(original[i].p),to=at(poses[i].p);
            preview->drawDot(from,2.1f,ccc4f(.64f,.59f,.72f,.75f));
            preview->drawSegment(from,to,.7f,ccc4f(.62f,.52f,.83f,.5f));
            preview->drawDot(to,2.8f,ccc4f(.54f,1.f,.83f,.98f));
        }
    }
    void onSlider(CCObject*) {refresh();}
    bool applyPoses(std::span<Pose const> poses,char const* result) {
        auto layer=picker::preview::editorLayer();
        auto selected=selection(layer);
        if (!layer || selected.size()!=actors.size() || poses.size()!=actors.size()) {
            bounded(status,"La seleccion cambio. Cierra y abre de nuevo la herramienta.",490);return false;
        }
        for (std::size_t i=0;i<actors.size();++i) if (actors[i].data()!=selected[i] || !equal(poseOf(selected[i]),original[i],.04)) {
            bounded(status,"Un objeto se movio durante la vista previa. No se aplicaron cambios.",490);return false;
        }
        auto array=CCArray::create();
        for (auto const& actor:actors) array->addObject(actor.data());
        layer->m_editorUI->deselectAll();layer->m_editorUI->selectObjects(array,true);
        layer->m_editorUI->createUndoObject(UndoCommand::Transform,true);
        for (std::size_t i=0;i<actors.size();++i) setPose(layer,actors[i].data(),poses[i]);
        layer->updateVisibility(0.f);
        onClose(nullptr);
        Notification::create(fmt::format("{} objetos {}. Ctrl+Z para deshacer.",actors.size(),result),NotificationIcon::Success,3.f)->show();
        return true;
    }
    void apply(CCObject*) {auto poses=result();applyPoses(poses,"distribuidos");}
    void align(CCObject* sender) {
        auto axis=static_cast<CCNode*>(sender)->getTag()==0?0u:1u;
        auto poses=alignCenters(original,axis);
        applyPoses(poses,axis?"alineados en Y":"alineados en X");
    }
    bool init() override {
        if (!surface(535,299,"Distribuir objetos","ESPACIADO EN FILA Y COLUMNA   /   VISTA PREVIA ANTES DE APLICAR",skin::mint)) return false;
        auto layer=picker::preview::editorLayer();
        auto chosen=selection(layer);
        if (!layer || chosen.size()<2 || chosen.size()>1200) {
            label("Selecciona al menos dos objetos en el editor y vuelve a abrir.",24,153,10.f,skin::warn,true);
            chip("Cerrar",486,43,67,21,menu_selector(SpacingPanel::closeTap));return true;
        }
        for (auto object:chosen) {actors.emplace_back(object);original.push_back(poseOf(object));}
        skin::round(m_background,12,49,284,181,9,skin::panel,skin::border,.45f);
        skin::round(m_background,305,49,218,181,9,skin::panel,skin::border,.45f);
        count=label("",24,211,10.f,skin::bright,true);
        label("Separacion horizontal (centro a centro)",24,187,8.5f,skin::dim,true);
        horizontal=Slider::create(this,menu_selector(SpacingPanel::onSlider),.72f);
        if (!horizontal) return false;
        horizontal->setPosition({145,169});horizontal->setValue(float(std::clamp(averageGap(0)/320.,0.,1.)));
        horizontal->setLiveDragging(true);m_mainLayer->addChild(horizontal,1);
        hValue=label("80",278,169,8.8f,skin::mint);
        label("Separacion vertical (centro a centro)",24,145,8.5f,skin::dim,true);
        vertical=Slider::create(this,menu_selector(SpacingPanel::onSlider),.72f);
        if (!vertical) return false;
        vertical->setPosition({145,127});vertical->setValue(float(std::clamp(averageGap(1)/320.,0.,1.)));
        vertical->setLiveDragging(true);m_mainLayer->addChild(vertical,1);
        vValue=label("80",278,127,8.8f,skin::mint);
        label("Centros alineados sin cambiar la otra coordenada.",24,92,8.2f,skin::dim,true);
        alignX=chip("Alinear centros X",106,73,129,20,menu_selector(SpacingPanel::align));alignX.item->setTag(0);
        alignY=chip("Alinear centros Y",239,73,129,20,menu_selector(SpacingPanel::align));alignY.item->setTag(1);
        preview=CCDrawNode::create();m_mainLayer->addChild(preview,1);
        label("Original → resultado",414,208,8.5f,skin::bright);
        status=label("",24,25,8.7f,skin::dim,true);
        chip("Aplicar distribucion",420,42,155,21,menu_selector(SpacingPanel::apply));
        refresh();return true;
    }
public:
    static void open() {
        auto node=new SpacingPanel;
        if (!node->init()) {delete node;return;}
        node->autorelease();node->setID("akiomae.editor-tools/spacing");node->activate();
    }
};

class PatternPanel final : public WorkspacePopup {
    struct Settings {double radius=120.,end=120.,start=0.,angle=360.,seconds=2.,gapX=80.,gapY=80.;unsigned count=16,columns=4,rows=4;int mode=0;bool spin=false,groups=false;};
    static Settings& prefs() {static Settings settings;return settings;}
    Transport* transport=nullptr;
    Recorder* recorder=nullptr;
    Settings options;
    TextInput *radius=nullptr,*lastRadius=nullptr,*start=nullptr,*angle=nullptr,*count=nullptr,*duration=nullptr,*gridRows=nullptr;
    Chip circular,path,grid,spin,groups,animate,choosePivot,clearPivot,connectButton;
    CCLabelTTF *countLabel=nullptr,*rowsLabel=nullptr,*spacingLabel=nullptr,*radiusLabel=nullptr,*angleLabel=nullptr;
    CCLabelTTF *status=nullptr,*hint=nullptr,*pivotStatus=nullptr;
    CCDrawNode* diagram=nullptr;
    void read() {
        if (options.mode==2) {
            options.gapX=number(radius,options.gapX,-10000.,10000.);
            options.gapY=number(lastRadius,options.gapY,-10000.,10000.);
        } else {
            options.radius=number(radius,options.radius,0.,10000.);
            options.end=number(lastRadius,options.end,0.,10000.);
        }
        options.start=number(start,options.start,-360.,360.);
        options.angle=number(angle,options.angle,-1440.,1440.);
        if (options.mode==2) options.columns=unsigned(std::lround(number(count,options.columns,1.,20.)));
        else options.count=unsigned(std::lround(number(count,options.count,2.,120.)));
        options.rows=unsigned(std::lround(number(gridRows,options.rows,1.,20.)));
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
        if (options.mode==1) {
            auto draft=CurveStampDraft::from(transport->layer());
            return draft?draft->selectedPath(options.count,options.spin):std::vector<picker::timeline::Anchor>{};
        }
        Vec picked{};
        if (!centerOfSelection(picked)) return {};
        if (options.mode==2) return gridPattern(picked,options.columns,options.rows,options.gapX,options.gapY);
        auto pivot=transport->pivot().value_or(picked);
        auto first=options.start+(norm(picked-pivot)>.01?bearing(picked-pivot):0.);
        auto closed=std::abs(options.radius-options.end)<.01 && std::abs(options.angle)>=359.9 &&
            std::abs(std::remainder(options.angle,360.))<.01;
        auto amount=options.count;
        if (baking) amount=std::clamp(std::max<unsigned>(amount,1u+unsigned(std::ceil(std::abs(options.angle)/8.))),2u,150u);
        return orbit(pivot,options.radius,options.end,first,options.angle,amount,options.spin,baking || !closed);
    }
    void refresh() {
        paint(circular,options.mode==0?0x493268:skin::button,skin::bright,options.mode==0);
        paint(path,options.mode==1?0x493268:skin::button,skin::bright,options.mode==1);
        paint(grid,options.mode==2?0x493268:skin::button,skin::bright,options.mode==2);
        paint(spin,options.spin?0x493268:skin::button,skin::bright,options.spin);
        paint(groups,options.groups?0x493268:skin::button,skin::bright,options.groups);
        spin.text->setString(options.mode==1?"Orientar a la curva":"Girar cada copia");
        auto isGrid=options.mode==2,isCurve=options.mode==1;
        choosePivot.item->setEnabled(!isCurve && !isGrid);
        clearPivot.item->setEnabled(!isCurve && !isGrid && transport->pivot().has_value());
        animate.item->setEnabled(!isCurve && !isGrid);
        animate.item->setVisible(!isCurve && !isGrid);
        connectButton.item->setVisible(isCurve);connectButton.item->setEnabled(isCurve);
        spin.item->setVisible(!isGrid);
        for (auto field:{start,angle,duration}) field->setVisible(!isCurve && !isGrid);
        for (auto field:{radius,lastRadius}) field->setVisible(!isCurve);
        gridRows->setVisible(isGrid);rowsLabel->setVisible(isGrid);spacingLabel->setVisible(isGrid);
        spacingLabel->setString("Cuadricula centrada en la seleccion");
        radiusLabel->setString(isGrid?"Separacion X / Y":"Radios   /   inicio - final");
        angleLabel->setVisible(!isGrid);countLabel->setString(isGrid?"Columnas":"Copias");
        radius->setString(fmt::format("{:g}",isGrid?options.gapX:options.radius).c_str());
        lastRadius->setString(fmt::format("{:g}",isGrid?options.gapY:options.end).c_str());
        count->setString(std::to_string(isGrid?options.columns:options.count).c_str());
        gridRows->setString(std::to_string(options.rows).c_str());
        pivotStatus->setString(isCurve?"Distancia uniforme en el trazado":isGrid?"Cuadricula centrada en la seleccion":transport->pivot()?"Centro marcado en el editor":"Centro de la seleccion");
        bounded(hint,isCurve?"Usa la curva seleccionada en el lienzo.":isGrid?"La copia original ocupa la celda central mas cercana.":"Usa 90 o 180 grados para un arco, o 360 para un circulo.",244);
        diagram->clear();
        auto anchors=calculate();
        if (anchors.empty()) {
            bounded(status,isCurve?"Dibuja una curva primero o usa Unir dos objetos.":"Selecciona los objetos que quieres repetir.",510);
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
    void mode(CCObject* sender) {read();options.mode=static_cast<CCNode*>(sender)->getTag();prefs()=options;refresh();}
    void toggleSpin(CCObject*) {read();options.spin=!options.spin;prefs()=options;refresh();}
    void toggleGroups(CCObject*) {read();options.groups=!options.groups;prefs()=options;refresh();}
    void previewPattern(CCObject*) {read();refresh();}
    void pivot(CCObject*) {
        if (options.mode!=0) return;
        read();transport->pickPivot();onClose(nullptr);
        Notification::create("Haz clic en el lienzo para fijar el centro del patron.",NotificationIcon::Info,4.f)->show();
    }
    void resetPivot(CCObject*) {transport->resetPivot();refresh();}
    void connect(CCObject*) {
        read();
        auto draft=CurveStampDraft::from(transport->layer());
        if (!draft) return;
        if (!draft->begin(std::max(3u,options.count))) {bounded(status,draft->status,500);return;}
        focusCurve(CurveOwner::Stamp);draft->setEditing(true);
        onClose(nullptr);
        Notification::create("Ajusta la union en el lienzo. Ctrl+clic divide; el boton Play genera las copias.",NotificationIcon::Info,4.f)->show();
    }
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
        if (options.mode!=0 || !centerOfSelection(picked)) {bounded(status,"Selecciona los objetos y usa la vista circular para crear una orbita.",500);return;}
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
        circular=chip("Circular / espiral",103,250,168,23,menu_selector(PatternPanel::mode));circular.item->setTag(0);
        path=chip("Sobre curva",280,250,168,23,menu_selector(PatternPanel::mode));path.item->setTag(1);
        grid=chip("Cuadricula",457,250,168,23,menu_selector(PatternPanel::mode));grid.item->setTag(2);
        skin::round(m_background,12,49,260,182,8,skin::panel,skin::border,.4f);
        skin::round(m_background,282,49,266,182,8,skin::panel,skin::border,.4f);
        label("CONFIGURACION",24,216,8.5f,hues[5],true);
        label("VISTA PREVIA",295,216,8.5f,hues[5],true);
        countLabel=label("Copias",25,190,9.f,skin::dim,true);
        count=input(111,190,67,std::to_string(options.mode==2?options.columns:options.count));
        rowsLabel=label("Filas",164,190,9.f,skin::dim,true);gridRows=input(232,190,52,std::to_string(options.rows));
        rowsLabel->setVisible(false);gridRows->setVisible(false);
        spin=chip("",195,189,119,20,menu_selector(PatternPanel::toggleSpin));
        radiusLabel=label("Radios   /   inicio - final",25,160,8.5f,skin::dim,true);
        radius=input(168,160,59,fmt::format("{:g}",options.radius));
        lastRadius=input(232,160,59,fmt::format("{:g}",options.end));
        spacingLabel=label("Separacion X/Y",25,132,8.5f,skin::dim,true);spacingLabel->setVisible(false);
        angleLabel=label("Angulo inicial / giro / s",25,132,8.5f,skin::dim,true);
        radius->setString(fmt::format("{:g}",options.mode==2?options.gapX:options.radius).c_str());
        lastRadius->setString(fmt::format("{:g}",options.mode==2?options.gapY:options.end).c_str());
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
        connectButton=chip("Unir dos objetos",353,69,117,22,menu_selector(PatternPanel::connect));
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
        node->autorelease();node->setID("akiomae.editor-tools/patterns");node->activate();
    }
};

class SpectrumPanel final : public WorkspacePopup {
    WeakRef<Transport> transport;
    SpectrumSettings settings;
    Chip layout,palette,spin,make;
    TextInput *start=nullptr,*length=nullptr,*scale=nullptr,*gain=nullptr,*bass=nullptr;
    CCDrawNode* art=nullptr;
    CCLabelTTF* status=nullptr;
    double clock=0.;
    std::string path;
    bool making=false;
    void update(float dt) {
        auto t=transport.lock();
        if (!t) return;
        auto state=audio::Service::get().state(path);
        settings.start=number(start,0,0,1200);settings.duration=number(length,8,.5,30);
        settings.size=number(scale,120,30,640);settings.gain=number(gain,1,.15,3);
        settings.bass=number(bass,1.35,.2,4.);
        auto sourceTime=settings.start+audio::offset(t->layer());
        auto ok=state.data && sourceTime>=0 && sourceTime<state.data->duration();
        make.item->setEnabled(bool(ok));
        paint(make,ok?skin::mint:skin::button,ok?skin::surface:skin::dim);
        bounded(status,path.empty()?"Descarga la cancion del nivel para analizarla.":
            state.loading?"Analizando el archivo de audio en segundo plano...":
            !state.data?"Analisis no disponible. Puedes reintentarlo.":
            !ok?"El inicio esta fuera de la cancion.":
            fmt::format("Audio listo: {:.1f} s. Selecciona una decoracion para generar.",state.data->duration()),336);
        layout.text->setString(settings.layout==0?"Barras":settings.layout==1?"Circular":"Lineal");
        constexpr char const* colors[]={"Color original","Aurora","Atardecer"};
        palette.text->setString(colors[settings.palette]);
        spin.item->setVisible(settings.layout==1);spin.item->setEnabled(settings.layout==1);
        spin.text->setString(settings.spin?"Giro: Si":"Giro: No");
        art->clear();
        clock=std::fmod(clock+std::clamp<double>(dt,0,.08),settings.duration);
        auto visual=settings;visual.size=124.;
        auto origin=CCPoint{373,120};
        if (settings.layout!=1) origin.y-=21;
        for (unsigned i=0;i<8;++i) {
            auto p=spectrumOrigin(visual,i),dir=spectrumDirection(settings.layout,i);
            auto h=ok?spectrumValue(*state.data,visual,i,sourceTime+clock):3.;
            auto a=origin+CCPoint{float(p.x),float(p.y)},b=a+CCPoint{float(dir.x*h),float(dir.y*h)};
            auto swatch=visual.palette?spectrumPalettes[visual.palette-1][i/2]:RGB{125,232,219};
            auto ink=ccc4f(swatch.r/255.f,swatch.g/255.f,swatch.b/255.f,.96f);
            if (settings.layout!=2) art->drawSegment(a,b,settings.layout==0?4.f:2.f,ink);
            art->drawDot(b,settings.layout==0?3.f:2.8f,ink);
        }
    }
    void nextLayout(CCObject*) {settings.layout=(settings.layout+1)%3;update(0);}
    void nextPalette(CCObject*) {settings.palette=(settings.palette+1)%3;update(0);}
    void spinRing(CCObject*) {settings.spin=!settings.spin;update(0);}
    void analyzeSong(CCObject*) {
        auto t=transport.lock();if (!t) return;
        path=t->audioPath(true);
        if (!path.empty() && !audio::Service::get().start(path))
            Notification::create("Termina primero el analisis en curso.",NotificationIcon::Info)->show();
        update(0);
    }
    void generate(CCObject*) {
        auto t=transport.lock();
        if (!t || making) return;
        update(0);
        auto state=audio::Service::get().state(path);
        if (!state.data) return;
        making=true;
        auto result=exportSpectrum(t.data(),*state.data,settings);
        making=false;
        if (!result.error.empty()) {
            Notification::create(result.error,NotificationIcon::Warning,4.f)->show();return;
        }
        onClose(nullptr);
        Notification::create(fmt::format("{} objetos nativos generados. Cruza el Spawn para iniciarlos.",result.objects),
            NotificationIcon::Success,4.f)->show();
    }
    void canvas(CCObject*) {
        auto t=transport.lock();
        auto track=audio::Service::get().state(path).data;
        if (!t || !track) {Notification::create("Analiza el audio antes de abrir el lienzo.",NotificationIcon::Info)->show();return;}
        update(0);
        if (!SpectrumCanvas::open(t->layer(),settings,std::move(track))) {
            Notification::create("Selecciona una decoracion sin colision para el espectro.",NotificationIcon::Warning)->show();return;
        }
        onClose(nullptr);
        Notification::create("Arrastra el marco. Morado: tamano; verde: duracion; naranja: graves.",NotificationIcon::Info,4.f)->show();
    }
    bool init(Transport* t) {
        transport=WeakRef<Transport>(t);
        if (!surface(490,249,"Generador de espectros","BETA  /  OCHO BANDAS  /  TRIGGERS NATIVOS",hues[6])) return false;
        skin::round(m_background,228,54,249,131,8,skin::panel,skin::border,.4f);
        start=input(76,160,67,"0");length=input(167,160,67,"8");
        scale=input(76,117,67,"120");gain=input(167,117,67,"1");
        bass=input(76,56,67,"1.35");
        label("Inicio (s)",76,177,8.2f);label("Duracion (s)",167,177,8.2f);
        label("Tamano (u)",76,134,8.2f);label("Ganancia",167,134,8.2f);
        layout=chip("",68,89,84,19,menu_selector(SpectrumPanel::nextLayout));
        palette=chip("",160,89,86,19,menu_selector(SpectrumPanel::nextPalette));
        spin=chip("",85,190,84,18,menu_selector(SpectrumPanel::spinRing));
        label("Graves",34,57,7.8f);
        chip("Analizar",160,66,86,19,menu_selector(SpectrumPanel::analyzeSong));
        art=CCDrawNode::create();m_mainLayer->addChild(art);
        make=chip("Generar",420,27,107,19,menu_selector(SpectrumPanel::generate));
        chip("Editar en lienzo",382,61,148,21,menu_selector(SpectrumPanel::canvas));
        status=label("",22,25,8.5f,skin::dim,true);
        analyzeSong(nullptr);
        schedule(schedule_selector(SpectrumPanel::update),1.f/20.f);
        return true;
    }
public:
    static void open(Transport* t) {
        if (!t) return;
        auto node=new SpectrumPanel;
        if (!node->init(t)) {delete node;return;}
        node->autorelease();node->setID("akiomae.editor-tools/spectrum");node->activate();
    }
};

class RhythmPanel final : public WorkspacePopup {
    TextInput *bpm=nullptr,*offset=nullptr,*division=nullptr;
    Chip visible,snap,wave;
    Slider* opacity=nullptr;
    CCLabelTTF* status=nullptr;
    WeakRef<Transport> transport;
    bool on=false,quantize=false,waveOn=false;
    void refresh() {
        visible.text->setString(on?"Marcadores visibles":"Marcadores ocultos");
        snap.text->setString(quantize?"Ajuste al pulso: si":"Ajuste al pulso: no");
        paint(visible,on?0x493268:skin::button,skin::bright,on);
        paint(snap,quantize?0x493268:skin::button,skin::bright,quantize);
        wave.text->setString(waveOn?"Onda: visible":"Onda: oculta");
        paint(wave,waveOn?0x493268:skin::button,skin::bright,waveOn);
    }
    void showMarks(CCObject*) {on=!on;refresh();}
    void snapPose(CCObject*) {quantize=!quantize;refresh();}
    void analyze(CCObject*) {
        auto t=transport.lock();
        if (!t) return;
        auto path=t->audioPath(true);
        if (path.empty()) {bounded(status,"Descarga la cancion del nivel e intentalo otra vez.",406);return;}
        if (!audio::Service::get().start(path)) {bounded(status,"Hay otro audio en analisis. Intenta luego.",406);return;}
        waveOn=true;refresh();
    }
    void toggleWave(CCObject*) {
        if (waveOn) {waveOn=false;refresh();}
        else analyze(nullptr);
    }
    void spectrum(CCObject*) {
        auto t=transport.lock();
        if (!t) return;
        onClose(nullptr);SpectrumPanel::open(t.data());
    }
    void monitor(float) {
        auto t=transport.lock();
        if (!waveOn || !t) return;
        auto state=audio::Service::get().state(t->audioPath());
        if (state.loading) bounded(status,"Analizando audio local...",406);
        if (state.failed) bounded(status,"No se pudo decodificar el archivo. Vuelve a analizar o usa BPM manual.",406);
        if (state.data) bounded(status,fmt::format("Onda lista: {:.1f} s / 8 bandas.",state.data->duration()),406);
    }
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
        mod->setSavedValue<bool>("rhythm-waveform",waveOn);
        mod->setSavedValue<double>("rhythm-wave-opacity",std::clamp<double>(opacity->getValue(),.05,1.));
        Notification::create("Preferencias de ritmo guardadas.",NotificationIcon::Success)->show();
        onClose(nullptr);
    }
    bool init(Transport* t) {
        transport=WeakRef<Transport>(t);
        if (!surface(460,282,"Marcadores de ritmo","ONDA LOCAL  /  MARCADORES Y SUBDIVISIONES",hues[6])) return false;
        help(GuidePage::Studio,Tool::Rhythm);
        auto mod=Mod::get();
        on=mod->getSavedValue<bool>("rhythm-visible",false);
        quantize=mod->getSavedValue<bool>("rhythm-snap",false);
        waveOn=mod->getSavedValue<bool>("rhythm-waveform",false);
        wave=chip("",87,202,118,19,menu_selector(RhythmPanel::toggleWave));
        label("Opacidad",165,202,8.2f);
        opacity=Slider::create(this,nullptr,.51f);
        if (!opacity) return false;
        opacity->setValue(float(std::clamp(mod->getSavedValue<double>("rhythm-wave-opacity",.60),.05,1.)));
        opacity->setPosition({236,202});m_mainLayer->addChild(opacity,2);
        chip("Espectros BETA",361,202,145,19,menu_selector(RhythmPanel::spectrum));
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
        bounded(status,t->layer()->m_isPlatformer?"Las guias del lienzo requieren un nivel clasico; el ajuste de poses sigue disponible.":
            "Indica el BPM de la cancion y su desfase. Las guias respetan los portales de velocidad.",406);
        if (waveOn) analyze(nullptr);
        schedule(schedule_selector(RhythmPanel::monitor),.2f);
        refresh();return true;
    }
public:
    static void open() {
        auto transport=Transport::from(LevelEditorLayer::get());
        if (!transport) return;
        auto node=new RhythmPanel;
        if (!node->init(transport)) {delete node;return;}
        node->autorelease();node->setID("akiomae.editor-tools/rhythm");node->activate();
    }
};

class InspectorPanel final : public WorkspacePopup {
    Transport* transport=nullptr;
    TextInput* filter=nullptr;
    CCLabelTTF* status=nullptr;
    std::array<Chip,6> rows{};
    std::array<Chip,6> cards{};
    std::array<CCNode*,6> icons{};
    std::array<CCNode*,6> cardIcons{};
    std::array<CCLabelTTF*,6> cardCounts{};
    std::vector<Transport::Trigger> hits;
    std::vector<std::pair<int,unsigned>> families;
    std::optional<int> family;
    Chip back;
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
    std::size_t total() const {return family?hits.size():families.size();}
    void actualIcon(CCNode* holder,int id,float dim) {
        if (holder->getTag()==id) return;
        holder->setTag(id);holder->removeAllChildren();
        auto toolbox=ObjectToolbox::sharedState();
        if (auto frame=toolbox?toolbox->intKeyToFrame(id):nullptr;frame && *frame) {
            if (auto texture=CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(frame)) {
                auto icon=CCSprite::createWithSpriteFrame(texture);
                auto s=icon->getContentSize();icon->setScale(dim/std::max({1.f,s.width,s.height}));
                holder->addChild(icon);return;
            }
        }
        auto art=CCDrawNode::create();holder->addChild(art);
        glyphs::paint(art,glyphs::Icon::Inspect,{0,0},dim*.78f,ccc4f(.95f,.85f,1,1),ccc4f(.91f,.68f,.44f,1));
    }
    void refresh(float=0.f) {
        hits.clear();
        auto query=lower(filter->getString());
        std::map<int,unsigned> counts;
        for (auto i=transport->trace().rbegin();i!=transport->trace().rend();++i) {
            auto row=lower(fmt::format("{} #{} grupo {}",name(i->id),i->id,i->group));
            if (!query.empty() && row.find(query)==std::string::npos) continue;
            ++counts[i->id];
            if (family && *family==i->id) hits.push_back(*i);
        }
        families.assign(counts.begin(),counts.end());
        std::stable_sort(families.begin(),families.end(),[](auto const& a,auto const& b){return a.second>b.second;});
        auto pages=std::max<std::size_t>(1,(total()+rows.size()-1)/rows.size());
        page=std::min(page,pages-1);
        back.item->setVisible(family.has_value());back.item->setEnabled(family.has_value());
        for (std::size_t i=0;i<rows.size();++i) {
            auto at=page*rows.size()+i;
            auto& row=rows[i];
            auto& card=cards[i];
            auto showRow=family && at<total(),showCard=!family && at<total();
            row.item->setVisible(showRow);row.item->setEnabled(showRow);
            card.item->setVisible(showCard);card.item->setEnabled(showCard);
            if (at>=total()) continue;
            if (family) {
                auto const& hit=hits[at];actualIcon(icons[i],hit.id,17.f);
                bounded(row.text,fmt::format("{:.3f} s    /    Grupo {}    /    X {:.0f}",hit.at,hit.group,hit.point.x),423);
            } else {
                auto [id,count]=families[at];actualIcon(cardIcons[i],id,26.f);
                bounded(card.text,fmt::format("{} #{}",name(id),id),134);
                cardCounts[i]->setString(fmt::format("{} activaciones >",count).c_str());
            }
        }
        bounded(status,!total()?"No hay coincidencias. Ejecuta la vista previa naranja para registrar triggers.":
            fmt::format("{}   /   Pagina {}/{}   /   {}",family?name(*family):"Tipos de trigger",page+1,pages,
                family?"Pulsa un evento para centrarlo":"Pulsa un tipo para ver sus activaciones"),490);
    }
    void pick(CCObject* sender) {
        auto at=page*rows.size()+std::size_t(static_cast<CCNode*>(sender)->getTag());
        if (at>=total()) return;
        if (!family) {family=families[at].first;page=0;refresh();return;}
        transport->inspectAt(hits[at].point);onClose(nullptr);
    }
    void prev(CCObject*) {if (page) --page;refresh();}
    void next(CCObject*) {if ((page+1)*rows.size()<total()) ++page;refresh();}
    void up(CCObject*) {family.reset();page=0;refresh();}
    void clear(CCObject*) {transport->clearTrace();up(nullptr);}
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
            icons[i]=CCNode::create();icons[i]->setTag(-1);icons[i]->setPosition({21,10.5f});
            rows[i].item->getNormalImage()->addChild(icons[i],2);
            cards[i]=chip("",97.f+167.f*float(i%3),187.f-74.f*float(i/3),154,62,menu_selector(InspectorPanel::pick));
            cards[i].item->setTag(static_cast<int>(i));
            cards[i].text->setPosition({77,19});
            auto face=cards[i].item->getNormalImage();
            cardIcons[i]=CCNode::create();cardIcons[i]->setTag(-1);cardIcons[i]->setPosition({77,43});face->addChild(cardIcons[i],2);
            cardCounts[i]=CCLabelTTF::create("","Arial",8.f);
            cardCounts[i]->setPosition({77,8});cardCounts[i]->setColor(ccc3(183,168,214));face->addChild(cardCounts[i],2);
        }
        chip("<",49,55,55,19,menu_selector(InspectorPanel::prev));
        chip("Limpiar",122,55,73,19,menu_selector(InspectorPanel::clear));
        back=chip("Tipos",197,55,66,19,menu_selector(InspectorPanel::up));
        primary(chip("Probar seleccion",336,55,190,19,menu_selector(InspectorPanel::testSelected)),hues[7]);
        chip(">",482,55,55,19,menu_selector(InspectorPanel::next));
        status=label("",24,24,8.5f,skin::dim,true);
        refresh();
        schedule(schedule_selector(InspectorPanel::refresh),.45f);
        return true;
    }
public:
    static void open() {
        auto t=Transport::from(LevelEditorLayer::get());
        if (!t) return;
        auto node=new InspectorPanel;
        if (!node->init(t)) {delete node;return;}
        node->autorelease();node->setID("akiomae.editor-tools/trigger-inspector");node->activate();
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
        node->autorelease();node->setID("akiomae.editor-tools/templates");node->activate();
    }
};

class BatchInspectorPanel final : public WorkspacePopup {
    CCLabelTTF* selected=nullptr;
    std::array<CCLabelTTF*,5> lines{};
    void refresh(float=0.f) {
        auto editor=picker::preview::editorLayer();
        auto array=editor && editor->m_editorUI?editor->m_editorUI->getSelectedObjects():nullptr;
        std::map<int,unsigned> types,layers;
        std::vector<GameObject*> objects;
        Vec minimum{std::numeric_limits<double>::infinity(),std::numeric_limits<double>::infinity()};
        Vec maximum{-minimum.x,-minimum.y};
        double rotation=0.;unsigned groups=0,triggers=0;
        for (unsigned i=0;array && i<array->count();++i) {
            auto object=static_cast<GameObject*>(array->objectAtIndex(i));
            if (!object) continue;
            objects.push_back(object);++types[object->m_objectID];++layers[object->m_editorLayer];
            auto p=object->getPosition();minimum.x=std::min<double>(minimum.x,p.x);minimum.y=std::min<double>(minimum.y,p.y);
            maximum.x=std::max<double>(maximum.x,p.x);maximum.y=std::max<double>(maximum.y,p.y);
            rotation+=object->getRotationX();groups+=static_cast<unsigned>(std::max(0,static_cast<int>(object->m_groupCount)));triggers+=object->isTrigger();
        }
        selected->setString(fmt::format("{} objetos seleccionados{}",objects.size(),objects.empty()?"":"  /  actualizacion en vivo").c_str());
        if (objects.empty()) {
            for (auto line:lines) line->setString("Selecciona objetos en el editor para ver el resumen por lotes.");
            return;
        }
        auto summarize=[](auto const& values,char const* suffix) {
            std::vector<std::pair<int,unsigned>> sorted(values.begin(),values.end());
            std::ranges::sort(sorted,[](auto const& a,auto const& b){return a.second==b.second?a.first<b.first:a.second>b.second;});
            std::string text;
            for (std::size_t i=0;i<std::min<std::size_t>(4,sorted.size());++i) {
                if (!text.empty()) text+="   /   ";
                text+=fmt::format("{} x{}",sorted[i].first,sorted[i].second);
            }
            if (sorted.size()>4) text+=fmt::format("   /   +{} tipos",sorted.size()-4);
            return fmt::format("{}: {}",suffix,text);
        };
        bounded(lines[0],summarize(types,"IDs de objeto"),470);
        bounded(lines[1],summarize(layers,"Capas nativas"),470);
        bounded(lines[2],fmt::format("Limites X {:.0f}..{:.0f}   /   Y {:.0f}..{:.0f}",minimum.x,maximum.x,minimum.y,maximum.y),470);
        bounded(lines[3],fmt::format("Giro medio {:.1f}°   /   {} grupos asignados   /   {} triggers",rotation/objects.size(),groups,triggers),470);
        unsigned mixedScale=0;
        for (auto object:objects) if (std::abs(object->m_scaleX-objects.front()->m_scaleX)>.001f ||
            std::abs(object->m_scaleY-objects.front()->m_scaleY)>.001f) ++mixedScale;
        auto scaleText=mixedScale?fmt::format("Escala: {} objetos difieren del primero",mixedScale):
            fmt::format("Escala homogenea {:.3f} x {:.3f}",objects.front()->m_scaleX,objects.front()->m_scaleY);
        bounded(lines[4],scaleText,470);
    }
    void align(CCObject*) {onClose(nullptr);tools_ui::open(Tool::Spacing);}
    bool init() override {
        if (!surface(535,304,"Inspeccion por lotes","RESUMEN DE LA SELECCION   /   SOLO LECTURA",skin::mint)) return false;
        help(GuidePage::Studio,Tool::BatchInspector);
        skin::round(m_background,12,53,511,185,9,skin::panel,skin::border,.4f);
        selected=label("",24,211,11.f,skin::bright,true);
        for (std::size_t i=0;i<lines.size();++i) lines[i]=label("",24,183.f-float(i)*29.f,8.8f,skin::dim,true);
        label("Incluye tipo, capa nativa, limites, rotacion, grupos y escala.",24,77,8.f,skin::dim,true);
        primary(chip("Alinear / distribuir",270,70,195,22,menu_selector(BatchInspectorPanel::align)),skin::mint);
        refresh();schedule(schedule_selector(BatchInspectorPanel::refresh),.6f);return true;
    }
public:
    static void open() {
        auto node=new BatchInspectorPanel;
        if (!node->init()) {delete node;return;}
        node->autorelease();node->setID("akiomae.editor-tools/batch-inspector");node->activate();
    }
};

#include "PrismPoseUi.inl"
#include "PrismCanvas.inl"

struct MeshOpenJob {
    std::atomic_bool done=false;
    std::shared_ptr<trigger3d::Extrusion const> original,light;
    Vec size{};
    std::string error;
    static std::shared_ptr<MeshOpenJob> start(std::filesystem::path path) {
        static std::weak_ptr<MeshOpenJob> previous;
        static std::jthread worker;
        if (auto active=previous.lock();active && !active->done.load(std::memory_order_acquire)) return {};
        auto job=std::make_shared<MeshOpenJob>();
        previous=job;
        worker=std::jthread([job,path=std::move(path)] {
            try {
                if (auto model=meshimport::load(path,job->error)) {
                    job->size={model->width,model->height};
                    auto mesh=std::make_shared<trigger3d::Extrusion>(std::move(model->mesh));
                    job->original=mesh;job->light=mesh;
                    if (mesh->faces.size()>750 || mesh->vertices.size()>1800) {
                        auto light=meshimport::simplify(*mesh,750,1800);
                        if (!light.faces.empty()) job->light=std::make_shared<trigger3d::Extrusion>(std::move(light));
                    }
                }
            } catch (std::bad_alloc const&) {
                job->error="No hay memoria disponible para abrir y triangular esta malla.";job->original={};job->light={};
            } catch (std::exception const&) {
                job->error="No se pudo abrir el archivo 3D.";job->original={};job->light={};
            }
            job->done.store(true,std::memory_order_release);
        });
        return job;
    }
};

class Trigger3DPanel final : public WorkspacePopup {
    using Extrusion=picker::studio::trigger3d::Extrusion;
    std::array<unsigned,3> palette{0x8970bf,0x635693,0xa6abed};
    static constexpr std::array<float,6> faceLight{1.f,.91f,.67f,.92f,.78f,1.f};
    WeakRef<LevelEditorLayer> owner;
    Chip modeButton,loopButton,touchButton;
    Chip materialMode;
    std::array<Chip,3> materialButtons{};
    WeakRef<geode::ColorPickPopup> materialPicker;
    TextInput *seconds=nullptr,*turns=nullptr,*quality=nullptr,*depth=nullptr;
    CCLabelTTF* status=nullptr;
    CCDrawNode* preview=nullptr;
    Vec size{30,30};
    Vec offset{};
    Extrusion silhouette;
    std::shared_ptr<MeshOpenJob> meshJob;
    std::shared_ptr<Extrusion const> originalMesh,lightMesh;
    std::shared_ptr<PrismDraftState> rig=std::make_shared<PrismDraftState>();
    Ref<CCDrawNode> canvasPreview;
    Chip poseButton,rigPlay;
    bool rigPlaying=false;
    CCPoint rigDrag{};
    trigger3d::RigPose rigDragPose;
    unsigned rigDragMode=0;
    double rigDragScale=1.;
    bool captured=false,originalMaterial=false,imported=false,choosingMesh=false,closed=false,baked=false;
    unsigned mode=0;
    bool loop=false,touch=false;
    float elapsed=0;
    struct Settings { double seconds, depth; unsigned turns, samples; };
    Settings read() const {
        return {number(seconds,2.,.25,30.),number(depth,30.,1.,600.),
            unsigned(std::lround(number(turns,1.,1.,8.))),unsigned(std::lround(number(quality,16.,8.,48.)))};
    }
    unsigned materialColor(picker::studio::trigger3d::Face const& face) const {
        auto i=face.material;
        bool original=originalMaterial && face.sourceColor!=picker::studio::trigger3d::noSourceColor;
        auto rgb=RGB::fromPacked(original?face.sourceColor:palette[std::min(i,2u)]);
        if (original || i>=2) {
            auto shade=[&](unsigned v){return static_cast<unsigned char>(std::lround(v*faceLight[i]));};
            rgb={shade(rgb.r),shade(rgb.g),shade(rgb.b)};
        }
        return rgb.packed();
    }
    void refreshMaterials() {
        materialMode.item->setVisible(mode==2);
        materialMode.text->setString(originalMaterial?"Arte original":"Personalizado");
        paint(materialMode,originalMaterial?0x493268:skin::button,skin::bright,originalMaterial);
        for (unsigned i=0;i<materialButtons.size();++i) {
            auto chip=materialButtons[i];chip.item->setVisible(mode==2 && !originalMaterial);
            auto rgb=RGB::fromPacked(palette[i]);
            paint(chip,palette[i],299*rgb.r+587*rgb.g+114*rgb.b>150000?0x181321:0xffffff);
        }
    }
    void pickMaterial(CCObject* sender) {
        auto i=static_cast<unsigned>(static_cast<CCNode*>(sender)->getTag());
        if (mode!=2 || originalMaterial || i>=palette.size() || materialPicker.lock()) return;
        auto popup=geode::ColorPickPopup::create(picker::editor::native(RGB::fromPacked(palette[i])));
        if (!popup) return;
        materialPicker=WeakRef<geode::ColorPickPopup>(popup);
        popup->setCallback([self=WeakRef<Trigger3DPanel>(this),i](ccColor4B const& color) {
            if (auto p=self.lock()) {
                p->palette[i]=RGB{color.r,color.g,color.b}.packed();
                p->refreshMaterials();p->previewTick(0);
            }
        });
        popup->show();
    }
    void changeMaterial(CCObject*) {
        originalMaterial=!originalMaterial;captured=false;silhouette={};
        refreshMaterials();captureSilhouette();previewTick(0);
    }
    bool isRig() const {return mode==3;}
    bool isPrism() const {return mode>=2;}
    Vec prismOrigin(double d) const {return imported?offset:Vec{offset.x+size.x+d+50.,offset.y};}
    Extrusion rigMesh(double depth) const {
        auto mesh=silhouette;
        for (auto const& [i,v]:rig->editedVertices) if (i<mesh.vertices.size()) {
            mesh.vertices[i].x+=v.x;mesh.vertices[i].y+=v.y;mesh.vertices[i].z+=v.z/std::max(1.,depth);
        }
        return mesh;
    }
    void editPoses(CCObject*) {
        captureSilhouette();
        if (!isRig() || !captured) return;
        openCanvas();
    }
    void openCanvas() {
        auto level=owner.lock();if (!liveEditor(level.data())) return;
        auto config=read();
        auto original=originalMesh?originalMesh:std::make_shared<Extrusion>(silhouette);
        auto light=lightMesh?lightMesh:original;
        PrismCanvas::Source source{original,light,rig,prismOrigin(config.depth),config.depth,originalMaterial,loop,touch,palette,
            [self=Ref(this)](std::shared_ptr<Extrusion const> mesh,bool repeat,bool onTouch) {
                if (mesh->vertices.size()>9999) {
                    Notification::create("No hay tantos grupos de vértices en GD. Usa Ajustada, Ligera o Mínima.",NotificationIcon::Warning)->show();return false;
                }
                self->silhouette=*mesh;self->loop=repeat;self->touch=onTouch;
                self->generate(nullptr);return self->baked;
            }};
        if (!PrismCanvas::open(level.data(),std::move(source))) return;
        rigPlaying=false;onClose(nullptr);
    }
    void toggleRigPreview(CCObject*) {rigPlaying=!rigPlaying;elapsed=0.;rigPlay.text->setString(rigPlaying?"Pausa":"Play");}
    void releaseCanvas() {
        if (canvasPreview) canvasPreview->removeFromParent();
        canvasPreview={};
    }
    void onExit() override {closed=true;releaseCanvas();WorkspacePopup::onExit();}
    void chooseMesh(CCObject*) {
        if (choosingMesh || meshJob) return;
        using namespace geode::utils::file;
        FilePickOptions options;
        options.filters.push_back({"Malla 3D · OBJ, GLB, STL",{"*.obj","*.glb","*.stl","*.3d"}});
        choosingMesh=true;
        async::spawn(pick(PickMode::OpenFile,std::move(options)),[self=Ref(this)](PickResult result) {
            self->choosingMesh=false;
            auto level=self->owner.lock();
            if (self->closed || !liveEditor(level.data()) || result.isErr()) return;
            auto path=std::move(result).unwrap();
            if (!path) return;
            self->meshJob=MeshOpenJob::start(std::filesystem::path(path->native()));
            bounded(self->status,self->meshJob?"Leyendo, triangulando y preparando la vista de la malla…":
                "Ya se está procesando otra malla. Inténtalo cuando termine.",496);
        });
    }
    void captureSilhouette() {
        if (captured) return;
        auto level=owner.lock();
        std::string error;
        auto image=picker::art::selection(level.data(),error,192);
        if (!image) {bounded(status,error,496);return;}
        offset={image->origin.x+image->size.x*.5,image->origin.y+image->size.y*.5};
        size=image->size;
        for (auto resolution:{56u,40u,28u,20u,14u}) {
            auto mesh=picker::studio::trigger3d::alphaSilhouette(image->rgba,image->w,image->h,resolution,size.x,size.y,originalMaterial);
            if (mesh.faces.empty() || mesh.faces.size()>150 || mesh.vertices.size()>220) continue;
            silhouette=std::move(mesh);
            rig->vertexCount=unsigned(silhouette.vertices.size());rig->faceCount=unsigned(silhouette.faces.size());
            captured=true;
            bounded(status,fmt::format("{} caras · {} vértices · huecos conservados según la resolución.",silhouette.faces.size(),silhouette.vertices.size()),496);
            return;
        }
        bounded(status,"No se pudo extruir una silueta dentro del presupuesto. Selecciona una parte.",496);
    }
    void previewTick(float dt) {
        if (meshJob && meshJob->done.load(std::memory_order_acquire)) {
            auto job=std::exchange(meshJob,{});
            if (!job->original) {bounded(status,job->error,496);return;}
            auto level=owner.lock();
            if (!liveEditor(level.data()) || !level->m_objectLayer) return;
            auto view=CCDirector::get()->getWinSize();
            auto center=level->m_objectLayer->convertToNodeSpace({view.width*.5f,view.height*.57f});
            if (!std::isfinite(center.x+center.y)) return;
            offset={std::max(80.f,center.x),center.y};size=job->size;depth->setString("150");
            originalMesh=std::move(job->original);lightMesh=std::move(job->light);
            rig=std::make_shared<PrismDraftState>();
            rig->vertexCount=unsigned(originalMesh->vertices.size());rig->faceCount=unsigned(originalMesh->faces.size());
            imported=captured=originalMaterial=true;mode=3;
            openCanvas();return;
        }
        auto s=read();
        if (!isRig() || rigPlaying) elapsed+=std::clamp(dt,0.f,.1f);
        auto phase=std::fmod(elapsed/s.seconds,1.);
        preview->clear();
        auto zoom=112./std::max({size.x,size.y,isPrism()?s.depth:0.,30.});
        auto point=[&](double x,double y){return CCPoint{float(370+x*zoom),float(144+y*zoom)};};
        if (isPrism()) {
            auto edited=isRig()?rigMesh(s.depth):Extrusion{};
            auto const& shape=isRig()?edited:silhouette;
            auto start=rig->keys.front().time;
            auto total=rig->keys.back().time+(loop && rig->keys.size()>1?.25:0.);
            auto t=trigger3d::playhead(start+double(elapsed),start,total,loop);
            auto mesh=isRig()?trigger3d::project(shape,s.depth,rigPlaying?rig->at(t,loop):rig->current):
                trigger3d::project(shape,s.depth,phase);
            auto node=owner.lock();
            if (isRig() && liveEditor(node.data()) && node->m_editorUI && node->m_objectLayer && !canvasPreview) {
                canvasPreview=Ref<CCDrawNode>(CCDrawNode::create());node->m_editorUI->addChild(canvasPreview.data(),7);
            }
            if (canvasPreview) canvasPreview->clear();
            auto ink=[&](unsigned i) {
                auto it=rig->materials.find(i);
                if (!isRig() || it==rig->materials.end()) return materialColor(silhouette.faces[i]);
                if (node && it->second.channel>0 && node->m_effectManager) if (auto c=node->m_effectManager->getColorSprite(it->second.channel))
                    return RGB{c->m_copyColor.r,c->m_copyColor.g,c->m_copyColor.b}.packed();
                return it->second.rgb.value_or(materialColor(silhouette.faces[i]));
            };
            auto faces=trigger3d::visibleFaces(shape,mesh);
            auto origin=prismOrigin(s.depth);
            for (auto i:faces) {
                auto const& face=silhouette.faces[i];
                auto const& f=face.ids;
                CCPoint corners[4];unsigned j=0;
                auto c=f[2]==f[3]?3u:4u;
                for (auto k:{f[0],f[1],f[3],f[2]}) {if (j==c) break;corners[j++]=point(mesh[k].x,mesh[k].y);}
                preview->drawPolygon(corners,c,skin::ink(ink(i)),0.f,skin::ink(skin::bright));
                if (canvasPreview && node && node->m_objectLayer) {
                    j=0;
                    for (auto k:{f[0],f[1],f[3],f[2]}) {
                        if (j==c) break;
                        auto wp=node->m_objectLayer->convertToWorldSpace({float(origin.x+mesh[k].x),float(origin.y+mesh[k].y)});
                        corners[j++]=canvasPreview->convertToNodeSpace(wp);
                    }
                    canvasPreview->drawPolygon(corners,c,skin::ink(ink(i),.72f),.4f,skin::ink(skin::lavender,.65f));
                }
            }
            if (isRig() && rig->vertex<mesh.size() && !rigPlaying) {
                auto v=mesh[rig->vertex];
                preview->drawDot(point(v.x,v.y),2.4f,skin::ink(skin::mint));
                if (canvasPreview && node && node->m_objectLayer) {
                    auto wp=node->m_objectLayer->convertToWorldSpace({float(origin.x+v.x),float(origin.y+v.y)});
                    canvasPreview->drawDot(canvasPreview->convertToNodeSpace(wp),2.f,skin::ink(skin::mint));
                }
            }
        } else {
            auto f=picker::studio::trigger3d::flatScale(phase),x=size.x*.5*(mode==0?f:1.),y=size.y*.5*(mode==1?f:1.);
            CCPoint p[]{point(-x,-y),point(x,-y),point(x,y),point(-x,y)};
            preview->drawPolygon(p,4,skin::ink(0x635693),1,skin::ink(skin::lavender));
        }
    }
    void cycle(CCObject*) {
        if (imported && mode==3) return;
        mode=(mode+1)%4;elapsed=0;rigPlaying=false;
        rigPlay.text->setString("Play");
        if (!isRig()) releaseCanvas();
        setOpacity(isRig()?0:picker::appearance::scale(m_scrimBase,picker::appearance::Part::Scrim));
        modeButton.text->setString(imported?"Malla importada · Poses 3D":
            std::array{"Giro horizontal · Scale","Giro vertical · Scale","Prisma · Gradient","Prisma · Poses 3D"}[mode]);
        modeButton.item->setEnabled(!imported);
        refreshMaterials();
        poseButton.item->setVisible(isRig());poseButton.item->setEnabled(isRig());
        rigPlay.item->setVisible(isRig());rigPlay.item->setEnabled(isRig());
        if (isPrism()) captureSilhouette();
        else bounded(status,"Scale conserva los objetos y usa un pivote común.",496);
    }
    void toggleLoop(CCObject*) {loop=!loop;loopButton.text->setString(loop?"Bucle: infinito":"Bucle: no");}
    void toggleTouch(CCObject*) {touch=!touch;touchButton.text->setString(touch?"Inicio: al tocar":"Inicio: al pasar");}
    void generate(CCObject*) {
        using namespace paimon::gifimport;
        auto keep=owner.lock();
        auto layer=keep.data();
        baked=false;
        auto fail=[&](std::string const& msg){
            if (closed) Notification::create(msg,NotificationIcon::Warning,5)->show();
            else bounded(status,msg,496);
        };
        auto selected=selection(layer);
        if (!layer || layer!=LevelEditorLayer::get() || layer->m_playbackMode!=PlaybackMode::Not ||
            (!imported && selected.empty() && !(isPrism() && captured))) {
            fail("Selecciona objetos y detén el playtest antes de generar.");return;
        }
        auto config=read();
        auto box=(imported || (isRig() && captured))?CCRect(float(offset.x-size.x*.5),float(offset.y-size.y*.5),float(size.x),float(size.y)):
            selected.front()->boundingBox();
        double left=box.getMinX(),right=box.getMaxX(),bottom=box.getMinY(),top=box.getMaxY();
        if (!imported && !(isRig() && captured)) for (auto o:selected) {
            auto b=o->boundingBox();
            left=std::min(left,double(b.getMinX()));right=std::max(right,double(b.getMaxX()));
            bottom=std::min(bottom,double(b.getMinY()));top=std::max(top,double(b.getMaxY()));
            if (mode<2 && o->m_groupCount>=groupLimit) {fail("Un objeto ya alcanzó el máximo de grupos de GD.");return;}
        }
        Vec pivot{(left+right)*.5,(bottom+top)*.5};
        if (isPrism()) {
            captureSilhouette();
            if (!captured) return;
        }
        auto shape=isRig()?rigMesh(config.depth):silhouette;
        Vec origin=isPrism()?prismOrigin(config.depth):pivot;
        if (!std::isfinite(origin.x+origin.y) || origin.x<0 || origin.x>1890000 || std::abs(origin.y)>1890000 ||
            right-left>20000 || top-bottom>20000) {fail("Mueve la selección a un área válida del editor.");return;}
        GroupSlots slots(layer);
        int assembly=0;
        if (isRig()) {
            assembly=rig->assemblyGroup;
            if (assembly) {
                if (slots.taken(assembly)) {fail("El grupo elegido para la malla ya está en uso.");return;}
                slots.reserve(assembly);
            } else assembly=slots.take();
            if (!assembly) {fail("No queda un grupo para la malla.");return;}
        }
        int root=slots.take(),target=mode<2?slots.take():0,centerId=mode<2?slots.take():0;
        std::vector<int> vertices(isPrism()?shape.vertices.size():0);
        if (isPrism()) for (auto& v:vertices) v=slots.take();
        if (!root || (mode<2 && (!target || !centerId)) || (isPrism() && (vertices.empty() || !vertices.back()))) {fail("No quedan grupos libres.");return;}
        std::string data;
        unsigned count=0,columns=0;
        auto x=std::max(1.,left-24.),y=top+44.;
        auto rootPoint=CCPoint(float(x),float(y+7.));
        if (isRig()) {
            auto t=Transport::from(layer);
            auto mark=rig->keys.front().time;
            rootPoint=t?t->chartPosition(mark):layer->posForTime(float(mark));
            if (!std::isfinite(rootPoint.x+rootPoint.y)) {fail("No hay una posición válida para la primera pose.");return;}
        }
        auto row=[&](){return y+7.+double(columns++%25)*7.;};
        auto append=[&](std::string str){data+=str;++count;};
        auto spawn=[&](int group,int parent,double delay,bool touchStart=false) {
            auto px=parent?x:std::max(.1,double(rootPoint.x));
            auto py=parent?row():double(rootPoint.y);
            append(fmt::format("1,1268,2,{:.8g},3,{:.8g},51,{},63,{:.8f}{}{};",px,py,group,delay,
                parent?fmt::format(",57,{},62,1,87,1",parent):std::string{},touchStart?",11,1":""));
        };
        spawn(root,0,0.,touch);
        auto anchor=[&](int id,double px,double py) {
            appendSerializedGradientAnchor(data,float(px),float(py),211,1011,id,assembly);++count;
        };
        auto alpha=[&](int id) {
            append(fmt::format("1,1007,2,0,3,{:.8g},35,0,51,{};",row(),id));
        };
        auto live=layer->m_effectManager;
        auto saved=layer->m_levelSettings?layer->m_levelSettings->m_effectManager:nullptr;
        struct Material {int channel=0;ColorAction* definition=nullptr;ColorAction* active=nullptr;};
        std::map<unsigned,Material> materials;
        std::vector<int> faceChannels(shape.faces.size());
        auto meshAt=[&](double phase){return isRig()?trigger3d::project(shape,config.depth,rig->keys.size()==1?rig->current:rig->at(phase,loop)):
            trigger3d::project(shape,config.depth,phase);};
        unsigned steps=mode<2?4:std::clamp((config.samples+3)/4*4,8u,48u);
        unsigned cycles=loop?1:config.turns;
        auto times=isRig()?trigger3d::bakeTimes(rig->keys,steps,loop,.25):std::vector<double>{};
        auto intervals=isRig()?unsigned(times.size()-1):steps*cycles;
        std::vector<int> gradients;
        if (isPrism()) {
            std::size_t required=0;
            for (unsigned i=0;i<=intervals;++i) {
                auto pose=meshAt(isRig()?times[i]:double(i%steps)/steps);
                required=std::max(required,trigger3d::visibleFaces(shape,pose).size());
            }
            if (!required || required>=1000) {fail("Esta proyección supera los gradientes de GD o no muestra caras. Gírala o simplifícala.");return;}
            gradients.resize(required);
        }
        auto gradient=[&](unsigned slot,int face,int group) {
            if (face>=0) {
                auto const& f=shape.faces[face];
                auto channel=faceChannels[face];
                appendSerializedGradientTrigger(data,float(x),float(row()),gradients[slot],channel,channel,
                    vertices[f.ids[0]],vertices[f.ids[1]],vertices[f.ids[2]],vertices[f.ids[3]],GradientBlendMode::Normal,kGradLayerB1,group,0.f);
            } else appendSerializedGradientDisable(data,float(x),float(row()),gradients[slot],group);
            ++count;
        };
        if (mode<2) {anchor(centerId,pivot.x,pivot.y);alpha(centerId);}
        else {
            if (!live || !saved) {fail("No se pudo preparar los colores de las caras.");return;}
            std::bitset<1000> usedIds;
            for (unsigned i=0;layer->m_objects && i<layer->m_objects->count();++i)
                if (auto g=typeinfo_cast<GradientTriggerObject*>(layer->m_objects->objectAtIndex(i));g && g->m_gradientID>0 && g->m_gradientID<1000) usedIds.set(g->m_gradientID);
            auto usedColors=picker::editor::channelUsage(layer);
            if (isRig()) for (auto const& [i,mat]:rig->materials)
                if (i<faceChannels.size() && mat.channel) picker::reserve(usedColors,mat.channel);
            int next=1;
            for (auto& gradientId:gradients) {
                while (next<1000 && usedIds.test(next)) ++next;
                if (next==1000) {fail("El nivel no tiene suficientes IDs de gradiente libres. Reduce el detalle de la malla.");return;}
                gradientId=next++;
            }
            for (unsigned i=0;i<shape.faces.size();++i) {
                auto color=materialColor(shape.faces[i]);
                if (isRig()) if (auto it=rig->materials.find(i);it!=rig->materials.end()) {
                    if (it->second.channel>0) {faceChannels[i]=it->second.channel;continue;}
                    color=it->second.rgb.value_or(color);
                }
                auto [it, fresh]=materials.try_emplace(color);
                auto& material=it->second;
                if (!fresh) {faceChannels[i]=material.channel;continue;}
                auto id=picker::freeChannel(usedColors,1);
                if (!id) {fail("No hay suficientes canales de color.");return;}
                material.channel=faceChannels[i]=id;picker::reserve(usedColors,id);
                auto rgb=picker::editor::native(RGB::fromPacked(color));
                material.definition=ColorAction::create(rgb,false,-1);
                material.active=live==saved?material.definition:ColorAction::create(rgb,false,-1);
                if (!material.definition || !material.active) {fail("No se pudo preparar la paleta de caras.");return;}
            }
            auto initial=meshAt(isRig()?times.front():0.);
            for (unsigned i=0;i<vertices.size();++i) {anchor(vertices[i],origin.x+initial[i].x,origin.y+initial[i].y);alpha(vertices[i]);}
        }
        double stepTime=config.seconds/steps;
        std::vector<int> displayed(gradients.size(),-1);
        auto facesAt=[&](std::span<picker::studio::trigger3d::Vertex const> pose,int group,bool force) {
            auto order=trigger3d::visibleFaces(shape,pose);
            for (unsigned j=0;j<displayed.size();++j) {
                int face=j<order.size()?int(order[j]):-1;
                if (face!=displayed[j] || (force && face>=0) || (loop && force && face<0)) gradient(j,face,group);
                displayed[j]=face;
            }
        };
        if (isRig() && !intervals) facesAt(meshAt(times.front()),root,true);
        for (unsigned i=0;i<intervals;++i) {
            int group=i==0?root:slots.take();
            if (!group) {fail("No quedan grupos para la secuencia.");return;}
            if (i) spawn(group,root,isRig()?times[i]-times.front():i*stepTime);
            if (mode<2) {
                bool divide=i%2==0;
                double f=1./picker::studio::trigger3d::flatScale(.25);
                append(fmt::format("1,2067,2,{:.8g},3,{:.8g},10,{:.8f},51,{},71,{},150,{:.8f},151,{:.8f},{},57,{},62,1,87,1;",
                    x,row(),stepTime,target,centerId,mode==0?f:1.,mode==1?f:1.,divide?(mode==0?"153,1":"154,1"):"153,0",group));
            } else {
                auto current=meshAt(isRig()?times[i]:double(i%steps)/steps);
                auto next=meshAt(isRig()?times[i+1]:double((i+1)%steps)/steps);
                auto duration=isRig()?times[i+1]-times[i]:stepTime;
                facesAt(current,group,i==0);
                for (unsigned j=0;j<vertices.size();++j) {
                    auto dx=std::lround(next[j].x)-std::lround(current[j].x);
                    auto dy=std::lround(next[j].y)-std::lround(current[j].y);
                    if (!dx && !dy) continue;
                    append(fmt::format("1,901,2,{:.8g},3,{:.8g},10,{:.8f},28,{},29,{},393,1,51,{},57,{},62,1,87,1;",
                        x,row(),duration,dx,dy,vertices[j],group));
                }
            }
        }
        if (loop && intervals) spawn(root,root,isRig()?times.back()-times.front():steps*stepTime);
        else if (isPrism() && intervals) {
            auto final=slots.take();
            if (!final) {fail("No queda un grupo para cerrar la secuencia.");return;}
            spawn(final,root,isRig()?times.back()-times.front():steps*cycles*stepTime);
            auto mesh=meshAt(isRig()?times.back():0.);
            facesAt(mesh,final,false);
        }
        auto created=layer->createObjectsFromString(NativeString(data.c_str()),true,true);
        if (!created || created->count()!=count) {rollback(layer,created);fail("GD no creó todos los triggers. Se revirtió el lote.");return;}
        auto undo=UndoObject::createWithArray(created,UndoCommand::Paste);
        if (!undo) {rollback(layer,created);fail("No fue posible preparar Deshacer.");return;}
        if (mode<2) {
            auto ui=layer->m_editorUI;
            ui->createUndoObject(UndoCommand::Transform,true);
            for (auto obj:selected) obj->addToGroup(target);
            if (std::ranges::any_of(selected,[&](auto obj){return !member(obj,target);})) {
                for (auto obj:selected) if (member(obj,target)) obj->removeFromGroup(target);
                rollback(layer,created);layer->recreateGroups();fail("No se pudo asignar el grupo de Scale.");return;
            }
        } else for (auto const& [color,material]:materials) {
            auto rgb=RGB::fromPacked(color);
            picker::editor::installColor(saved,material.definition,material.channel,rgb);
            if (live!=saved) picker::editor::installColor(live,material.active,material.channel,rgb);
        }
        layer->addToUndoList(undo,false);layer->recreateGroups();layer->dirtifyTriggers();
        baked=true;
        Ref<Trigger3DPanel> keepPanel(this);
        if (!closed) onClose(nullptr);
        Notification::create(assembly?fmt::format("{} objetos nativos · malla en grupo {}.",count,assembly):
            fmt::format("{} objetos nativos.",count),NotificationIcon::Success)->show();
    }
    bool init() override {
        if (!surface(535,320,"Trigger Rotate 3D","SCALE CON PIVOTE   /   PRISMA CON VÉRTICES",skin::lavender)) return false;
        help(GuidePage::Studio,Tool::Rotate3D);
        auto layer=LevelEditorLayer::get();owner=WeakRef<LevelEditorLayer>(layer);
        auto selected=selection(layer);
        auto box=selected.empty()?CCRect(0,0,30,30):selected.front()->boundingBox();
        auto left=box.getMinX(),right=box.getMaxX(),bottom=box.getMinY(),top=box.getMaxY();
        for (auto obj:selected) {
            auto b=obj->boundingBox();
            left=std::min(left,b.getMinX());right=std::max(right,b.getMaxX());
            bottom=std::min(bottom,b.getMinY());top=std::max(top,b.getMaxY());
        }
        size={right-left,top-bottom};
        skin::round(m_background,15,58,197,180,9,skin::panel,skin::border);
        skin::round(m_background,221,58,298,180,9,skin::panel,skin::border);
        modeButton=chip("Giro horizontal · Scale",113,219,176,22,menu_selector(Trigger3DPanel::cycle));
        label("Segundos / vuelta",25,187,8,skin::dim,true);seconds=input(165,187,60,"2");
        label("Vueltas",25,162,8,skin::dim,true);turns=input(165,162,60,"1");
        label("Muestras del prisma",25,137,8,skin::dim,true);quality=input(165,137,60,"16");
        label("Profundidad",25,112,8,skin::dim,true);depth=input(165,112,60,"30");
        loopButton=chip("Bucle: no",66,80,84,20,menu_selector(Trigger3DPanel::toggleLoop));
        touchButton=chip("Inicio: al pasar",157,80,90,20,menu_selector(Trigger3DPanel::toggleTouch));
        label("PROYECCIÓN  ·  Shift: giro  ·  Ctrl: profundidad",370,222,8.5f,skin::dim);
        materialMode=chip("Personalizado",470,72,88,19,menu_selector(Trigger3DPanel::changeMaterial));
        poseButton=chip("Editar en lienzo",326,72,109,19,menu_selector(Trigger3DPanel::editPoses));
        rigPlay=chip("Play",416,72,60,19,menu_selector(Trigger3DPanel::toggleRigPreview));
        poseButton.item->setVisible(false);poseButton.item->setEnabled(false);
        rigPlay.item->setVisible(false);rigPlay.item->setEnabled(false);
        for (unsigned i=0;i<materialButtons.size();++i) {
            auto& material=materialButtons[i];
            material=chip(std::array{"Frente","Reverso","Laterales"}[i],254.f+62.f*i,72,57,19,menu_selector(Trigger3DPanel::pickMaterial));
            material.item->setTag(int(i));
        }
        refreshMaterials();
        auto clip=picker::preview::ScissorFrame::create({292,132});
        if (!clip) return false;
        clip->setPosition({224,83});m_mainLayer->addChild(clip,1);
        preview=CCDrawNode::create();preview->setPosition({-224,-83});clip->addChild(preview);
        cut_ui::TimelineTouch::attach(m_mainLayer,{224,88},{292,125},[this](CCPoint pos) {
            if (!isRig() || !captured) return false;
            if (rigPlaying) {
                auto start=rig->keys.front().time;
                auto total=rig->keys.back().time+(loop && rig->keys.size()>1?.25:0.);
                rig->current=rig->at(trigger3d::playhead(start+double(elapsed),start,total,loop),loop);
                rigPlaying=false;rigPlay.text->setString("Play");
            }
            rigDrag=pos;rigDragPose=rig->current;
            rigDragScale=std::max({size.x,size.y,read().depth,30.})/112.;
            rigDragMode=picker::platform::held(picker::platform::Key::Ctrl)?2:picker::platform::held(picker::platform::Key::Shift)?1:0;
            return true;
        },[this](CCPoint pos,bool,bool cancelled) {
            auto delta=pos-rigDrag;
            auto pose=rigDragPose;
            if (!cancelled) {
                if (rigDragMode==1) {
                    pose.rotation.x=std::clamp(pose.rotation.x-delta.y*2.,-2880.,2880.);
                    pose.rotation.y=std::clamp(pose.rotation.y+delta.x*2.,-2880.,2880.);
                } else if (rigDragMode==2) {
                    pose.position.z=std::clamp(pose.position.z+delta.y*rigDragScale,-1800.,1800.);
                } else {
                    pose.position.x=std::clamp(pose.position.x+delta.x*rigDragScale,-1800.,1800.);
                    pose.position.y=std::clamp(pose.position.y+delta.y*rigDragScale,-1800.,1800.);
                }
            }
            rig->current=pose;
        });
        status=label(selected.empty()?"Importa una malla o abre la herramienta con objetos seleccionados.":
            "Scale conserva los objetos. Prisma extruye su silueta y se genera al lado.",25,25,8,skin::dim,true);
        chip("Importar malla · BETA",229,40,158,22,menu_selector(Trigger3DPanel::chooseMesh));
        primary(chip("Generar triggers",404,40,163,22,menu_selector(Trigger3DPanel::generate)),skin::mint);
        previewTick(0);schedule(schedule_selector(Trigger3DPanel::previewTick),1.f/30.f);return true;
    }
public:
    static void open() {
        auto node=new Trigger3DPanel;
        if (!node->init()) {delete node;return;}
        node->autorelease();node->setID("akiomae.editor-tools/trigger-rotate-3d");node->activate();
    }
};

class OnionLayersPanel final : public WorkspacePopup {
    static constexpr unsigned rowsCount=7;
    LayerOpacity* controller=nullptr;
    std::array<Slider*,rowsCount> sliders{};
    std::array<CCLabelTTF*,rowsCount> labels{},values{};
    Chip active;
    CCLabelTTF *pageText=nullptr,*status=nullptr;
    TextInput* jumpInput=nullptr;
    unsigned page=0;
    static constexpr unsigned maxPage=(0x7fffffffu-rowsCount+1)/rowsCount;
    void refresh() {
        auto enabled=controller->enabled();
        active.text->setString(enabled?"Onion preview: activo":"Onion preview: apagado");
        paint(active,enabled?0x493268:skin::button,skin::bright,enabled);
        page=std::min(page,maxPage);
        auto first=static_cast<unsigned long long>(page)*rowsCount;
        auto last=std::min<unsigned long long>(0x7fffffffULL,first+rowsCount-1);
        pageText->setString(fmt::format("Capas {}–{}",first,last).c_str());
        jumpInput->setString(std::to_string(first).c_str());
        for (unsigned i=0;i<rowsCount;++i) {
            auto layer=static_cast<int>(first+i);
            labels[i]->setString(fmt::format("Capa {}",static_cast<unsigned long long>(first)+i).c_str());
            auto amount=controller->opacity(layer);
            sliders[i]->setValue(amount);sliders[i]->setVisible(enabled);
            values[i]->setString(fmt::format("{}%",int(std::lround(amount*100))).c_str());
        }
        bounded(status,"Vista previa del editor: no modifica el gameplay. Sin limite artificial de capa.",500);
    }
    void toggle(CCObject*) {controller->setEnabled(!controller->enabled());refresh();}
    void seek(CCObject* sender) {
        auto row=static_cast<unsigned>(static_cast<CCNode*>(sender)->getTag());
        if (row>=rowsCount || !controller->enabled()) return;
        auto amount=sliders[row]->getValue();
        controller->setOpacity(static_cast<int>(static_cast<unsigned long long>(page)*rowsCount+row),amount);
        values[row]->setString(fmt::format("{}%",int(std::lround(amount*100))).c_str());
    }
    void previous(CCObject*) {if(page) --page;refresh();}
    void next(CCObject*) {if(page<maxPage) ++page;refresh();}
    void jump(CCObject*) {
        auto target=number(jumpInput,static_cast<double>(page)*rowsCount,0.,2147483647.);
        page=static_cast<unsigned>(target)/rowsCount;
        refresh();
    }
    bool init() override {
        controller=LayerOpacity::from(LevelEditorLayer::get());
        if (!controller) return false;
        if (!surface(555,338,"Capas onion","OPACIDAD DE CAPAS NATIVAS   /   VISTA PREVIA NO DESTRUCTIVA",0x7bead0)) return false;
        help(GuidePage::Studio,Tool::OnionLayers);
        active=chip("",152,267,245,22,menu_selector(OnionLayersPanel::toggle));
        pageText=label("",328,267,9.f,skin::mint);
        jumpInput=input(426,267,61,"0",true);
        chip("Ir",510,267,34,19,menu_selector(OnionLayersPanel::jump));
        skin::round(m_background,12,52,531,198,9,skin::panel,skin::border,.4f);
        for (unsigned i=0;i<rowsCount;++i) {
            auto y=222.f-float(i)*24.f;
            labels[i]=label("",34,y,9.3f,skin::bright,true);
            sliders[i]=Slider::create(this,menu_selector(OnionLayersPanel::seek),.45f);
            if (!sliders[i]) return false;
            sliders[i]->setPosition({310,y});sliders[i]->setTag(int(i));sliders[i]->setLiveDragging(true);m_mainLayer->addChild(sliders[i],1);
            values[i]=label("100%",504,y,8.5f,skin::dim,true);
        }
        chip("<",86,32,42,18,menu_selector(OnionLayersPanel::previous));
        chip(">",468,32,42,18,menu_selector(OnionLayersPanel::next));
        status=label("",22,13,7.8f,skin::dim,true);
        refresh();return true;
    }
public:
    static void open() {
        auto editor=LevelEditorLayer::get();
        if (editor && editor->m_editorUI) LayerOpacity::install(editor->m_editorUI);
        auto node=new OnionLayersPanel;
        if (!node->init()) {delete node;return;}
        node->autorelease();node->setID("akiomae.editor-tools/onion-layers");node->activate();
    }
};
