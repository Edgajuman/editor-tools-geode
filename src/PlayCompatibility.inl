namespace {
template<class Layer> Layer* sceneLayer(CCScene* scene) {
    if (auto children=scene?scene->getChildren():nullptr)
        for (unsigned i=0;i<children->count();++i)
            if (auto layer=typeinfo_cast<Layer*>(children->objectAtIndex(i))) return layer;
    return nullptr;
}

bool inCurrentScene(CCNode* node) {
    auto director=CCDirector::get();
    if (!node || director->getNextScene()) return false;
    for (;node;node=node->getParent()) if (node==director->getRunningScene()) return true;
    return false;
}

// Tinker's modifier-icon setup schedules an editor action while the same
// object parser runs in PlayLayer, where there is no editor. Keep vanilla
// setup and the rest of Tinker enabled; restore the editor hook after init.
class TinkerPlayScope {
    std::vector<Hook*> suspended;
public:
    TinkerPlayScope() {
        if (LevelEditorLayer::get()) return;
        auto mod=Loader::get()->getLoadedMod("alphalaneous.tinker");
        if (!mod) return;
        for (auto hook:mod->getHooks())
            if (hook->getDisplayName()=="EffectGameObject::customSetup" && hook->isEnabled()) {
                if (hook->disable().isOk()) suspended.push_back(hook);
            }
    }
    ~TinkerPlayScope() {
        for (auto hook:suspended) if (hook->enable().isErr())
            log::warn("Could not restore Tinker's editor modifier icons.");
    }
    TinkerPlayScope(TinkerPlayScope const&)=delete;
    TinkerPlayScope& operator=(TinkerPlayScope const&)=delete;
};

struct DetailsLaunch {
    using Clock=std::chrono::steady_clock;
    GJGameLevel const* level=nullptr; // identity only; never dereferenced
    Clock::time_point start{};
    bool active=false;
    void begin(GJGameLevel* current) {level=current;start=Clock::now();active=true;}
    bool recent(GJGameLevel const* current) const {
        return active && current && level==current && Clock::now()-start<std::chrono::seconds(30);
    }
    void clear() {level=nullptr;active=false;}
};
DetailsLaunch detailsLaunch;
}

class $modify(EditorToolsSongLabel,SongSelectNode) {
    struct Fields { WeakRef<CCLabelBMFont> label; CCLabelBMFont* original=nullptr; };
    bool init(int id,bool customSong,LevelSettingsObject* settings,SongSelectType type,CCPoint position,
        CCNode* parent,CCMenu* menu,bool noLabel) {
        if (!SongSelectNode::init(id,customSong,settings,type,position,parent,menu,noLabel)) return false;
        m_fields->original=m_audioLabel;
        if (m_audioLabel) m_fields->label=WeakRef<CCLabelBMFont>(m_audioLabel);
        return true;
    }
    void updateAudioLabel() {
        if (!m_audioLabel) return;
        if (m_audioLabel!=m_fields->original) {SongSelectNode::updateAudioLabel();return;}
        auto label=m_fields->label.lock();
        if (!label || !label->getParent()) return;
        SongSelectNode::updateAudioLabel();
    }
};

class $modify(EditorToolsSongPickerLifetime,CustomSongLayer) {
    struct Fields {
        WeakRef<SongSelectNode> owner;
        WeakRef<LevelSettingsLayer> settings;
        CustomSongLayerDelegate* observed=nullptr;
        CustomSongDelegate* selectionDelegate=nullptr;
        CustomSongLayerDelegate* settingsDelegate=nullptr;
        bool closing=false;
    };
    bool init(CustomSongDelegate* delegate) {
        if (!CustomSongLayer::init(delegate)) return false;
        if (auto node=typeinfo_cast<SongSelectNode*>(delegate)) {
            m_fields->owner=WeakRef<SongSelectNode>(node);
            m_fields->observed=static_cast<CustomSongLayerDelegate*>(node);
            m_fields->selectionDelegate=delegate;
        }
        return true;
    }
    void show() {
        if (auto owner=m_fields->owner.lock();owner && owner->isRunning() && owner->getParent()) {
            auto editor=LevelEditorLayer::get();
            if (editor && editorAlive(editor->m_editorUI)) {
                for (auto parent=owner->getParent();parent;parent=parent->getParent()) {
                    auto settings=typeinfo_cast<LevelSettingsLayer*>(parent);
                    if (!settings) continue;
                    m_fields->settings=WeakRef<LevelSettingsLayer>(settings);
                    m_fields->settingsDelegate=static_cast<CustomSongLayerDelegate*>(settings);
                    break;
                }
                // Mount above the settings sheet, without replacing its native song delegates.
                m_scene=CCDirector::get()->getRunningScene();
            }
        }
        CustomSongLayer::show();
        raiseEditorAlert(this);
    }
    void onClose(CCObject* sender) {
        if (m_fields->closing || !getParent()) return;
        m_fields->closing=true;
        auto node=m_fields->owner.lock();
        if (!node || !node->isRunning() || !node->getParent()) {
            if (m_delegate && m_delegate==m_fields->observed) m_delegate=nullptr;
            if (m_songDelegate && m_songDelegate==m_fields->selectionDelegate) m_songDelegate=nullptr;
        }
        auto settings=m_fields->settings.lock();
        if (m_delegate && m_delegate==m_fields->settingsDelegate &&
            (!settings || !settings->isRunning() || !settings->getParent())) m_delegate=nullptr;
        CustomSongLayer::onClose(sender);
    }
};

