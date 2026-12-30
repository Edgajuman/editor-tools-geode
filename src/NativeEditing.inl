namespace {
bool editorAlive(EditorUI* ui) {
    auto level=LevelEditorLayer::get();
    if (!ui || !level || level->m_editorUI!=ui || !level->m_objectLayer || !level->getParent() ||
        !ui->getParent() || !level->m_objectLayer->getParent()) return false;
    auto director=CCDirector::get();
    auto root=director->getRunningScene();
    if (!root || director->getNextScene()) return false;
    for (auto node=static_cast<CCNode*>(level);node;node=node->getParent()) if (node==root) return true;
    return false;
}

bool hasNativeEditorPopup(EditorUI* ui) {
    if (!editorAlive(ui)) return false;
    auto present=[](CCNode* root) {
        auto kids=root?root->getChildren():nullptr;
        for (unsigned i=0;kids && i<kids->count();++i)
            if (auto alert=typeinfo_cast<FLAlertLayer*>(kids->objectAtIndex(i));alert && alert->isVisible() && alert->isRunning()) return true;
        return false;
    };
    auto layer=ui->m_editorLayer;
    return present(CCDirector::get()->getRunningScene()) || present(layer) || present(ui);
}

bool raiseEditorAlert(FLAlertLayer* alert) {
    auto l=LevelEditorLayer::get();
    auto parent=alert?alert->getParent():nullptr;
    if (!l || !editorAlive(l->m_editorUI) || !parent || !alert->isRunning() || !alert->isVisible()) return false;
    auto kids=parent->getChildren();
    auto z=alert->getZOrder();
    for (unsigned i=0;kids && i<kids->count();++i) {
        auto peer=typeinfo_cast<FLAlertLayer*>(kids->objectAtIndex(i));
        if (peer && peer!=alert && peer->isRunning() && peer->isVisible() && peer->getZOrder()>=z &&
            peer->getZOrder()<std::numeric_limits<int>::max()-1) z=peer->getZOrder()+1;
    }
    if (z!=alert->getZOrder()) parent->reorderChild(alert,z);
    return true;
}

class NativePanelOpacity final : public CCNode {
    WeakRef<CCNode> lastBackground;
    GLubyte baseScrim=0,basePanel=0;
    ccColor3B baseScrimColor{},basePanelColor{};
public:
    static constexpr auto id="akiomae.editor-tools/native-backdrop-applied";
    template<class T> static void apply(CCLayerColor* root,T* background) {
        namespace app=picker::appearance;
        auto binding=static_cast<NativePanelOpacity*>(root->getChildByID(id));
        if (!binding) {
            binding=new NativePanelOpacity;
            if (!binding->init()) {delete binding;return;}
            binding->setID(id);binding->baseScrim=root->getOpacity();binding->baseScrimColor=root->getColor();
            root->addChild(binding);binding->release();
        }
        root->setOpacity(app::scale(binding->baseScrim,app::Part::Scrim));
        root->setColor(app::colors()[5]!=app::defaultColors[5]?picker::editor::native(RGB::fromPacked(app::colors()[5])):binding->baseScrimColor);
        if (!background) return;
        if (binding->lastBackground.lock().data()!=background) {
            binding->lastBackground=WeakRef<CCNode>(background);
            binding->basePanel=background->getOpacity();
            binding->basePanelColor=background->getColor();
        }
        background->setOpacity(app::scale(binding->basePanel,app::Part::Native));
        auto tint=RGB::fromPacked(app::colors()[6]);auto base=binding->basePanelColor;
        background->setColor(ccc3(base.r*tint.r/255,base.g*tint.g/255,base.b*tint.b/255));
    }
};

void applyNativeBackdrop(FLAlertLayer* panel) {
    auto level=LevelEditorLayer::get();
    if (!panel || !panel->m_mainLayer || !level || !editorAlive(level->m_editorUI)) return;
    namespace app=picker::appearance;
    auto previous=panel->getChildByID(NativePanelOpacity::id);
    if (!previous && app::get(app::Part::Scrim)==100 && app::get(app::Part::Native)==100 &&
        app::colors()[5]==app::defaultColors[5] && app::colors()[6]==app::defaultColors[6]) return;
    cocos2d::extension::CCScale9Sprite* chosen=nullptr;
    if (previous || app::get(app::Part::Native)!=100 || app::colors()[6]!=app::defaultColors[6]) {
        auto size=CCDirector::get()->getWinSize();
        auto kids=panel->m_mainLayer->getChildren();
        float area=0;
        for (unsigned i=0;kids && i<kids->count();++i) {
            auto bg=typeinfo_cast<cocos2d::extension::CCScale9Sprite*>(kids->objectAtIndex(i));
            if (!bg || !bg->isVisible()) continue;
            auto dims=bg->getScaledContentSize();
            auto w=panel->m_width>30?std::min(size.width*.3f,panel->m_width*.62f):size.width*.26f;
            auto h=panel->m_height>30?std::min(size.height*.22f,panel->m_height*.62f):size.height*.15f;
            if (dims.width>=w && dims.height>=h && dims.width*dims.height>area) {chosen=bg;area=dims.width*dims.height;}
        }
    }
    NativePanelOpacity::apply(panel,chosen);
}

class QuickSingleFrame final : public CCNode {
    EditorUI* m_ui=nullptr;
    CCLabelTTF* m_text=nullptr;
    CCMenu* m_menu=nullptr;
    int m_value=-2,m_max=0;
    using Animated=EnhancedGameObject;
    struct Selected {std::vector<Animated*> objects;int count=0,current=-1;CCRect bounds{};};
    Selected selection() {
        Selected out;
        if (!editorAlive(m_ui) || m_ui->m_editorLayer->m_playbackMode!=PlaybackMode::Not) return out;
        auto array=m_ui->getSelectedObjects();
        if (!array || !array->count() || array->count()>96) return out;
        for (unsigned i=0;i<array->count();++i) {
            auto obj=typeinfo_cast<Animated*>(array->objectAtIndex(i));
            if (!obj || obj->isTrigger() || obj->m_frames<2 || obj->m_frames>10000) continue;
            auto rect=obj->getObjectRect();
            auto maxFrame=int(obj->m_frames)+1;
            if (out.objects.empty()) {out.bounds=rect;out.count=maxFrame;out.current=obj->m_singleFrame;}
            else {
                auto x=std::min(out.bounds.getMinX(),rect.getMinX()), y=std::min(out.bounds.getMinY(),rect.getMinY());
                out.bounds={x,y,std::max(out.bounds.getMaxX(),rect.getMaxX())-x,std::max(out.bounds.getMaxY(),rect.getMaxY())-y};
                out.count=std::min(out.count,maxFrame);
                if (out.current!=obj->m_singleFrame) out.current=-1;
            }
            out.objects.push_back(obj);
        }
        return out;
    }
    void tick(float) {
        if (!Mod::get()->getSettingValue<bool>("quick-single-frame") || picker::appearance::framePanelsHidden() ||
            ChildPopup::isOpen() || PickerPanel::isOpen() || hasNativeEditorPopup(m_ui)) {
            if (isVisible()) {setVisible(false);m_menu->setTouchEnabled(false);}return;
        }
        auto items=selection();
        if (items.objects.empty()) {if (isVisible()) {setVisible(false);m_menu->setTouchEnabled(false);}return;}
        auto canvas=m_ui->m_editorLayer->m_objectLayer;
        auto rect=items.bounds;auto top=m_ui->convertToNodeSpace(canvas->convertToWorldSpace({rect.getMidX(),rect.getMaxY()}));
        auto bottom=m_ui->convertToNodeSpace(canvas->convertToWorldSpace({rect.getMidX(),rect.getMinY()}));
        auto size=CCDirector::get()->getWinSize();float floor=m_ui->m_toolbarHeight+17.f,ceil=size.height-33.f;
        if (top.x<-75.f || top.x>size.width+75.f || top.y<floor-16.f || bottom.y>size.height || ceil<floor) {
            if (isVisible()) {setVisible(false);m_menu->setTouchEnabled(false);}return;
        }
        auto y=top.y+15.f;
        if (y>ceil) y=bottom.y-12.f;
        setPosition({std::clamp(top.x,69.f,std::max(69.f,size.width-69.f)),std::clamp(y,floor,ceil)});
        if (items.current!=m_value || items.count!=m_max) {
            m_value=items.current;m_max=items.count;
            auto val=m_value<0?std::string("--"):m_value==0?std::string("Auto"):fmt::format("{}/{}",m_value,m_max);
            m_text->setString(("Frame " + val).c_str());
        }
        if (!isVisible()) {setVisible(true);m_menu->setTouchEnabled(true);}
    }
    void change(CCObject* sender) {
        if (!isVisible() || hasNativeEditorPopup(m_ui)) return;
        auto items=selection();if (items.objects.empty()) return;
        auto delta=static_cast<CCNode*>(sender)->getTag();
        auto next=delta==0?0:std::clamp(std::max(0,items.current)+delta,0,items.count);
        if (items.current==next) return;
        auto l=m_ui->m_editorLayer;
        m_ui->createUndoObject(UndoCommand::Transform,true);
        for (auto obj:items.objects) {
            obj->m_singleFrame=next;
            obj->m_isDirty=true;
            obj->setupAnimationVariables();
            obj->updateSyncedAnimation(float(l->m_gameState.m_totalTime),next);
        }
        tick(0);
    }
    bool init(EditorUI* ui) {
        if (!CCNode::init()) return false;
        m_ui=ui;setID("akiomae.editor-tools/single-frame");
        auto plate=CCDrawNode::create();addChild(plate);
        skin::round(plate,-68,-9,136,18,5,skin::surface,skin::lavender,.6f);
        m_text=skin::label(this,"",1,0,8.1f,skin::bright);
        m_menu=CCMenu::create();m_menu->setPosition({0,0});addChild(m_menu,2);
        for (auto [x,text,tag]:std::array<std::tuple<float,char const*,int>,3>{{{-57,"<",-1},{57,">",1},{-33,"A",0}}}) {
            auto face=CCNode::create();face->setContentSize({17,15});
            auto draw=CCDrawNode::create();face->addChild(draw);
            skin::round(draw,0,0,17,15,4,skin::button,skin::border,.35f);skin::label(face,text,8.5f,7.5f,9.f,skin::lavender);
            auto item=CCMenuItemSpriteExtra::create(face,this,menu_selector(QuickSingleFrame::change));
            item->m_scaleMultiplier=.94f;item->setTag(tag);item->setPosition({x,0});m_menu->addChild(item);
        }
        setVisible(false);m_menu->setTouchEnabled(false);schedule(schedule_selector(QuickSingleFrame::tick),.10f);return true;
    }
public:
    static void install(EditorUI* ui) {
        auto node=new QuickSingleFrame;if (!node->init(ui)) {delete node;return;}
        ui->addChild(node,873);node->release();
    }
};

class NativeAdjustPreview final : public CCNode {
    struct Item {WeakRef<GameObject> object;ccColor3B color;GLubyte opacity;};
    WeakRef<LevelEditorLayer> m_level;
    WeakRef<CCNode> m_panel;
    std::vector<Item> m_items;
    GLubyte m_scrim=0;
    bool m_color=false,m_panelWasVisible=false,m_active=false;
    int m_target=0;

    void scan(LevelEditorLayer* level) {
        m_items.clear();
        auto list=level->m_objects;
        auto canvas=level->m_objectLayer;
        auto screen=CCDirector::get()->getWinSize();
        for (unsigned i=0;list && canvas && i<list->count() && m_items.size()<420;++i) {
            auto obj=static_cast<GameObject*>(list->objectAtIndex(i));
            if (!obj || obj->isTrigger() || !obj->isVisible() || !obj->getParent()) continue;
            if (m_color) {
                auto sprite=picker::editor::spriteFor(obj,picker::editor::Part::Base);
                if (!sprite || (sprite->m_colorID?sprite->m_colorID:sprite->m_defaultColorID)!=m_target) continue;
            } else if (!picker::studio::member(obj,m_target)) continue;
            auto at=canvas->convertToWorldSpace(obj->getPosition());
            if (at.x < -120 || at.y < -120 || at.x>screen.width+120 || at.y>screen.height+120) continue;
            m_items.push_back({WeakRef<GameObject>(obj),obj->getColor(),obj->getOpacity()});
        }
    }
    bool start(SetupTriggerPopup* popup,LevelEditorLayer* level,bool color,int target) {
        if (!CCNode::init() || !popup->m_mainLayer || !popup->getParent()) return false;
        setID("akiomae.editor-tools/native-adjust-preview");
        m_level=WeakRef<LevelEditorLayer>(level);
        m_target=target;m_color=color;m_scrim=popup->getOpacity();
        auto children=popup->m_mainLayer->getChildren();
        CCNode* panel=nullptr;float largest=0;
        for (unsigned i=0;children && i<children->count();++i) {
            auto child=static_cast<CCNode*>(children->objectAtIndex(i));
            if (!child || !child->isVisible() || child==popup->m_buttonMenu) continue;
            auto dims=child->getContentSize();
            if (dims.width<popup->m_width*.69f || dims.height<popup->m_height*.69f ||
                (!typeinfo_cast<cocos2d::extension::CCScale9Sprite*>(child) && !typeinfo_cast<CCSprite*>(child))) continue;
            if (auto area=dims.width*dims.height;area>largest) {panel=child;largest=area;}
        }
        if (panel) {m_panel=WeakRef<CCNode>(panel);m_panelWasVisible=panel->isVisible();panel->setVisible(false);}
        popup->setOpacity(0);
        if (target>0) scan(level);
        m_active=true;schedule(schedule_selector(NativeAdjustPreview::watch),.033f);return true;
    }
    void watch(float) {
        auto l=m_level.lock();
        if (!picker::platform::held(picker::platform::Key::LeftButton) || !l || !editorAlive(l->m_editorUI)) {
            restore();removeFromParentAndCleanup(true);
        }
    }
    void restore() {
        if (!std::exchange(m_active,false)) return;
        if (auto popup=typeinfo_cast<SetupTriggerPopup*>(getParent())) popup->setOpacity(m_scrim);
        if (auto panel=m_panel.lock()) panel->setVisible(m_panelWasVisible);
        if (auto level=m_level.lock();level && level.data()==LevelEditorLayer::get())
            for (auto const& prior:m_items) if (auto obj=prior.object.lock();obj && obj->getParent()) {
                if (m_color) obj->setColor(prior.color);else obj->setOpacity(prior.opacity);
            }
        m_items.clear();
    }
public:
    static NativeAdjustPreview* existing(SetupTriggerPopup* popup) {
        return popup?static_cast<NativeAdjustPreview*>(popup->getChildByID("akiomae.editor-tools/native-adjust-preview")):nullptr;
    }
    static NativeAdjustPreview* acquire(SetupTriggerPopup* popup,bool color,int target) {
        auto level=LevelEditorLayer::get();
        if (!level || !editorAlive(level->m_editorUI) || level->m_playbackMode!=PlaybackMode::Not ||
            !popup || !popup->isRunning() || !Mod::get()->getSettingValue<bool>("transparent-trigger-drag") ||
            !picker::platform::held(picker::platform::Key::LeftButton)) return nullptr;
        if (auto present=existing(popup)) return present;
        auto next=new NativeAdjustPreview;
        if (!next->start(popup,level,color,target)) {delete next;return nullptr;}
        popup->addChild(next);next->release();return next;
    }
    void pigment(ccColor3B color) {
        for (auto const& p:m_items) if (auto obj=p.object.lock();obj && obj->getParent()) obj->setColor(color);
    }
    void opacity(float value) {
        if (!std::isfinite(value)) return;
        for (auto const& p:m_items) if (auto obj=p.object.lock();obj && obj->getParent())
            obj->setOpacity(GLubyte(std::lround(float(p.opacity)*std::clamp(value,0.f,1.f))));
    }
    void onExit() override {restore();CCNode::onExit();}
};
}

