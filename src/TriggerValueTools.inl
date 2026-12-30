namespace {
class TriggerValueTools final : public CCNode {
    using Store=picker::trigger_values::Clipboard;
    using Values=picker::trigger_values::Values;
    static inline Store clipboard;
    static constexpr auto id="akiomae.editor-tools/trigger-values";
    static constexpr float size=20.f,gap=23.f;
    // This helper is owned by the popup. Geode's WeakRef pool retains an
    // object until checked; polling a child-held WeakRef stops when it closes.
    SetupTriggerPopup* owner=nullptr;
    struct Control {Ref<CCMenuItemSpriteExtra> button;CCDrawNode* art=nullptr;ButtonSprite* base=nullptr;CCNode* eye=nullptr;};
    std::array<Control,4> controls{};
    unsigned revision=~0u;
    CCSize measured{};
    std::chrono::steady_clock::time_point nextLayout{};
    struct Selection {
        int type=0;
        std::vector<EffectGameObject*> objects;
    };
    struct Schema {std::set<int> tags,references;};

    static unsigned nativeActions(CCNode* node,int depth=6) {
        if (!node || depth<0) return 0;
        char const* title=nullptr;
        if (auto label=typeinfo_cast<CCLabelBMFont*>(node)) title=label->getString();
        if (!title) if (auto label=typeinfo_cast<CCLabelTTF*>(node)) title=label->getString();
        if (title) {
            std::string_view s(title);
            if (s=="Copy" || s=="COPY") return 1;
            if (s=="Paste" || s=="PASTE") return 2;
            if (s=="Default" || s=="DEFAULT") return 4;
        }
        unsigned result=0;
        for (auto child:node->getChildrenExt()) result|=nativeActions(child,depth-1);
        return result;
    }
    static Selection selection(SetupTriggerPopup* panel) {
        Selection out;
        if (!panel) return out;
        auto accept=[&](CCObject* o) {
            auto trigger=typeinfo_cast<EffectGameObject*>(o);
            if (!trigger || !trigger->isTrigger() || trigger->isColorTrigger() || trigger->m_objectID==1006 ||
                trigger->m_objectID==31) return false;
            if (!out.type) out.type=trigger->m_objectID;
            if (out.type!=trigger->m_objectID) return false;
            out.objects.push_back(trigger);return true;
        };
        if (auto list=panel->m_gameObjects;list && list->count()) {
            for (unsigned i=0;i<list->count();++i) if (!accept(list->objectAtIndex(i))) return {};
        } else if (!accept(panel->m_gameObject)) return {};
        return out;
    }

    static void keys(std::set<int>& result,CCDictionary* dict) {
        auto array=dict?dict->allKeys():nullptr;
        for (unsigned i=0;array && i<array->count();++i) {
            auto key=array->objectAtIndex(i);
            if (auto n=typeinfo_cast<CCInteger*>(key)) result.insert(n->getValue());
            else if (auto s=typeinfo_cast<CCString*>(key)) result.insert(s->intValue());
        }
    }
    static Schema schema(SetupTriggerPopup* panel,int id) {
        Schema out;
        for (auto dict:{panel->m_triggerValues,panel->m_inputNodes,panel->m_valueToggles,
                panel->m_valueControls,panel->m_customEasingLabels,panel->m_customEasingButtons})
            keys(out.tags,dict);
        keys(out.references,panel->m_idNameInputs);
        if (panel->m_easingLabel) {out.tags.insert(30);out.tags.insert(85);}
        // Alpha predates the generic input registry. Move/Rotate/Toggle use
        // the native dispatcher, including when a different page is visible.
        if (id==1007) out.tags.insert({10,35});
        if (id==901) out.tags.insert({10,28,29,30,85});
        if (id==1049) out.tags.insert(56);
        if (id==1346) out.tags.insert({10,30,68,69,85});
        return out;
    }
    static Values snapshot(SetupTriggerPopup* panel,EffectGameObject* obj,Schema const& fields) {
        Values data;
        for (auto tag:fields.tags) {
            if (!picker::trigger_values::editable(tag,fields.references)) continue;
            auto value=obj->m_objectID==1007 && tag==35?obj->m_opacity:
                obj->m_objectID==1007 && tag==10?obj->m_duration:panel->getTriggerValue(tag,obj);
            if (std::isfinite(value)) data.emplace(tag,value);
        }
        return data;
    }
    static void toast(std::string const& message,bool ok=false) {
        Notification::create(message,ok?NotificationIcon::Success:NotificationIcon::Info,2.5f)->show();
    }
    SetupTriggerPopup* attachedPopup() {
        for (auto p=getParent();p;p=p->getParent()) if (p==owner) return owner;
        return nullptr;
    }
    static EffectGameObject* probeTarget(SetupTriggerPopup* panel) {
        if (panel->m_gameObjects && panel->m_gameObjects->count()>1) return nullptr;
        auto target=panel->m_gameObject;
        if (!target && panel->m_gameObjects && panel->m_gameObjects->count()==1)
            target=typeinfo_cast<EffectGameObject*>(panel->m_gameObjects->objectAtIndex(0));
        if (!target || !target->isTrigger() || target->m_objectID==31 || target->m_objectID==3032 ||
            typeinfo_cast<CheckpointGameObject*>(target) || typeinfo_cast<EndTriggerGameObject*>(target)) return nullptr;
        return target;
    }
    static void probe(SetupTriggerPopup* panel,LevelEditorLayer* level) {
        auto object=probeTarget(panel);if (!object) return;
        auto scene=WeakRef<LevelEditorLayer>(level);auto trigger=WeakRef<EffectGameObject>(object);
        panel->onClose(nullptr);
        Loader::get()->queueInMainThread([scene,trigger] {
            auto l=scene.lock();auto target=trigger.lock();
            if (!l || l.data()!=LevelEditorLayer::get() || !target || !editorAlive(l->m_editorUI)) return;
            auto transport=picker::studio::Transport::from(l.data());
            if (!transport || !transport->probe(target.data())) toast("No se pudo iniciar la prueba de ese trigger.");
            else toast("Prueba de un solo trigger. Los otros no se activarán.");
        });
    }
    static void refreshControls(SetupTriggerPopup* panel,EffectGameObject* obj,Values const& values) {
        auto previous=panel->m_disableSliderDelegate;
        panel->m_disableSliderDelegate=true;
        for (auto const& [tag,requested]:values) {
            auto effective=panel->getTriggerValue(tag,obj);
            if (!std::isfinite(effective)) effective=requested;
            panel->updateValueControls(tag,effective);
            if (panel->m_inputNodes && panel->m_inputNodes->objectForKey(tag)) panel->updateInputNode(tag,effective);
            if (panel->m_valueToggles && panel->m_valueToggles->objectForKey(tag)) panel->updateToggleItem(tag,effective!=0.f);
            if (panel->m_minSliderValues && panel->m_minSliderValues->objectForKey(tag)) panel->updateSlider(tag,effective);
        }
        panel->m_disableSliderDelegate=previous;
        if (auto rotate=typeinfo_cast<SetupRotateCommandPopup*>(panel)) rotate->updateControlVisibility();
        if (auto move=typeinfo_cast<SetupMoveCommandPopup*>(panel)) move->updateControlVisibility();
        panel->refreshGroupVisibility();
        panel->updateEditorLabel();
    }
    void interact(CCObject* sender) {
        auto live=attachedPopup();
        auto level=LevelEditorLayer::get();
        if (!live || !level || !editorAlive(level->m_editorUI) || level->m_playbackMode!=PlaybackMode::Not) return;
        Ref<TriggerValueTools> keep(this);
        Ref<SetupTriggerPopup> panel(live);
        auto action=static_cast<CCNode*>(sender)->getTag();
        if (action==3) {probe(panel.data(),level);return;}
        auto sel=selection(panel.data());
        if (!sel.type) return;
        auto fields=schema(panel.data(),sel.type);
        if (action==0) {
            auto values=snapshot(panel.data(),sel.objects.front(),fields);
            if (values.empty()) {toast("Este panel no expone valores compatibles para copiar.");return;}
            clipboard={sel.type,std::move(values)};
            toast(sel.objects.size()==1?"Valores del trigger copiados.":"Valores del primer trigger copiados.",true);
            return;
        }
        Values values;
        if (action==1) {
            if (!clipboard.matches(sel.type)) {toast("Primero copia valores de un trigger del mismo tipo.");return;}
            values=picker::trigger_values::select(clipboard.values,fields.tags,fields.references);
        } else {
            auto stock=typeinfo_cast<EffectGameObject*>(GameObject::createWithKey(sel.type));
            if (!stock || stock->m_objectID!=sel.type) {toast("El juego no pudo obtener los valores predeterminados.");return;}
            values=snapshot(panel.data(),stock,fields);
        }
        if (values.empty()) {toast("No hay valores compatibles para aplicar.");return;}
        applyValues(panel.data(),sel,values,level);
    }
    static void applyValues(SetupTriggerPopup* panel,Selection const& sel,Values const& values,LevelEditorLayer* level) {
        panel->closeInputNodes();
        if (auto alpha=typeinfo_cast<SetupOpacityPopup*>(panel);alpha && sel.type==1007) {
            for (auto obj:sel.objects) {
                if (auto i=values.find(10);i!=values.end()) obj->m_duration=i->second;
                if (auto i=values.find(35);i!=values.end()) obj->m_opacity=i->second;
            }
            alpha->determineStartValues();
            if (auto i=values.find(10);i!=values.end()) {
                alpha->m_fadeTime=i->second;
                alpha->updateDurLabel(true);
                if (alpha->m_fadeTimeInput) alpha->m_fadeTimeInput->setString(fmt::format("{:.2f}",i->second));
            }
            if (auto i=values.find(35);i!=values.end()) {
                alpha->m_opacity=i->second;
                if (alpha->m_opacitySlider) alpha->m_opacitySlider->setValue(std::clamp(i->second,0.f,1.f));
                alpha->updateOpacityLabel();
            }
        } else {
            std::vector<std::pair<int,int>> wiring;wiring.reserve(sel.objects.size());
            for (auto obj:sel.objects) wiring.emplace_back(obj->m_targetGroupID,obj->m_centerGroupID);
            for (auto [tag,value]:values) panel->valueChanged(tag,value);
            for (std::size_t i=0;i<sel.objects.size();++i) {
                sel.objects[i]->m_targetGroupID=wiring[i].first;
                sel.objects[i]->m_centerGroupID=wiring[i].second;
            }
            if (panel->m_easingLabel) {
                if (auto i=values.find(30);i!=values.end()) panel->m_easingType=static_cast<EasingType>(int(i->second));
                if (auto i=values.find(85);i!=values.end()) panel->m_easingRate=i->second;
                panel->updateEaseLabel();
                if (panel->m_easingRateLabel) panel->updateEaseRateLabel();
                if (panel->m_easingRateButton) panel->toggleEaseRateVisibility();
            }
            refreshControls(panel,sel.objects.front(),values);
        }
        level->dirtifyTriggers();
        // The fields now show the result; avoid toasts covering them.
    }
    void paintControl(Control& control,unsigned index) {
        namespace a=picker::appearance;
        auto style=a::dockStyle(control.button->getID());
        auto alpha=style.opacity/100.f;
        auto ink=skin::ink(style.ink,alpha);
        glyphs::clear(control.art);
        auto color=[](unsigned value) {return picker::editor::native(RGB::fromPacked(value));};
        if (control.base) {
            control.base->setColor(style.background==a::DockStyle{}.background?ccc3(255,255,255):color(style.background));
            control.base->setOpacity(static_cast<GLubyte>(255*alpha));
        }
        auto tuned=style.border!=a::DockStyle{}.border || style.borderOpacity!=100;
        if (!control.base || tuned) {
            auto line=skin::ink(style.border,style.borderOpacity/100.f*alpha);
            auto fill=control.base?ccc4f(0,0,0,0):skin::ink(style.background,alpha);
            glyphs::rounded(control.art,{size*.5f,size*.5f},18,18,4.f,fill,line,line.a>0.f?.48f:0.f);
        }
        if (index==3 && control.eye) {
            control.eye->removeFromParentAndCleanup(true);control.eye=nullptr;
        }
        if (index==3 && a::iconStyle()==0) {
            if (auto sprite=CCSprite::create("eye-classic.png"_spr)) {
                sprite->setPosition({size*.5f,size*.5f});
                sprite->setScale(15.f/std::max(1.f,sprite->getContentSize().width));
                sprite->setColor(color(style.ink));sprite->setOpacity(static_cast<GLubyte>(255*alpha));
                control.art->getParent()->addChild(sprite,2);control.eye=sprite;return;
            }
        }
        constexpr std::array icons{glyphs::Icon::Copy,glyphs::Icon::Paste,glyphs::Icon::Reset,glyphs::Icon::Eye};
        glyphs::paint(control.art,icons[index],{size*.5f,size*.5f},14.f,ink,ink);
    }
    static constexpr auto ninKazEye="ninkaz.editor_utils/hide-btn";
    static void collectNinKazButtons(CCNode* node,std::vector<CCNode*>& found,unsigned depth) {
        if (!node || !depth) return;
        if (node->getID()==ninKazEye) {found.push_back(node);return;}
        for (auto child:node->getChildrenExt()) collectNinKazButtons(child,found,depth-1);
    }
    static void keepOneNinKazButton(SetupTriggerPopup* panel) {
        if (!Loader::get()->getLoadedMod("ninkaz.editor_utils")) return;
        std::vector<CCNode*> buttons;
        collectNinKazButtons(panel,buttons,8);
        if (buttons.size()<2) return;
        // The newest SetupMixed listener inserts the current popup's button.
        // Leave that native toggle intact and reflow only affected side menus.
        std::vector<CCNode*> menus;
        buttons.pop_back();
        for (auto button:buttons) if (auto menu=button->getParent()) {
            if (std::ranges::find(menus,menu)==menus.end()) menus.push_back(menu);
            button->removeFromParentAndCleanup(true);
        }
        for (auto menu:menus) if (menu->getLayout()) menu->updateLayout();
    }
    static void scan(CCNode* node,std::vector<CCRect>& occupied,CCSize screen,unsigned depth) {
        if (!node || !depth || !node->isVisible() ||
            node->getID().starts_with("akiomae.editor-tools/trigger-")) return;
        if (node->getID()==ninKazEye || node->getID()=="ninkaz.editor_utils/multi-edit-btn" ||
            typeinfo_cast<CCMenuItem*>(node) || typeinfo_cast<CCLabelBMFont*>(node) || typeinfo_cast<CCLabelTTF*>(node) ||
            typeinfo_cast<CCTextInputNode*>(node) || typeinfo_cast<Slider*>(node)) {
            auto s=node->getContentSize();
            auto a=node->convertToWorldSpace({0,0}),b=node->convertToWorldSpace({s.width,s.height});
            auto w=std::abs(b.x-a.x),h=std::abs(b.y-a.y);
            if (w>1 && h>1 && w<screen.width*.97f && h<screen.height*.75f)
                occupied.emplace_back(std::min(a.x,b.x)-2,std::min(a.y,b.y)-2,w+4,h+4);
        }
        for (auto child:node->getChildrenExt()) scan(child,occupied,screen,depth-1);
    }
    void adjust() {
        auto panel=attachedPopup();
        if (!panel || !panel->m_buttonMenu) return;
        namespace a=picker::appearance;
        auto menu=panel->m_buttonMenu;
        keepOneNinKazButton(panel);
        auto window=CCDirector::get()->getWinSize();
        measured=window;
        if (revision!=a::dockRevision) {
            revision=a::dockRevision;
            for (unsigned i=0;i<controls.size();++i) if (controls[i].button) paintControl(controls[i],i);
        }
        // Native popups center the button menu in window coordinates.
        auto halfW=std::min(panel->m_width*.5f,window.width*.5f);
        auto halfH=std::min(panel->m_height*.5f,window.height*.5f);
        CCPoint center{window.width*.5f,window.height*.5f};
        std::vector<CCRect> occupied;
        scan(panel,occupied,window,7);
        if (auto l=LevelEditorLayer::get();l && editorAlive(l->m_editorUI))
            scan(l->m_editorUI->m_objectInfoLabel,occupied,window,2);
        namespace layout=picker::overlay_layout;
        std::vector<layout::Box> boxes;
        for (auto const& box:occupied) boxes.push_back({box.origin.x,box.origin.y,box.size.width,box.size.height});
        auto visible=[&](unsigned i) {
            auto& button=controls[i].button;
            return button && a::dockStyle(button->getID()).visible;
        };
        auto set=[&](unsigned i,std::optional<layout::Point> place,float scale=1.f) {
            auto& button=controls[i].button;
            if (!button) return;
            if (!visible(i)) place.reset();
            button->setVisible(place.has_value());button->setEnabled(place.has_value());
            if (place) {
                auto origin=menu->convertToWorldSpace({0,0}),unit=menu->convertToWorldSpace({1,1});
                auto menuScale=std::max(.1f,std::max(std::abs(unit.x-origin.x),std::abs(unit.y-origin.y)));
                auto wantedScale=scale/menuScale;
                if (button->m_baseScale!=wantedScale) {button->setScale(wantedScale);button->m_baseScale=wantedScale;}
                button->setPosition(menu->convertToNodeSpace({place->x,place->y}));
                boxes.push_back(layout::bounds(*place,size*scale+3,size*scale+3));
            }
        };
        auto top=std::min(window.height-13,center.y+halfH-15);
        auto eye=visible(3)?layout::nearest({center.x+halfW+13,top},size,size,{window.width,window.height},boxes):std::nullopt;
        set(3,eye);
        auto n=unsigned(visible(0))+unsigned(visible(1))+unsigned(visible(2));
        auto row=layout::clipboardStrip({center.x-halfW-13,top},{window.width,window.height},size,gap-size,n,boxes);
        unsigned slot=0;
        for (unsigned i=0;i<3;++i) {
            auto point=visible(i) && row?std::optional{row->items[slot++]}:std::nullopt;
            set(i,point,row?row->scale:1.f);
        }
    }
    bool init(SetupTriggerPopup* panel,bool clipboardAvailable,bool testAvailable) {
        if (!CCNode::init()) return false;
        owner=panel;
        namespace a=picker::appearance;
        constexpr std::array ids{a::triggerCopy,a::triggerPaste,a::triggerReset,a::triggerProbe};
        for (unsigned i=0;i<controls.size();++i) {
            if (i==3?!testAvailable:!clipboardAvailable) continue;
            auto& control=controls[i];
            auto body=CCNode::create();body->setContentSize({size,size});
            control.art=CCDrawNode::create();body->addChild(control.art,1);
            if (auto base=ButtonSprite::create(" ",20,true,"bigFont.fnt",i==3?"GJ_button_04.png":"GJ_button_01.png",20.f,.35f)) {
                control.base=base;
                auto dimensions=base->getContentSize();
                base->setScaleX(size/std::max(1.f,dimensions.width));
                base->setScaleY(size/std::max(1.f,dimensions.height));
                base->setPosition({size*.5f,size*.5f});body->addChild(base);
            }
            auto button=CCMenuItemSpriteExtra::create(body,this,menu_selector(TriggerValueTools::interact));
            if (!button) return false;
            button->setTag(int(i));button->setID(ids[i]);button->m_scaleMultiplier=.93f;
            button->setVisible(false);button->setEnabled(false);control.button=Ref<CCMenuItemSpriteExtra>(button);
        }
        for (auto const& control:controls) if (control.button) panel->m_buttonMenu->addChild(control.button.data(),110);
        return true;
    }
    void visit() override {
        auto now=std::chrono::steady_clock::now();
        if (now>=nextLayout || measured!=CCDirector::get()->getWinSize() || revision!=picker::appearance::dockRevision) {
            nextLayout=now+std::chrono::milliseconds(420);adjust();
        }
        CCNode::visit();
    }
    static void scanScene(CCNode* node,LevelEditorLayer* level,unsigned depth) {
        if (!node || !depth || !node->isVisible() || node==level->m_objectLayer) return;
        if (auto panel=typeinfo_cast<SetupTriggerPopup*>(node)) {install(panel);return;}
        if (typeinfo_cast<CCMenu*>(node)) return;
        for (auto child:node->getChildrenExt()) scanScene(child,level,depth-1);
    }
public:
    static std::vector<double> undoSnapshot(SetupTriggerPopup* panel) {
        if (panel->m_gameObjects && panel->m_gameObjects->count()>64) return {};
        auto sel=selection(panel);
        if (!sel.type || sel.objects.size()>64) return {};
        auto fields=schema(panel,sel.type);
        auto values=snapshot(panel,sel.objects.front(),fields);
        for (auto object:sel.objects)
            if (snapshot(panel,object,fields)!=values) return {};
        std::vector<double> out;out.reserve(1+2*values.size());
        if (!values.empty()) out.push_back(sel.type);
        for (auto [tag,value]:values) {out.push_back(tag);out.push_back(value);}
        return out;
    }
    static bool undoRestore(SetupTriggerPopup* panel,LevelEditorLayer* level,std::vector<double> const& data) {
        if (panel->m_gameObjects && panel->m_gameObjects->count()>64) return false;
        auto sel=selection(panel);
        if (!sel.type || data.empty() || int(data.front())!=sel.type || sel.objects.size()>64) return false;
        auto fields=schema(panel,sel.type);
        Values values;
        for (std::size_t i=1;i+1<data.size();i+=2)
            if (auto tag=int(data[i]); fields.tags.contains(tag) && picker::trigger_values::editable(tag,fields.references))
                values[tag]=static_cast<float>(data[i+1]);
        if (values.empty()) return false;
        auto present=snapshot(panel,sel.objects.front(),fields);
        std::erase_if(values,[&](auto const& value) {
            return std::ranges::all_of(sel.objects,[&](auto obj) {
                // Single-target windows can keep the unchanged native inputs
                // intact. Multi-edit uses the dispatcher on all participants.
                return obj==sel.objects.front() && present.contains(value.first) && present.at(value.first)==value.second;
            });
        });
        if (!values.empty()) applyValues(panel,sel,values,level);
        return true;
    }
    static void install(SetupTriggerPopup* panel) {
        if (!panel || !panel->m_mainLayer || !panel->m_buttonMenu) return;
        if (auto existing=typeinfo_cast<TriggerValueTools*>(panel->m_mainLayer->getChildByID(id))) {existing->adjust();return;}
        if (panel->m_mainLayer->getChildByID(id)) return;
        keepOneNinKazButton(panel);
        auto values=selection(panel).type && nativeActions(panel->m_buttonMenu)!=7;
        auto test=probeTarget(panel)!=nullptr;
        if (!values && !test) return;
        auto node=new TriggerValueTools;
        if (!node->init(panel,values,test)) {delete node;return;}
        node->setID(id);panel->m_mainLayer->addChild(node);node->adjust();node->release();
    }
    static void findInEditor(EditorUI* ui) {
        if (!editorAlive(ui)) return;
        scanScene(CCDirector::get()->getRunningScene(),ui->m_editorLayer,6);
    }
};
}

class $modify(EditorToolsTriggerConstruction,SetupTriggerPopup) {
    bool init(EffectGameObject* object,CCArray* objects,float width,float height,int background,float offset) {
        if (!SetupTriggerPopup::init(object,objects,width,height,background,offset)) return false;
        // Unlike the virtual Show entry, the trigger constructor is not shared
        // with SetTextPopup. Wait until the derived popup finishes building.
        auto level=LevelEditorLayer::get();
        if (level && editorAlive(level->m_editorUI)) {
            Loader::get()->queueInMainThread([panel=Ref<SetupTriggerPopup>(static_cast<SetupTriggerPopup*>(this)),
                editor=WeakRef<LevelEditorLayer>(level)] {
                auto current=editor.lock();
                if (!current || current.data()!=LevelEditorLayer::get() || !editorAlive(current->m_editorUI) ||
                    !panel->isVisible()) return;
                for (auto p=panel->getParent();p;p=p->getParent())
                    if (p==CCDirector::get()->getRunningScene()) {TriggerValueTools::install(panel.data());return;}
            });
        }
        return true;
    }
};
