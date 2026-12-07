enum class CurveOwner { Keyframes, Bend, Stamp };
inline void focusCurve(CurveOwner owner) {
    auto editor=LevelEditorLayer::get();
    if (owner!=CurveOwner::Bend)
        if (auto draft=ObjectCurveDraft::from(editor);draft && draft->active()) draft->setEditing(false);
    if (owner!=CurveOwner::Stamp)
        if (auto draft=CurveStampDraft::from(editor);draft && draft->active()) draft->setEditing(false);
    if (owner!=CurveOwner::Keyframes)
        if (auto recorder=Recorder::from(editor);recorder && recorder->curveEditing) {
            recorder->curveEditing=false;recorder->refreshPath();
        }
}

class QuickGuide final : public WorkspacePopup {
    struct Step {char const* title;char const* line1;char const* line2;};
    struct Topic {char const* title;std::array<Step,3> steps;};
    static constexpr std::array<Topic,6> topics{{
        {"Primeros pasos", {{
            {"Abre tus herramientas", "Pulsa F7 o el boton de cuatro cuadros junto a las utilidades del editor.", "Fija tus herramientas favoritas para acceder desde el boton al pasar el raton."},
            {"Distingue las tres pruebas", "Verde: musica. Naranja: reproduccion del nivel sin un jugador visible.", "Probar trigger: ejecuta solo el efecto del objeto que estas editando."},
            {"Mueve la vista", "Con el candado abierto, arrastra el lienzo y usa la rueda para el zoom.", "La barra del editor mueve la camara; la barra naranja mueve la reproduccion."}
        }}},
        {"Prueba un solo trigger", {{
            {"Abre el editor del trigger", "Selecciona un trigger de Move, Rotate, Alpha, Color u otro efecto.", "Pulsa Edit Object y busca Probar trigger, arriba a la derecha."},
            {"Controla la prueba", "Usa Pausa, Reanudar o Detener en la barra morada.", "Al detener, el editor restaura la escena; el resultado no se guarda."},
            {"Que queda fuera", "No se disparan otros triggers, ni siquiera los llamados por Spawn.", "Para cadenas, condiciones, metas o checkpoints usa el playtest naranja."}
        }}},
        {"Curva tus objetos", {{
            {"Selecciona una fila", "Elige dos o mas bloques, pinchos o piezas y pulsa Tomar seleccion.", "La linea verde se ajusta a la direccion de la fila, incluso en diagonal."},
            {"Divide y dale forma", "Ctrl + clic sobre la linea crea un punto dorado y dos tramos editables.", "Arrastra sus tiradores. Ctrl + Mayus + clic en el punto une los tramos."},
            {"Revisa y aplica", "Abre otra vez Curvar objetos. Activa Orientar si las piezas deben girar.", "Aplica para mover los originales. Ctrl+Z deshace la curva de una vez."}
        }}},
        {"Anima con keyframes", {{
            {"Graba poses", "Selecciona objetos y pulsa F6. Mueve, escala o rota y pulsa F6 otra vez.", "En Keyframe Studio, selecciona la pose de destino para editar ese tramo."},
            {"Ajusta trayectoria y giro", "Activa Editar curvas. Divide un tramo con Ctrl + clic sin crear otra pose.", "Arrastra los puntos y tiradores. Vueltas ajusta los giros completos."},
            {"Previsualiza y exporta", "Ver recorrido no altera el nivel. Crear triggers agrega keyframes nativos.", "Las herramientas de fisica y orbita tambien preparan una toma editable."}
        }}},
        {"Copia patrones", {{
            {"Elige el tipo", "Circular crea anillos o espirales con los radios inicial y final.", "Repetir sobre una curva usa el recorrido de Keyframe Studio."},
            {"Ajusta antes de crear", "Fija un centro en el lienzo, el numero de copias y el giro si lo necesitas.", "Usa Ver para comprobar el resultado segun la configuracion."},
            {"Patron vs. modificacion", "Crear copias deja la seleccion original en su sitio.", "Para deformar los mismos objetos sin duplicarlos, usa Curvar objetos."}
        }}},
        {"Ritmo, registro y plantillas", {{
            {"Marca el ritmo", "Indica BPM, desfase y subdivisiones para ver pulsos en niveles clasicos.", "Ajuste al pulso alinea el tiempo de nuevas poses, no mueve piezas."},
            {"Lee el inspector", "En la prueba naranja, el inspector guarda las activaciones observadas.", "Filtra por nombre, ID o grupo y pulsa un evento para centrarlo."},
            {"Reutiliza tus tomas", "Guarda una animacion con nombre. Selecciona piezas en otro nivel y cargala.", "La plantilla es un borrador; solo cambia el nivel cuando creas triggers."}
        }}}
    }};
    std::array<CCLabelTTF*,3> headings{},first{},second{};
    CCLabelTTF *name=nullptr,*status=nullptr;
    std::size_t selected=0;
    std::optional<Tool> origin;
    void refresh() {
        auto const& topic=topics[selected];
        bounded(name,topic.title,458);
        for (std::size_t i=0;i<topic.steps.size();++i) {
            bounded(headings[i],topic.steps[i].title,440);
            bounded(first[i],topic.steps[i].line1,440);
            bounded(second[i],topic.steps[i].line2,440);
        }
        status->setString(fmt::format("{:02} / {:02}",selected+1,topics.size()).c_str());
    }
    void prev(CCObject*) {selected=(selected+topics.size()-1)%topics.size();refresh();}
    void next(CCObject*) {selected=(selected+1)%topics.size();refresh();}
    void back(CCObject*) {
        auto tool=origin;onClose(nullptr);
        if (tool) tools_ui::open(*tool);else toggleHub();
    }
    bool init(GuidePage page,std::optional<Tool> target) {
        selected=std::clamp<std::size_t>(static_cast<std::size_t>(page),0,topics.size()-1);origin=target;
        if (!surface(515,307,"Guia rapida","EDITOR TOOLS   /   PASO A PASO",skin::mint)) return false;
        name=label("",24,238,13.f,skin::bright,true);
        for (std::size_t i=0;i<3;++i) {
            auto y=202.f-i*55.f;
            skin::round(m_background,13,y-27,489,48,8,skin::panel,skin::border,.5f);
            label(fmt::format("{:02}",i+1).c_str(),38,y+6,10.f,skin::mint);
            headings[i]=label("",59,y+7,10.5f,skin::bright,true);
            first[i]=label("",59,y-6,8.0f,skin::dim,true);
            second[i]=label("",59,y-17,8.0f,skin::dim,true);
        }
        chip("Volver",65,25,89,19,menu_selector(QuickGuide::back));
        chip("<",365,25,31,19,menu_selector(QuickGuide::prev));
        status=label("",416,25,8.6f,skin::mint);
        chip(">",466,25,31,19,menu_selector(QuickGuide::next));
        refresh();
        return true;
    }
public:
    static void open(GuidePage page,std::optional<Tool> back) {
        auto node=new QuickGuide;
        if (!node->init(page,back)) {delete node;return;}
        node->autorelease();node->setID("akiomae.editor-tools/quick-guide");node->activate();
    }
};
void openGuide(GuidePage page,std::optional<Tool> back) {QuickGuide::open(page,back);}

