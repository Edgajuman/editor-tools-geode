namespace sf=picker::selection_filter;

class SelectionFilterState final : public CCNode {
    static inline SelectionFilterState* current=nullptr;
    EditorUI* ui=nullptr;
    void onEnter() override {CCNode::onEnter();current=this;}
    void onExit() override {if (current==this) current=nullptr;CCNode::onExit();}
public:
    sf::Rule rule;
    static SelectionFilterState* from(EditorUI* target) {
        return current && current->ui==target && current->getParent()==target ? current : nullptr;
    }
    static SelectionFilterState* ensure(EditorUI* target) {
        if (!editorAlive(target)) return nullptr;
        if (auto existing=from(target)) return existing;
        auto node=new SelectionFilterState;
        if (!node->init()) {delete node;return nullptr;}
        node->ui=target;
        node->setID("akiomae.editor-tools/selection-filter");
        target->addChild(node);node->release();
        return node;
    }
    static sf::Hsv hsv(GJSpriteColor* sprite) {
        auto c=sprite->m_hsv;
        return {c.h,c.s,c.v,c.absoluteSaturation,c.absoluteBrightness};
    }
    static std::optional<unsigned> rgb(LevelEditorLayer* level,GameObject* object,picker::editor::Part part) {
        auto sprite=picker::editor::spriteFor(object,part);
        if (!sprite || !level || !level->m_effectManager) return {};
        auto color=picker::editor::channelColor(level->m_effectManager,object,part,sprite->getColorMode());
        return picker::editor::rgb(GameToolbox::transformColor(picker::editor::native(color),sprite->m_hsv)).packed();
    }
    static bool allows(EditorUI* ui,GameObject* object) {
        auto state=from(ui);
        if (!state || !state->rule.enabled) return true;
        if (!object || !state->rule.typeMatches(object->m_objectID)) return false;
        auto const& rule=state->rule;
        if (rule.mode==sf::Mode::None) return true;
        auto test=[&](picker::editor::Part part) {
            auto sprite=picker::editor::spriteFor(object,part);
            if (!sprite) return false;
            if (rule.mode==sf::Mode::HSV) return sf::matches(hsv(sprite),rule.hsv);
            return rgb(ui->m_editorLayer,object,part)==rule.rgb;
        };
        return (rule.part!=sf::Part::Detail && test(picker::editor::Part::Base)) ||
            (rule.part!=sf::Part::Base && test(picker::editor::Part::Detail));
    }
    static bool active(EditorUI* ui) {auto node=from(ui);return node && node->rule.enabled;}
    static std::vector<int> selectedTypes(EditorUI* ui) {
        auto selected=ui->getSelectedObjects();
        std::set<int> ids;
        for (unsigned i=0;selected && i<selected->count();++i) {
            auto object=static_cast<GameObject*>(selected->objectAtIndex(i));
            if (object && object->m_objectID>0) ids.insert(object->m_objectID);
            if (ids.size()>sf::maxTypes) return {};
        }
        return {ids.begin(),ids.end()};
    }
    static bool captureColor(LevelEditorLayer* level,sf::Rule& draft,sf::Mode desired) {
        auto selected=level->m_editorUI->getSelectedObjects();
        if (!selected || selected->count()!=1) return false;
        auto object=typeinfo_cast<GameObject*>(selected->objectAtIndex(0));
        auto part=draft.part==sf::Part::Detail?picker::editor::Part::Detail:picker::editor::Part::Base;
        auto sprite=picker::editor::spriteFor(object,part);
        if (!sprite && draft.part==sf::Part::Either) {
            part=picker::editor::Part::Detail;sprite=picker::editor::spriteFor(object,part);
        }
        if (!sprite) return false;
        if (desired==sf::Mode::HSV) draft.hsv=hsv(sprite);
        else if (auto value=rgb(level,object,part)) draft.rgb=*value;
        else return false;
        draft.mode=desired;
        return true;
    }
    static bool use(EditorUI* ui,sf::Rule rule) {
        if (!rule.valid()) return false;
        auto state=ensure(ui);if (!state) return false;
        rule.enabled=true;state->rule=std::move(rule);prune(ui);
        return true;
    }
    static void disable(EditorUI* ui) {if (auto state=from(ui)) state->rule.enabled=false;}
    static void prune(EditorUI* ui) {
        if (!active(ui)) return;
        auto selected=ui->getSelectedObjects();
        std::vector<GameObject*> remove;
        for (unsigned i=0;selected && i<selected->count();++i) {
            auto object=static_cast<GameObject*>(selected->objectAtIndex(i));
            if (object && !allows(ui,object)) remove.push_back(object);
        }
        if (remove.empty()) return;
        for (auto object:remove) ui->deselectObject(object);
        ui->updateButtons();
    }
};

