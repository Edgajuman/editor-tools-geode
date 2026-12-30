class SelectionQuickMenu final : public WorkspacePopup {
    struct Type {int id;std::vector<WeakRef<GameObject>> objects;};
    WeakRef<LevelEditorLayer> owner;
    std::vector<Type> types;
    static constexpr unsigned perPage=12;
    std::array<Chip,perPage> cells{};
    std::array<CCNode*,perPage> icons{};
    CCLabelTTF *status=nullptr,*breadcrumb=nullptr;
    int type=-1;
    unsigned page=0;
    EditorUI* editor() {
        auto l=owner.lock();
        if (!liveEditor(l.data()) || !editorAlive(l->m_editorUI) || l->m_playbackMode!=PlaybackMode::Not) return nullptr;
        return l->m_editorUI;
    }
    std::size_t count() const {return type<0?types.size():types[type].objects.size();}
    void refresh() {
        auto pages=std::max<std::size_t>(1,(count()+perPage-1)/perPage);
        page=std::min<unsigned>(page,unsigned(pages-1));
        breadcrumb->setString((type<0?fmt::format("Tipos ({})  /  {} de {}",count(),page+1,pages):
            fmt::format("Objeto #{}  /  {} instancias  /  {} de {}",types[type].id,count(),page+1,pages)).c_str());
        for (unsigned i=0;i<perPage;++i) {
            auto index=page*perPage+i;
            auto& cell=cells[i];bool valid=index<count();
            cell.item->setVisible(valid);cell.item->setEnabled(valid);
            if (!valid) continue;
            auto id=type<0?types[index].id:types[type].id;
            if (icons[i]->getTag()!=id) {
                icons[i]->setTag(id);
                cut_ui::glyph(icons[i],id,24.f);
            }
            if (type<0) bounded(cell.text,fmt::format("#{}  ×{}",id,types[index].objects.size()),104);
            else if (auto obj=types[type].objects[index].lock()) {
                auto p=obj->getPosition();
                bounded(cell.text,fmt::format("{} · {:.0f}, {:.0f}",index+1,p.x,p.y),104);
            } else cell.text->setString("Ya no está en el nivel");
        }
    }
    void pick(CCObject* sender) {
        auto index=page*perPage+static_cast<CCNode*>(sender)->getTag();
        if (index>=count()) return;
        if (type<0) {type=int(index);page=0;refresh();return;}
        auto ui=editor();
        auto obj=types[type].objects[index].lock();
        if (!ui || !obj || !ui->m_editorLayer->m_objects || !ui->m_editorLayer->m_objects->containsObject(obj.data())) {
            status->setString("El objeto ya no está disponible.");return;
        }
        auto only=CCArray::create();only->addObject(obj.data());
        ui->deselectAll();ui->selectObjects(only,true);
        ui->centerCameraOnPoint(obj->getPosition());onClose(nullptr);
    }
    void navigate(CCObject* sender) {
        auto action=static_cast<CCNode*>(sender)->getTag();
        if (!action) {type=-1;page=0;}
        else if (action>0 && (page+1)*perPage<count()) ++page;
        else if (action<0 && page) --page;
        refresh();
    }
public:
    static CCMenuItem* nativeButton(CCNode* node,std::string_view id,int depth=6) {
        if (!node || depth<0) return nullptr;
        if (node->getID()==id) return typeinfo_cast<CCMenuItem*>(node);
        auto children=node->getChildren();
        for (unsigned i=0;children && i<children->count();++i)
            if (auto button=nativeButton(static_cast<CCNode*>(children->objectAtIndex(i)),id,depth-1)) return button;
        return nullptr;
    }
    static CCMenuItem* commandButton(EditorUI* ui,int command) {
        if (command==0) return ui->m_rotateBtn;
        if (command==1) return ui->m_freeMoveBtn;
        if (command>=2 && command<=4) {
            auto id=std::array{"scale-button","scale-xy-button","warp-button"}[command-2];
            auto item=nativeButton(ui,id);
            if (!item && ui->m_editButtonDict) item=typeinfo_cast<CCMenuItem*>(ui->m_editButtonDict->objectForKey(43+command));
            return item;
        }
        if (command==5) return ui->m_editGroupBtn;
        if (command==6) return ui->m_editObjectBtn;
        if (command==7) return ui->m_copyBtn;
        return nullptr;
    }
private:
    bool init(LevelEditorLayer* layer) {
        owner=WeakRef<LevelEditorLayer>(layer);
        auto selected=layer->m_editorUI->getSelectedObjects();
        if (!selected || !selected->count()) return false;
        std::map<int,std::vector<WeakRef<GameObject>>> grouped;
        for (unsigned i=0;i<selected->count();++i)
            if (auto obj=typeinfo_cast<GameObject*>(selected->objectAtIndex(i))) grouped[obj->m_objectID].emplace_back(obj);
        for (auto& [id,items]:grouped) types.push_back({id,std::move(items)});
        if (types.empty() || !surface(560,344,"Selección del editor","OBJETOS POR TIPO   /   CONTROLES NATIVOS",skin::mint)) return false;
        std::stable_sort(types.begin(),types.end(),[](auto const& a,auto const& b){return a.objects.size()>b.objects.size();});
        breadcrumb=label("",25,268,10,skin::bright,true);
        for (unsigned i=0;i<perPage;++i) {
            auto x=80.f+(i%4)*133.f,y=231.f-(i/4)*52.f;
            cells[i]=chip("",x,y,122,46,menu_selector(SelectionQuickMenu::pick));
            cells[i].item->setTag(i);
            auto holder=cells[i].text->getParent();
            cells[i].text->setPositionY(10.f);
            icons[i]=CCNode::create();icons[i]->setPosition({61,30});icons[i]->setTag(-1);
            holder->addChild(icons[i],2);
        }
        for (int i=-1;i<=1;++i) {
            auto c=chip(std::array{"<","Tipos",">"}[i+1],280.f+i*62.f,103,57,21,menu_selector(SelectionQuickMenu::navigate));
            c.item->setTag(i);
        }
        status=label("Elige un tipo y luego una instancia para centrarla en el lienzo.",25,26,9,skin::dim,true);
        refresh();return true;
    }
public:
    static bool open(LevelEditorLayer* l) {
        auto menu=new SelectionQuickMenu;
        if (!menu->init(l)) {delete menu;return false;}
        menu->autorelease();menu->setID("akiomae.editor-tools/selection-inspector");menu->activate();return true;
    }
};