class $modify(EditorToolsNestedAlerts,FLAlertLayer) {
    void show() {
        auto editor=LevelEditorLayer::get();
        if (!editor || !editorAlive(editor->m_editorUI)) {FLAlertLayer::show();return;}
        Ref<FLAlertLayer> keep(this);WeakRef<LevelEditorLayer> level(editor);
        FLAlertLayer::show();
        auto l=level.lock();
        if (!l || l.data()!=LevelEditorLayer::get() || !raiseEditorAlert(this)) return;
        applyNativeBackdrop(this);
        EditorMenuUndo::attach(this,l.data());
    }
};

class $modify(EditorToolsDropdownBackdrop,GJDropDownLayer) {
    void showLayer(bool instant) {
        GJDropDownLayer::showLayer(instant);
        auto level=LevelEditorLayer::get();
        if (!level || !editorAlive(level->m_editorUI) || !m_listLayer) return;
        namespace app=picker::appearance;
        if (getChildByID(NativePanelOpacity::id) || app::get(app::Part::Scrim)!=100 || app::get(app::Part::Native)!=100)
            NativePanelOpacity::apply(this,m_listLayer);
    }
};

class $modify(EditorToolsColorPreview,ColorSelectPopup) {
    void show() {
        Ref<ColorSelectPopup> keep(this);
        ColorSelectPopup::show();
        // This popup overrides show and may not take the common alert path.
        if (isRunning()) EditorMenuUndo::attach(this,LevelEditorLayer::get());
    }
    void colorValueChanged(ccColor3B color) {
        Ref<ColorSelectPopup> keep(this);
        ColorSelectPopup::colorValueChanged(color);
        auto channel=m_colorID>0?m_colorID:m_gameObject && m_gameObject->isColorTrigger()?m_gameObject->getTargetColorIndex():0;
        if (auto preview=NativeAdjustPreview::acquire(this,true,channel)) preview->pigment(m_currentColor);
    }
    void sliderChanged(CCObject* sender) {
        Ref<ColorSelectPopup> keep(this);
        ColorSelectPopup::sliderChanged(sender);
        if (auto preview=NativeAdjustPreview::acquire(this,true,m_colorID)) preview->pigment(m_currentColor);
    }
};

class $modify(EditorToolsAlphaPreview,SetupOpacityPopup) {
    void sliderChanged(CCObject* sender) {
        Ref<SetupOpacityPopup> keep(this);
        SetupOpacityPopup::sliderChanged(sender);
        auto group=m_groupID>0?m_groupID:m_gameObject?m_gameObject->m_targetGroupID:0;
        if (auto preview=NativeAdjustPreview::acquire(this,false,group)) preview->opacity(m_opacity);
    }
};