class SelectionFilterPopup final : public WorkspacePopup {
    WeakRef<LevelEditorLayer> editor;
    sf::Rule draft;
    TextInput *ids=nullptr,*color=nullptr;
    CCLabelTTF* status=nullptr;
    Chip mode,part,sat,lum;
    LevelEditorLayer* level() {
        auto current=editor.lock();
        return current && editorAlive(current->m_editorUI) ? current.data() : nullptr;
    }
    void sync() {
        constexpr std::array modes{"Sin color","RGB exacto","HSV exacto"};
        constexpr std::array parts{"Base o detalle","Solo base","Solo detalle"};
        mode.text->setString(modes[static_cast<unsigned>(draft.mode)]);
        part.text->setString(parts[static_cast<unsigned>(draft.part)]);
        sat.text->setString(draft.hsv.addS?"S: suma":"S: multiplica");
        lum.text->setString(draft.hsv.addV?"V: suma":"V: multiplica");
        sat.item->setVisible(draft.mode==sf::Mode::HSV);
        lum.item->setVisible(draft.mode==sf::Mode::HSV);
        color->setString(draft.mode==sf::Mode::RGB?fmt::format("#{:06X}",draft.rgb):
            draft.mode==sf::Mode::HSV?fmt::format("{:.2f}, {:.3f}, {:.3f}",draft.hsv.h,draft.hsv.s,draft.hsv.v):"");
    }
    void onMode(CCObject*) {draft.mode=sf::Mode((static_cast<unsigned>(draft.mode)+1)%3);sync();}
    void onPart(CCObject*) {
        draft.part=sf::Part((static_cast<unsigned>(draft.part)+1)%3);
        constexpr std::array parts{"Base o detalle","Solo base","Solo detalle"};
        part.text->setString(parts[static_cast<unsigned>(draft.part)]);
    }
    void onSat(CCObject*) {draft.hsv.addS=!draft.hsv.addS;sat.text->setString(draft.hsv.addS?"S: suma":"S: multiplica");}
    void onLum(CCObject*) {draft.hsv.addV=!draft.hsv.addV;lum.text->setString(draft.hsv.addV?"V: suma":"V: multiplica");}
    void captureTypes(CCObject*) {
        auto l=level();if (!l) return;
        auto types=SelectionFilterState::selectedTypes(l->m_editorUI);
        if (types.empty()) {status->setString("Selecciona objetos (hasta 128 tipos distintos).");return;}
        std::string text;
        for (auto type:types) {if (!text.empty()) text+=", ";text+=std::to_string(type);}
        ids->setString(text);
        status->setString(fmt::format("{} tipos recogidos de la selección.",types.size()).c_str());
    }
    void captureColor(CCObject*) {
        auto l=level();if (!l) return;
        if (!SelectionFilterState::captureColor(l,draft,draft.mode==sf::Mode::HSV?sf::Mode::HSV:sf::Mode::RGB)) {
            status->setString("Selecciona un solo objeto con color en esa parte.");return;
        }
        sync();status->setString("Color recogido de la selección.");
    }
    void apply(CCObject*) {
        auto l=level();if (!l) return;
        auto parsed=sf::parseIDs(ids->getString());
        if (!parsed) {status->setString("Usa hasta 128 IDs válidos separados por coma.");return;}
        draft.ids=std::move(*parsed);
        if (draft.mode==sf::Mode::RGB) {
            auto value=sf::parseRGB(color->getString());
            if (!value) {status->setString("Escribe el RGB como #RRGGBB.");return;}
            draft.rgb=*value;
        }
        if (draft.mode==sf::Mode::HSV) {
            auto value=sf::parseHSV(color->getString(),draft.hsv.addS,draft.hsv.addV);
            if (!value) {status->setString("Escribe H, S y V como tres números separados por coma.");return;}
            draft.hsv=*value;
        }
        if (!draft.valid()) {status->setString("Elige uno o más tipos, un color, o ambos.");return;}
        if (!SelectionFilterState::use(l->m_editorUI,draft)) return;
        draft.enabled=true;
        status->setString("Filtro activo: selección individual, por cuadro y seleccionar todo.");
    }
    void disable(CCObject*) {
        if (auto l=level()) SelectionFilterState::disable(l->m_editorUI);
        draft.enabled=false;
        status->setString("Filtro desactivado. Puedes volver a aplicarlo.");
    }
    bool init(LevelEditorLayer* l) {
        if (!surface(400,247,"Filtro de selección","TIPOS DE OBJETO / COLOR RGB O HSV",skin::mint)) return false;
        editor=WeakRef<LevelEditorLayer>(l);
        if (auto state=SelectionFilterState::from(l->m_editorUI)) draft=state->rule;
        label("IDs de objeto (separados por coma)",24,177,9.8f,skin::bright,true);
        std::string text;
        for (auto id:draft.ids) {if (!text.empty()) text+=", ";text+=std::to_string(id);}
        ids=input(142,157,248,text,false);ids->setMaxCharCount(1152);
        chip("Coger tipos",315,157,140,20,menu_selector(SelectionFilterPopup::captureTypes));
        mode=chip("",72,127,96,20,menu_selector(SelectionFilterPopup::onMode));
        part=chip("",193,127,135,20,menu_selector(SelectionFilterPopup::onPart));
        chip("Coger color",319,127,126,20,menu_selector(SelectionFilterPopup::captureColor));
        color=input(105,99,155,"",false);
        sat=chip("",222,99,93,19,menu_selector(SelectionFilterPopup::onSat));
        lum=chip("",334,99,93,19,menu_selector(SelectionFilterPopup::onLum));
        label("Tipos y color se aplican juntos si rellenas los dos.",24,76,9.4f,skin::dim,true);
        chip("Activar filtro",105,54,158,20,menu_selector(SelectionFilterPopup::apply));
        chip("Desactivar",292,54,159,20,menu_selector(SelectionFilterPopup::disable));
        status=label(draft.enabled?"Filtro activo.":"El filtro solo se aplica en esta sesión del editor.",24,25,9.1f,skin::mint,true);
        sync();return true;
    }
public:
    static void open(LevelEditorLayer* l) {
        if (!l || !editorAlive(l->m_editorUI) || ChildPopup::isOpen()) return;
        auto node=new SelectionFilterPopup;
        if (!node->init(l)) {delete node;return;}
        node->autorelease();node->setID("akiomae.editor-tools/selection-filter-popup");node->activate();
    }
};