class ObjectCurvePanel final : public WorkspacePopup {
    ObjectCurveDraft* draft=nullptr;
    CCLabelTTF *status=nullptr,*header=nullptr;
    Chip edit,orient,spacing,apply;
    void refresh() {
        auto available=draft->active();
        header->setString(available?fmt::format("{} objetos / {} tramos",draft->count(),draft->segments()).c_str():
            "Selecciona bloques, pinchos o decoracion");
        for (auto button:{edit.item,apply.item}) button->setEnabled(available);
        orient.text->setString(draft->orient?"Orientar con la curva: SI":"Orientar con la curva: NO");
        spacing.text->setString(draft->even?"Separacion proporcional: SI":"Separacion proporcional: NO");
        paint(orient,draft->orient?0x463560:skin::button,skin::bright,draft->orient);
        paint(spacing,draft->even?0x463560:skin::button,skin::bright,draft->even);
        bounded(status,draft->note.empty()?"No se crean copias. Los objetos conservan sus grupos, escalas y colores.":draft->note,461);
    }
    void take(CCObject*) {
        if (!draft->begin()) {refresh();return;}
        canvas(nullptr);
    }
    void canvas(CCObject*) {
        if (!draft->active()) return;
        focusCurve(CurveOwner::Bend);
        draft->setEditing(true);onClose(nullptr);
        Notification::create("Ctrl + clic divide. Arrastra los tiradores y vuelve al panel para aplicar.",NotificationIcon::Info,4.f)->show();
    }
    void toggleAngle(CCObject*) {draft->orient=!draft->orient;draft->refresh();refresh();}
    void toggleGap(CCObject*) {draft->even=!draft->even;draft->refresh();refresh();}
    void flatten(CCObject*) {draft->resetCurve();refresh();}
    void discard(CCObject*) {draft->clear();draft->note="Borrador descartado: el nivel sigue igual.";refresh();}
    void confirm(CCObject*) {
        if (!draft->apply()) {refresh();return;}
        auto message=draft->note;onClose(nullptr);Notification::create(message,NotificationIcon::Success,4.f)->show();
    }
    bool init(ObjectCurveDraft* value) {
        draft=value;
        if (!surface(505,275,"Curvar objetos","DOBLA UNA FILA, SIN DUPLICARLA   /   VISTA PREVIA EN EL LIENZO",hues[9])) return false;
        help(GuidePage::Bend,Tool::ObjectBend);
        skin::round(m_background,12,53,481,156,8,skin::panel,skin::border,.5f);
        header=label("",25,192,11.f,skin::bright,true);
        label("Toma la seleccion. Divide con Ctrl + clic o arrastra los tiradores. Luego aplica.",24,173,8.8f,skin::dim,true);
        primary(chip("Tomar seleccion",130,147,212,22,menu_selector(ObjectCurvePanel::take)),hues[9]);
        edit=chip("Volver a editar en lienzo",367,147,217,22,menu_selector(ObjectCurvePanel::canvas));
        orient=chip("",130,118,212,20,menu_selector(ObjectCurvePanel::toggleAngle));
        spacing=chip("",367,118,217,20,menu_selector(ObjectCurvePanel::toggleGap));
        chip("Enderezar",78,76,111,22,menu_selector(ObjectCurvePanel::flatten));
        chip("Descartar borrador",209,76,144,22,menu_selector(ObjectCurvePanel::discard));
        apply=chip("Aplicar a la seleccion",394,76,163,22,menu_selector(ObjectCurvePanel::confirm));
        primary(apply,hues[9]);
        status=label("",24,25,8.6f,skin::dim,true);
        refresh();
        return true;
    }
public:
    static void open() {
        auto state=ObjectCurveDraft::from(LevelEditorLayer::get());
        if (!state) return;
        auto node=new ObjectCurvePanel;
        if (!node->init(state)) {delete node;return;}
        node->autorelease();node->setID("akiomae.editor-tools/curve-panel");node->activate();
    }
};