class $modify(EditorToolsLevelPlay,EditLevelLayer) {
    struct Fields { unsigned step=0; };

    bool init(GJGameLevel* level) {
        if (!EditLevelLayer::init(level)) return false;
        if (detailsLaunch.recent(level))
            scheduleOnce(schedule_selector(EditorToolsLevelPlay::bounced),.8f);
        return true;
    }

    void bounced(float) {
        if (detailsLaunch.recent(m_level) && inCurrentScene(this)) showRecovery();
    }
    void onPlay(CCObject* sender) {
        if (m_exiting || !inCurrentScene(this)) return;
        EditLevelLayer::onPlay(sender);
        if (m_exiting && m_fields->step==0) scheduleOnce(schedule_selector(EditorToolsLevelPlay::missingFirstStep),4.f);
    }
    void missingFirstStep(float) {
        if (m_exiting && m_fields->step==0 && inCurrentScene(this)) playStep2();
    }
    void playStep2() {
        if (!m_level || !isRunning() || !m_exiting || m_fields->step!=0) return;
        m_fields->step=1;
        unschedule(schedule_selector(EditorToolsLevelPlay::missingFirstStep));
        EditLevelLayer::playStep2();
        scheduleOnce(schedule_selector(EditorToolsLevelPlay::missingStep),4.f);
    }
    void missingStep(float) {
        if (m_fields->step==1 && inCurrentScene(this)) playStep3();
    }
    void playStep3() {
        if (!m_level || !m_exiting || m_fields->step==2 || !inCurrentScene(this)) return;
        m_fields->step=2;
        unschedule(schedule_selector(EditorToolsLevelPlay::missingStep));
        detailsLaunch.begin(m_level);
        auto director=CCDirector::get();
        auto app=AppDelegate::get();
        auto previous=app->m_runningScene;
        GameManager::sharedState()->m_sceneEnum=3; // native destination is the local level's details
        auto scene=PlayLayer::scene(m_level,false);
        if (auto player=sceneLayer<PlayLayer>(scene);player && inCurrentScene(this)) {
            if (m_loadPlatformerSave) {
                player->loadPersistentCheckpoint(m_level->m_platformerSave);
                m_loadPlatformerSave=false;
            }
            if (auto fade=CCTransitionFade::create(.5f,scene);fade && director->replaceScene(fade)) {
                scheduleOnce(schedule_selector(EditorToolsLevelPlay::bounced),1.25f);
                return;
            }
        }
        if (app->m_runningScene==scene && !director->getNextScene()) app->m_runningScene=previous;
        if (inCurrentScene(this)) showRecovery();
    }
    void showRecovery() {
        detailsLaunch.clear();
        m_fields->step=0;m_exiting=false;setKeypadEnabled(true);
        if (getChildByID("akiomae.editor-tools/level-recovery")) return;
        auto panel=CCNode::create();panel->setID("akiomae.editor-tools/level-recovery");
        auto win=CCDirector::get()->getWinSize();
        auto scale=std::min({1.f,(win.width-18.f)/340.f,(win.height-16.f)/265.f});
        panel->setScale(scale);
        panel->setPosition({(win.width-340.f*scale)*.5f,win.height*.278f-31.f*scale});
        addChild(panel,500);
        auto plate=CCDrawNode::create();panel->addChild(plate);
        skin::round(plate,0,0,340,66,10,skin::surface,skin::lavender);
        skin::label(panel,"No se abrió el nivel. El nivel guardado sigue disponible.",170,48,10.f,skin::bright);
        auto menu=CCMenu::create();menu->setPosition({0,0});panel->addChild(menu);
        auto button=[&](char const* text,float x,SEL_MenuHandler callback) {
            auto face=CCNode::create();face->setContentSize({102,25});
            auto draw=CCDrawNode::create();face->addChild(draw);
            skin::round(draw,0,0,102,25,6,skin::button,skin::border);
            skin::label(face,text,51,12.5f,9.5f,skin::bright);
            auto item=CCMenuItemSpriteExtra::create(face,this,callback);
            item->setPosition({x,18.f});item->m_scaleMultiplier=.94f;menu->addChild(item);
        };
        button("Reintentar",60,menu_selector(EditorToolsLevelPlay::retryFromDetails));
        button("Volver al editor",170,menu_selector(EditorToolsLevelPlay::editFromDetails));
        button("Salir al menú",280,menu_selector(EditorToolsLevelPlay::menuFromDetails));
    }
    void retryFromDetails(CCObject* sender) {
        if (m_exiting || !inCurrentScene(this)) return;
        if (GameManager::sharedState()->m_gameLayer) {
            Notification::create("La sesión anterior todavía se está cerrando.",NotificationIcon::Warning)->show();
            return;
        }
        if (auto panel=getChildByID("akiomae.editor-tools/level-recovery")) panel->removeFromParentAndCleanup(true);
        onPlay(sender);
    }
    void editFromDetails(CCObject* sender) {
        if (!m_exiting && inCurrentScene(this) && !GameManager::sharedState()->m_gameLayer)
            EditLevelLayer::onEdit(sender);
    }
    void menuFromDetails(CCObject*) {
        if (m_exiting || !inCurrentScene(this)) return;
        if (auto scene=MenuLayer::scene(false);scene && CCDirector::get()->replaceScene(CCTransitionFade::create(.25f,scene)))
            GameManager::sharedState()->fadeInMenuMusic();
    }
};
