namespace shortcuts {
constexpr int nativeBase=1000;
constexpr std::array nativeNames{"Voltear X","Voltear Y","Rotar derecha","Rotar izquierda",
    "Rotar 45 derecha","Rotar 45 izquierda","Rotar libre","Rotar a la rejilla",
    "Escala uniforme","Escala X/Y","Warp"};
constexpr int firstNativeTag=37;
constexpr std::array nativeIds{"flip-x-button","flip-y-button","rotate-cw-button","rotate-ccw-button",
    "rotate-cw-45-button","rotate-ccw-45-button","rotate-free-button","rotate-snap-button",
    "scale-button","scale-xy-button","warp-button"};

CCMenuItem* byId(CCNode* node,std::string_view id,int depth=8) {
    if (!node || !depth) return nullptr;
    if (node->getID()==id) return typeinfo_cast<CCMenuItem*>(node);
    auto children=node->getChildren();
    for (unsigned i=0;children && i<children->count();++i)
        if (auto button=byId(static_cast<CCNode*>(children->objectAtIndex(i)),id,depth-1)) return button;
    return nullptr;
}
bool visible(CCNode* node) {
    if (!node) return false;
    for (;node;node=node->getParent()) if (!node->isVisible()) return false;
    return true;
}
bool hit(CCMenuItem* button,CCPoint world) {
    auto s=button->getContentSize();
    return CCRectMake(0,0,s.width,s.height).containsPoint(button->convertToNodeSpace(world));
}
CCMenuItem* toolbarButton(CCNode* root,int tag,std::optional<CCPoint> where={},int depth=8) {
    if (!root || !root->isVisible() || depth<0) return nullptr;
    if (root->getTag()==tag) if (auto item=typeinfo_cast<CCMenuItem*>(root);item && (!where || hit(item,*where))) return item;
    auto children=root->getChildren();
    for (unsigned i=0;children && i<children->count();++i)
        if (auto item=toolbarButton(static_cast<CCNode*>(children->objectAtIndex(i)),tag,where,depth-1)) return item;
    return nullptr;
}
CCMenuItem* native(EditorUI* ui,int index,std::optional<CCPoint> where={}) {
    if (!ui || index<0 || index>=int(nativeNames.size())) return nullptr;
    // D-pad mode and legacy mode have different node hierarchies. Use the native
    // transform tags in both bars, even when Node IDs or a layout mod renames them.
    auto tag=firstNativeTag+index;
    if (auto item=toolbarButton(ui->m_dpadMoveNode,tag,where);visible(item)) return item;
    if (auto item=toolbarButton(ui->m_editButtonBar,tag,where);visible(item)) return item;
    if (auto item=byId(ui,nativeIds[index]);item && visible(item) && (!where || hit(item,*where))) return item;
    return nullptr;
}
std::string_view title(int id) {
    return id>=nativeBase?nativeNames[id-nativeBase]:names[id];
}
auto& assignments() {
    static auto data=[] {
        std::map<int,Keybind> out;
        auto read=[&](int id) {
            auto raw=Mod::get()->getSavedValue<std::string>(fmt::format("editor-shortcut/{}",id));
            if (!raw.empty()) if (auto parsed=Keybind::fromString(raw);parsed.isOk()) out.emplace(id,parsed.unwrap());
        };
        for (int i=0;i<int(names.size());++i) read(i);
        for (int i=0;i<int(nativeNames.size());++i) read(nativeBase+i);
        return out;
    }();
    return data;
}
void save(int id,std::optional<Keybind> value) {
    if (value) assignments().insert_or_assign(id,*value);
    else assignments().erase(id);
    Mod::get()->setSavedValue(fmt::format("editor-shortcut/{}",id),value?value->toString():std::string{});
}
bool vanilla(Keybind const& key) {
    auto chord=key.toVanillaChord();
    auto manager=GJKeybindManager::sharedState();
    return chord && manager && !manager->actionsForChord(*chord).empty();
}
bool addon(Keybind const& key) {
    for (auto mod:Loader::get()->getAllMods()) if (mod && mod->isLoaded())
        for (auto const& id:mod->getSettingKeys())
            if (auto s=geode::cast::typeinfo_pointer_cast<geode::KeybindSettingV3>(mod->getSetting(id));
                s && std::ranges::find(s->getValue(),key)!=s->getValue().end()) return true;
    return false;
}

Keybind fromEvent(KeyboardInputData const& event) {
    auto modifiers=event.modifiers;
    // The raw-input event is authoritative; also recover a held Alt after
    // focus returns to GD, when the loader may not have seen the Alt press.
    if (picker::platform::held(picker::platform::Key::Alt)) modifiers|=KeyboardModifier::Alt;
    return {event.key,modifiers};
}

bool canRun(EditorUI* ui) {
    return editorAlive(ui) && !ui->m_isPaused && !ui->m_uiHidden &&
        ui->m_editorLayer->m_playbackMode==PlaybackMode::Not && !ChildPopup::isOpen() &&
        !PickerPanel::isOpen() && !hasNativeEditorPopup(ui);
}

void invokeNative(EditorUI* ui,int index) {
    if (!canRun(ui) || index<0 || index>=int(nativeNames.size()) ||
        (!ui->m_selectedObject && (!ui->m_selectedObjects || !ui->m_selectedObjects->count()))) return;
    // These are the callbacks used by GD's toolbar itself. A node with the
    // corresponding command tag is enough; the toolbar may not be mounted
    // in Build mode or may have been replaced by another mod.
    auto sender=CCNode::create();sender->setTag(firstNativeTag+index);
    if (index==6) ui->activateRotationControl(sender);
    else if (index==8 || index==9) ui->activateScaleControl(sender);
    else if (index==10) ui->activateTransformControl(sender);
    else ui->transformObjectCall(sender);
}

class Capture final : public WorkspacePopup {
    static inline Capture* active=nullptr;
    int id=0;
    std::optional<Keybind> candidate;
    CCLabelTTF *binding=nullptr,*warning=nullptr;
    Chip confirm;
    std::optional<int> duplicate() const {
        if (candidate) for (auto const& [other,key]:assignments()) if (other!=id && key==*candidate) return other;
        return {};
    }
    void refresh() {
        auto existing=assignments().find(id);
        bounded(binding,candidate?candidate->toString():existing==assignments().end()?"Sin atajo":existing->second.toString(),262);
        bool blocked=candidate && (vanilla(*candidate) || addon(*candidate));
        auto other=duplicate();
        bounded(warning,blocked?"Ese atajo ya está reservado por GD o Geode. Elige otro.":
            other?fmt::format("Ocupado por {}. Puedes reasignarlo.",title(*other)):"Presiona una tecla o una combinación; Esc cancela.",303);
        confirm.text->setString(other?"Reasignar":"Guardar");
        confirm.item->setEnabled(candidate.has_value() && !blocked);
        paint(confirm,blocked||!candidate?skin::button:skin::mint,blocked||!candidate?skin::dim:skin::surface);
    }
    void apply(CCObject*) {
        if (!candidate || vanilla(*candidate) || addon(*candidate)) {refresh();return;}
        if (auto other=duplicate()) save(*other,{});
        save(id,candidate);
        Notification::create(fmt::format("{}: {}",title(id),candidate->toString()),NotificationIcon::Success)->show();
        onClose(nullptr);
    }
    void clear(CCObject*) {save(id,{});onClose(nullptr);}
    bool init(int action) {
        id=action;
        if (!surface(336,170,"Atajo de teclado",std::string(title(id)).c_str(),skin::mint)) return false;
        binding=label("",168,88,18,skin::bright);
        warning=label("",168,60,8.5f,skin::dim);
        chip("Quitar",68,25,90,21,menu_selector(Capture::clear));
        confirm=chip("Guardar",256,25,107,21,menu_selector(Capture::apply));
        refresh();return true;
    }
    void onExit() override {
        if (active==this) active=nullptr;
        WorkspacePopup::onExit();
    }
public:
    static void open(int action,std::function<void()> back={}) {
        auto p=new Capture;
        if (!p->init(action)) {delete p;return;}
        p->m_return=std::move(back);
        p->autorelease();active=p;p->activate();
    }
    static bool rightClick(EditorUI* ui,CCPoint where) {
        if (ui->m_isPaused || ui->m_uiHidden || ui->m_editorLayer->m_playbackMode!=PlaybackMode::Not) return false;
        for (int i=0;i<int(nativeNames.size());++i) {
            if (!native(ui,i,where)) continue;
            Loader::get()->queueInMainThread([owner=WeakRef<EditorUI>(ui),i] {
                auto l=owner.lock();
                if (editorAlive(l.data()) && !ChildPopup::isOpen() && !hasNativeEditorPopup(l.data())) open(nativeBase+i);
            });
            return true;
        }
        return false;
    }
    static void install() {
        static auto listener=KeyboardInputEvent().listen([](KeyboardInputData& event) {
            using Action=KeyboardInputData::Action;
            static std::optional<enumKeyCodes> swallowed;
            if (event.action!=Action::Press) {
                if (swallowed!=event.key) return false;
                if (event.action==Action::Release) swallowed.reset();
                return true;
            }
            auto key=fromEvent(event);
            if (active) {
                if (event.key==enumKeyCodes::KEY_Escape) {swallowed=event.key;active->onClose(nullptr);return true;}
                auto e=event.key;
                using K=enumKeyCodes;
                if (!(e>=K::KEY_A && e<=K::KEY_Z) && !(e>=K::KEY_Zero && e<=K::KEY_Nine) &&
                    !(e>=K::KEY_F1 && e<=K::KEY_F24)) return true;
                active->candidate=key;active->refresh();swallowed=event.key;return true;
            }
            auto l=LevelEditorLayer::get();
            auto ui=l?l->m_editorUI:nullptr;
            if (!canRun(ui)) return false;
            for (auto const& [action,value]:assignments()) if (value==key) {
                if (action>=nativeBase) {
                    if (!ui->m_selectedObject && (!ui->m_selectedObjects || !ui->m_selectedObjects->count())) return false;
                    // Leave the keyboard dispatcher before opening editor gizmos.
                    Loader::get()->queueInMainThread([owner=WeakRef<EditorUI>(ui),index=action-nativeBase] {
                        auto editor=owner.lock();invokeNative(editor.data(),index);
                    });
                } else tools_ui::open(static_cast<Tool>(action));
                swallowed=event.key;return true;
            }
            return false;
        },-25);
    }
};

class NativeShortcutList final : public WorkspacePopup {
    void edit(CCObject* sender) {
        auto i=static_cast<CCNode*>(sender)->getTag();
        onClose(nullptr);Capture::open(nativeBase+i,[]{NativeShortcutList::open();});
    }
    bool init() override {
        if (!surface(460,278,"Atajos de transformación","CONTROLES NATIVOS   /   GD 2.2091",skin::mint)) return false;
        for (int i=0;i<int(nativeNames.size());++i) {
            auto found=assignments().find(nativeBase+i);
            auto text=fmt::format("{}  ·  {}",nativeNames[i],found==assignments().end()?"Sin atajo":found->second.toString());
            auto button=chip("",i%2==0?118.f:342.f,201.f-(i/2)*29.f,211,22,menu_selector(NativeShortcutList::edit));
            button.item->setTag(i);bounded(button.text,text,199);
        }
        label("También puedes hacer clic derecho sobre la herramienta en la barra de edición.",24,24,8,skin::dim,true);
        return true;
    }
public:
    static void open() {
        auto p=new NativeShortcutList;
        if (!p->init()) {delete p;return;}
        p->autorelease();p->activate();
    }
};
}