class CurveGeneratorPanel final : public WorkspacePopup {
    CurveStampDraft* draft=nullptr;
    Slider* quality=nullptr;
    Chip align,edit,apply;
    CCLabelTTF *status=nullptr,*density=nullptr;
    void refresh() {
        density->setString(fmt::format("{} piezas / calidad {}%",draft->count(),draft->getQuality()).c_str());
        align.text->setString(draft->alignToCurve()?"Orientar con la tangente: SI":"Orientar con la tangente: NO");
        paint(align,draft->alignToCurve()?0x493268:skin::button,skin::bright,draft->alignToCurve());
        bounded(status,draft->status.empty()?"Selecciona una plantilla decorativa y curva la linea.":draft->status,485);
    }
    void take(CCObject*) {if (draft->begin()) canvas(nullptr);else refresh();}
    void canvas(CCObject*) {
        if (!draft->active()) {draft->status="Primero selecciona y toma la plantilla.";refresh();return;}
        focusCurve(CurveOwner::Stamp);
        draft->setEditing(true);onClose(nullptr);
        Notification::create("Arrastra la linea o los tiradores. Ctrl + clic divide el tramo.",NotificationIcon::Info,4.f)->show();
    }
    void onSlider(CCObject*) {
        auto value=static_cast<unsigned>(std::lround(std::clamp(quality->getValue(),0.f,1.f)*99.f))+1;
        draft->setQuality(value);refresh();
    }
    void toggleAlign(CCObject*) {draft->toggleTangent();refresh();}
    void generate(CCObject*) {
        if (!draft->apply()) {refresh();return;}
        auto message=draft->status;onClose(nullptr);
        Notification::create(message,NotificationIcon::Success,3.5f)->show();
    }
    bool init() {
        draft=CurveStampDraft::from(LevelEditorLayer::get());
        if (!draft) return false;
        if (!surface(535,299,"Generador de curvas","DECORACION SIN HITBOX   /   COPIAS UNIFORMES SOBRE UNA CURVA",hues[10])) return false;
        help(GuidePage::Bend,Tool::CurveGenerator);
        skin::round(m_background,12,51,511,176,9,skin::panel,skin::border,.45f);
        label("Calidad alta crea mas piezas; baja produce una curva mas poligonal.",25,205,8.6f,skin::dim,true);
        quality=Slider::create(this,menu_selector(CurveGeneratorPanel::onSlider),.78f);
        if (!quality) return false;
        quality->setPosition({188,181});quality->setValue(float(draft->getQuality()-1)/99.f);m_mainLayer->addChild(quality,1);
        density=label("",452,181,8.2f,skin::mint);
        primary(chip("Tomar seleccion",130,146,205,22,menu_selector(CurveGeneratorPanel::take)),hues[10]);
        edit=chip("Editar curva en lienzo",367,146,210,22,menu_selector(CurveGeneratorPanel::canvas));
        align=chip("",254,114,225,21,menu_selector(CurveGeneratorPanel::toggleAlign));
        label("El original se conserva; Ctrl+Z deshace las copias.",25,81,8.4f,skin::dim,true);
        status=label("",24,25,8.5f,skin::dim,true);
        apply=chip("Generar curva",459,43,120,22,menu_selector(CurveGeneratorPanel::generate));
        primary(apply,hues[10]);refresh();return true;
    }
public:
    static void open() {
        auto node=new CurveGeneratorPanel;
        if (!node->init()) {delete node;return;}
        node->autorelease();node->setID("akiomae.editor-tools/curve-generator");node->activate();
    }
};