class SelectionActionsPopup final : public WorkspacePopup {
    static inline SelectionActionsPopup* current=nullptr;
    static constexpr float width=180;
    float height=308;
    WeakRef<LevelEditorLayer> owner;
    CCPoint anchor{};
    CCSize lastView{};
    void place() {
        auto win=CCDirector::get()->getWinSize();
        if (win.width<=12 || win.height<=12) return;
        lastView=win;
        auto requested=std::clamp(Mod::get()->getSavedValue<int>("context-menu-size",100),65,140)/100.f;
        m_mainLayer->setScale(std::min({requested,(win.width-12.f)/width,(win.height-12.f)/height}));
        auto a=m_mainLayer->convertToWorldSpace({0,0});
        auto b=m_mainLayer->convertToWorldSpace({width,height});
        auto w=std::abs(b.x-a.x),h=std::abs(b.y-a.y);
        constexpr float margin=6.f,gap=8.f;
        float x=anchor.x+gap+w<=win.width-margin?anchor.x+gap:anchor.x-gap-w;
        float y=anchor.y-h;
        if (y<margin && anchor.y+gap+h<=win.height-margin) y=anchor.y+gap;
        CCPoint desired{std::clamp(x,margin,std::max(margin,win.width-w-margin)),
            std::clamp(y,margin,std::max(margin,win.height-h-margin))};
        m_mainLayer->setPosition(m_mainLayer->getPosition()+convertToNodeSpace(desired)-convertToNodeSpace(a));
    }
    void resize(CCObject* sender) {
        auto mod=Mod::get();
        auto amount=mod->getSavedValue<int>("context-menu-size",100)+10*static_cast<CCNode*>(sender)->getTag();
        mod->setSavedValue("context-menu-size",std::clamp(amount,65,140));place();
    }
    void checkSize(float) {
        auto win=CCDirector::get()->getWinSize();
        if (win.width!=lastView.width || win.height!=lastView.height) place();
    }
    void choose(CCObject* sender) {
        auto action=static_cast<CCNode*>(sender)->getTag();
        auto l=owner.lock();
        if (!liveEditor(l.data()) || !editorAlive(l->m_editorUI) || l->m_playbackMode!=PlaybackMode::Not) {onClose(nullptr);return;}
        auto ui=l->m_editorUI;
        if (action>=9) {
            Ref<SelectionActionsPopup> self(this);onClose(nullptr);
            if (action==12) {SelectionFilterPopup::open(l.data());return;}
            if (action==13) {
                SelectionFilterState::disable(ui);
                Notification::create("Filtro de selección desactivado.",NotificationIcon::Info)->show();
                return;
            }
            sf::Rule rule;
            if (action==9) rule=sf::onlyTypes(SelectionFilterState::selectedTypes(ui));
            else SelectionFilterState::captureColor(l.data(),rule,action==10?sf::Mode::RGB:sf::Mode::HSV);
            if (!SelectionFilterState::use(ui,rule)) {
                Notification::create(action==9?"Selecciona objetos de hasta 128 tipos.":"Selecciona un solo objeto que tenga color.",
                    NotificationIcon::Info)->show();
                return;
            }
            auto message=action==9?fmt::format("Filtro activo: {} tipos de objeto.",rule.ids.size()):
                action==10?fmt::format("Filtro RGB activo: #{:06X}.",rule.rgb):"Filtro HSV activo.";
            Notification::create(message,NotificationIcon::Success)->show();
            return;
        }
        if (action==8) {
            Ref<SelectionActionsPopup> self(this);onClose(nullptr);
            picker::studio::exchange::exportSelection(l.data());return;
        }
        if (action<0) {
            Ref<SelectionActionsPopup> self(this);onClose(nullptr);
            SelectionQuickMenu::open(l.data());return;
        }
        auto button=SelectionQuickMenu::commandButton(l->m_editorUI,action);
        if (!button || !button->isEnabled()) return;
        Ref<CCMenuItem> keep(button);
        Ref<SelectionActionsPopup> self(this);
        onClose(nullptr);keep->activate();
    }
    bool init(LevelEditorLayer* l,unsigned count) {
        height=count?308.f:58.f;
        if (!prepare(width,height)) return false;
        owner=WeakRef<LevelEditorLayer>(l);
        setOpacity(0);
        auto active=SelectionFilterState::active(l->m_editorUI);
        label(active?"FILTRO ACTIVO":"SELECCIÓN",12,height-13,8,active?skin::mint:skin::dim,true);
        chip("−",112,height-13,17,17,menu_selector(SelectionActionsPopup::resize)).item->setTag(-1);
        chip("+",132,height-13,17,17,menu_selector(SelectionActionsPopup::resize)).item->setTag(1);
        chip("×",width-13,height-13,18,17,menu_selector(SelectionActionsPopup::closeTap));
        static constexpr std::array names{"Inspeccionar objetos","Rotar","Movimiento libre","Escala uniforme",
            "Escala X / Y","Warp","Editar grupos","Editar objeto","Copiar","Exportar .gdobj"};
        for (std::size_t i=0;count && i<names.size();++i) {
            auto row=chip(names[i],width*.5f,height-34.f-float(i)*21.5f,width-15,18,menu_selector(SelectionActionsPopup::choose));
            row.item->setTag(int(i)-1);
            if (i==0) paint(row,skin::mint,skin::surface);
            else if (i+1<names.size()) {
                auto button=SelectionQuickMenu::commandButton(l->m_editorUI,int(i)-1);
                if (!button || !button->isEnabled()) {row.item->setEnabled(false);paint(row,skin::panel,skin::dim);}
            }
        }
        auto filterRow=[&](int action,char const* title,float x,float y,float w,bool enabled=true) {
            auto row=chip(title,x,y,w,18,menu_selector(SelectionActionsPopup::choose));
            row.item->setTag(action);row.item->setEnabled(enabled);
            paint(row,skin::panel,enabled?skin::mint:skin::dim,enabled);
        };
        if (count) {
            filterRow(9,"Filtrar por tipos seleccionados",90,58,165);
            auto selected=l->m_editorUI->getSelectedObjects();
            auto object=count==1 && selected?typeinfo_cast<GameObject*>(selected->objectAtIndex(0)):nullptr;
            bool color=picker::editor::spriteFor(object,picker::editor::Part::Base) ||
                picker::editor::spriteFor(object,picker::editor::Part::Detail);
            filterRow(10,"Tomar RGB",48,36,81,color);
            filterRow(11,"Tomar HSV",132,36,81,color);
        }
        filterRow(12,"Ajustar filtro",active?54.f:90.f,14,active?92.f:165.f);
        if (active) filterRow(13,"Apagar",138,14,70);
        return true;
    }
    bool ccTouchBegan(CCTouch* touch,CCEvent* event) override {
        if (touch && !CCRectMake(0,0,width,height).containsPoint(m_mainLayer->convertToNodeSpace(touch->getLocation()))) {
            Ref<SelectionActionsPopup> self(this);onClose(nullptr);return true;
        }
        return WorkspacePopup::ccTouchBegan(touch,event);
    }
    void onExit() override {
        if (current==this) current=nullptr;
        WorkspacePopup::onExit();
    }
public:
    static bool dismiss() {
        if (!current) return false;
        Ref<SelectionActionsPopup> keep(current);keep->onClose(nullptr);return true;
    }
    static bool open(LevelEditorLayer* l) {
        if (!picker::appearance::contextMenu() || !l || !l->m_editorUI || l->m_editorUI->m_isPaused ||
            l->m_playbackMode!=PlaybackMode::Not || l->m_editorUI->m_uiHidden) return false;
        auto selected=l->m_editorUI->getSelectedObjects();
        unsigned count=selected?selected->count():0;
        if (!count && !SelectionFilterState::active(l->m_editorUI)) return false;
        auto p=geode::cocos::getMousePos();auto win=CCDirector::get()->getWinSize();
        if (p.y<l->m_editorUI->m_toolbarHeight || p.y>win.height || p.x<0 || p.x>win.width) return false;
        auto menu=new SelectionActionsPopup;
        if (!menu->init(l,count)) {delete menu;return false;}
        menu->autorelease();menu->setID("akiomae.editor-tools/selection-actions");current=menu;
        menu->anchor=p;menu->m_noElasticity=true;menu->activate();menu->place();
        menu->schedule(schedule_selector(SelectionActionsPopup::checkSize),.15f);
        return true;
    }
};
