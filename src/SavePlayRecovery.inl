namespace {

class SavePlayRecovery final : public CCNode {
    using Clock=std::chrono::steady_clock;
    using Target=picker::saveplay::Target;
    using Phase=picker::saveplay::Phase;
    static constexpr auto id="akiomae.editor-tools/save-play";

    picker::saveplay::Flow flow;
    Clock::time_point started;
    LevelEditorLayer const* source=nullptr;
    CCNode* panel=nullptr;
    CCLabelTTF* detail=nullptr;
    bool failedToBuild=false;

    double seconds() const { return std::chrono::duration<double>(Clock::now()-started).count(); }

    GJGameLoadingLayer* loading() { return typeinfo_cast<GJGameLoadingLayer*>(getParent()); }
    bool atLoadingScene(GJGameLoadingLayer* loader) const {
        auto director=CCDirector::sharedDirector();
        return loader && loader->getParent() && director->getRunningScene()==loader->getParent() &&
            !director->getNextScene();
    }

    bool editorReleased() {
        auto game=GameManager::sharedState();
        if (game->m_levelEditorLayer && game->m_levelEditorLayer==source &&
            game->m_gameLayer==source && game->m_levelEditorLayer->retainCount()==1) {
            // Geode 6 owns one retain for WeakRef's pool. If it is the only
            // owner, asking the pool to check lets the native unload complete.
            WeakRef<LevelEditorLayer>(game->m_levelEditorLayer).lock();
        }
        return !game->m_gameLayer && !game->m_levelEditorLayer && !game->m_playLayer;
    }

    template<class Layer>
    static bool containsLayer(CCScene* scene) {
        if (auto children=scene ? scene->getChildren() : nullptr)
            for (unsigned i=0;i<children->count();++i)
                if (typeinfo_cast<Layer*>(children->objectAtIndex(i))) return true;
        return false;
    }

    bool transition(GJGameLoadingLayer* loader) {
        auto director=CCDirector::sharedDirector();
        Ref<GJGameLevel> level(loader->m_level);
        auto app=AppDelegate::get();
        auto oldScene=app->m_runningScene;
        CCScene* scene=nullptr;
        bool valid=false;
        switch (flow.target) {
            case Target::Play:
                if (level) {
                    detailsLaunch.begin(level.data());
                    scene=PlayLayer::scene(level.data(),false);
                }
                valid=containsLayer<PlayLayer>(scene);
                break;
            case Target::Editor:
                if (level) scene=LevelEditorLayer::scene(level.data(),false);
                valid=containsLayer<LevelEditorLayer>(scene);
                break;
            case Target::Menu:
                scene=MenuLayer::scene(false);
                valid=containsLayer<MenuLayer>(scene);
                break;
        }
        if (valid && atLoadingScene(loader)) {
            auto fade=CCTransitionFade::create(.25f,scene);
            if (fade && director->replaceScene(fade)) {
                if (flow.target==Target::Menu) GameManager::sharedState()->fadeInMenuMusic();
                return true;
            }
        }
        if (flow.target==Target::Play) detailsLaunch.clear();
        if (app->m_runningScene==scene && !director->getNextScene()) app->m_runningScene=oldScene;
        return false;
    }

    void addControl(CCMenu* menu,char const* label,float x,Target target,unsigned accent) {
        auto face=CCNode::create();face->setContentSize({102,28});
        auto ink=CCDrawNode::create();face->addChild(ink);
        skin::round(ink,0,0,102,28,7,skin::button,accent,.8f);
        skin::label(face,label,51,14,10.1f,skin::bright);
        auto item=CCMenuItemSpriteExtra::create(face,this,menu_selector(SavePlayRecovery::choose));
        item->m_scaleMultiplier=.95f;
        item->setTag(static_cast<int>(target));item->setPosition({x,23});
        menu->addChild(item);
    }

    void showControls() {
        if (panel) return;
        panel=CCNode::create();addChild(panel,2);
        auto draw=CCDrawNode::create();panel->addChild(draw);
        skin::round(draw,0,0,340,112,13,skin::surface,skin::border);
        skin::label(panel,"GUARDAR Y JUGAR",170,93,9.f,skin::lavender);
        skin::label(panel,"La carga no ha terminado",170,73,16.f,skin::bright);
        detail=skin::label(panel,"",170,53,9.5f,skin::dim);
        auto menu=CCMenu::create();menu->setPosition({0,0});panel->addChild(menu,3);
        addControl(menu,"Reintentar",60,Target::Play,skin::lavender);
        addControl(menu,"Volver al editor",170,Target::Editor,skin::mint);
        addControl(menu,"Salir al menú",280,Target::Menu,skin::border);
    }

    void choose(CCObject* sender) {
        if (!atLoadingScene(loading())) return;
        auto target=static_cast<Target>(static_cast<CCNode*>(sender)->getTag());
        if (!flow.request(target,seconds())) return;
        failedToBuild=false;
        if (detail) detail->setString(target==Target::Menu?"Volviendo al menú…":"Preparando el intento…");
    }

    void tick(float) {
        auto loader=loading();
        if (!atLoadingScene(loader) || flow.phase==Phase::Leaving || flow.phase==Phase::Building) return;
        const bool released=editorReleased();
        if (flow.poll(seconds(),true,released)) {
            const bool replaced=transition(loader);
            flow.finish(replaced);
            if (replaced) { unschedule(schedule_selector(SavePlayRecovery::tick));return; }
            failedToBuild=true;
            log::warn("Save and Play: failed to open target {} from the level loader",static_cast<int>(flow.target));
        }
        if (!flow.controls) return;
        showControls();
        const auto view=CCDirector::sharedDirector()->getWinSize();
        float scale=std::min({1.15f,(view.width-16.f)/340.f,(view.height-16.f)/112.f});
        panel->setScale(scale);
        panel->setPosition({(view.width-340.f*scale)*.5f,(view.height-112.f*scale)*.5f});
        auto status=failedToBuild?"No se pudo abrir la pantalla elegida. Puedes volver a intentarlo.":
            !released?"Esperando a que el nivel anterior se cierre. Puedes salir al menú.":
            "Elige qué hacer con el nivel que acabas de guardar.";
        if (std::string_view(detail->getString())!=status) detail->setString(status);
    }

public:
    static SavePlayRecovery* from(GJGameLoadingLayer* loader) {
        return loader?typeinfo_cast<SavePlayRecovery*>(loader->getChildByID(id)):nullptr;
    }

    static void attach(GJGameLoadingLayer* loader,LevelEditorLayer* editor) {
        if (!loader || !loader->m_level || loader->m_editor || !editor || from(loader)) return;
        auto node=new SavePlayRecovery;
        if (!node->init()) {delete node;return;}
        node->setID(id);node->source=editor;node->started=Clock::now();
        loader->addChild(node,8);node->release();
        node->schedule(schedule_selector(SavePlayRecovery::tick),.15f);
    }

    void nativeReady() { flow.nativeReady(); }
};

}
