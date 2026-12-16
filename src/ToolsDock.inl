class EditorToolsDock final : public CCNode {
    using Tool=tools_ui::Tool;
    using Transport=picker::studio::Transport;
    using Recorder=picker::studio::Recorder;
    struct Button { CCMenuItemSpriteExtra* item=nullptr; CCDrawNode* art=nullptr; CCSprite* native=nullptr; };
    enum Icon { Logo=int(tools_ui::names.size()), Lock, Unlock, Pause, Play, Capture, ZoomOut, ZoomIn, PreviewPlay, PreviewStop, Bundle, Unbundle, FrameEye };
    EditorUI* m_ui=nullptr;
    CCMenu* m_menu=nullptr;
    Button m_home,m_camera,m_song,m_capture,m_zoomOut,m_zoomIn,m_previewPlay,m_previewStop,m_inspector;
    Button m_bundle,m_unbundle,m_framesEye;
    std::array<Button,tools_ui::names.size()> m_tools{};
    std::array<CCPoint,tools_ui::names.size()> m_slots{};
    std::array<bool,tools_ui::names.size()> m_pin{};
    int m_columns=0;
    std::vector<CCRect> m_occupied;
    CCPoint m_homePoint{};
    CCSize m_screen{};
    float m_refresh=1.f,m_open=0.f;
    bool m_canExpand=false,m_lastCamera=false,m_lastSong=false,m_lastPreview=false,m_lastPreviewPaused=false;
    static constexpr float size=24.f, gap=4.f;
    static constexpr float eyeSize=16.f;

    void draw(Button const& b,int icon,unsigned tint,bool active) {
        auto d=b.art;
        d->clear();
        auto press=skin::ink(tint);
        const auto edge=d->getParent()->getContentSize().width;
        glyphs::rounded(d,{edge*.5f,edge*.5f},edge,edge,edge*.25f,
            active?ccc4f(.26f,.19f,.40f,.99f):ccc4f(.13f,.11f,.21f,.98f),
            active?press:ccc4f(.43f,.36f,.59f,.92f),.55f);
        using G=glyphs::Icon;
        static constexpr std::array commands {G::Workspace,G::Lock,G::Unlock,G::Pause,G::Play,G::Record,
            G::ZoomOut,G::ZoomIn,G::Preview,G::Stop,G::Layers,G::PackY,G::Eye};
        auto symbol=icon>=Logo?commands[static_cast<std::size_t>(icon-Logo)]:tools_ui::toolGlyphs[static_cast<std::size_t>(icon)];
        glyphs::paint(d,symbol,{edge*.5f,edge*.5f},edge*.625f,ccc4f(.92f,.89f,1.f,1.f),press);
    }
    Button control(char const* id,int icon,unsigned tint,SEL_MenuHandler click,int index=0,float edge=size) {
        auto body=CCNode::create();body->setContentSize({edge,edge});
        auto art=CCDrawNode::create();body->addChild(art);
        auto item=CCMenuItemSpriteExtra::create(body,this,click);
        item->m_animationEnabled=true;
        item->m_scaleMultiplier=.94f;
        item->setID(id);item->setTag(index);item->setVisible(false);item->setEnabled(false);
        m_menu->addChild(item);
        draw({item,art},icon,tint,false);
        return {item,art};
    }
    void original(Button& button,char const* frame,int backup,unsigned tint,bool badge=false) {
        auto spriteFrame=CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(frame);
        draw(button,backup,tint,false);
        if (!spriteFrame) return;
        button.art->clear();
        if (!button.native) {
            button.native=CCSprite::createWithSpriteFrame(spriteFrame);
            auto body=button.art->getParent();
            body->addChild(button.native,-1);
            button.native->setPosition({size*.5f,size*.5f});
        } else button.native->setDisplayFrame(spriteFrame);
        auto s=button.native->getContentSize();
        button.native->setScale(size/std::max({1.f,s.width,s.height}));
        if (badge) {
            button.art->drawDot({20.f,4.5f},3.75f,ccc4f(.15f,.08f,.05f,1.f));
            button.art->drawDot({20.f,4.5f},2.55f,ccc4f(1.f,.70f,.31f,1.f));
        }
    }
    static bool shown(CCNode* node) {
        if (!node) return false;
        for (;node;node=node->getParent()) if (!node->isVisible()) return false;
        return true;
    }
    CCPoint center(CCNode* node) {
        auto s=node->getContentSize();
        return convertToNodeSpace(node->convertToWorldSpace({s.width/2.f,s.height/2.f}));
    }
    void occupied(CCNode* node,int level) {
        if (node==this || !node->isVisible() || !level) return;
        if (auto item=node;typeinfo_cast<CCMenuItem*>(item) || item==m_ui->m_objectInfoLabel) {
            auto s=item->getContentSize();
            auto a=convertToNodeSpace(item->convertToWorldSpace({0,0}));
            auto b=convertToNodeSpace(item->convertToWorldSpace({s.width,s.height}));
            auto w=std::abs(a.x-b.x),h=std::abs(a.y-b.y);
            if (w>2 && h>2 && w<m_screen.width*.8f && h<m_screen.height*.6f)
                m_occupied.emplace_back(std::min(a.x,b.x)-1,std::min(a.y,b.y)-1,w+2,h+2);
            return;
        }
        auto children=node->getChildren();
        for (unsigned i=0;children && i<children->count();++i) occupied(static_cast<CCNode*>(children->objectAtIndex(i)),level-1);
    }
    static CCRect hit(CCPoint p,float pad=0.f) {
        return {p.x-size/2-pad,p.y-size/2-pad,size+pad*2,size+pad*2};
    }
    bool free(CCPoint p,float edge=size) const {
        const auto half=edge*.5f;
        if (p.x<half+3 || p.x>m_screen.width-half-3 || p.y<half+3 || p.y>m_screen.height-half-3) return false;
        const CCRect r{p.x-half,p.y-half,edge,edge};
        return std::ranges::none_of(m_occupied,[&](auto const& o) {
            return r.getMinX()<o.getMaxX() && r.getMaxX()>o.getMinX() && r.getMinY()<o.getMaxY() && r.getMaxY()>o.getMinY();
        });
    }
    static CCPoint trayAt(CCPoint base,int index,int columns) {
        return {base.x-float(1+(index-1)%columns)*(size+gap),base.y-float((index-1)/columns)*(size+gap)};
    }
    std::optional<CCPoint> frameEyeSlot(CCPoint base) const {
        for (auto y:{23.f,28.f,34.f}) for (auto x:{0.f,-9.f,9.f,-17.f,17.f}) {
            auto candidate=base+CCPoint{x,y};
            if (free(candidate,eyeSize+2.f)) return candidate;
        }
        return std::nullopt;
    }
    std::optional<CCPoint> findSlot(CCPoint expect,int tray,float rangeX,float rangeY,int columns=1,bool withEye=false) const {
        std::optional<CCPoint> out;
        float score=1.e9f;
        for (float y=expect.y-rangeY;y<=expect.y+rangeY;y+=5.f) {
            for (float x=expect.x-rangeX;x<=expect.x+rangeX;x+=5.f) {
                const auto distance=(x-expect.x)*(x-expect.x)+(y-expect.y)*(y-expect.y)*1.2f;
                if (distance>=score) continue;
                CCPoint p{x,y};
                if (!free(p)) continue;
                if (withEye && !frameEyeSlot(p)) continue;
                bool fits=true;
                for (int i=1;i<=tray;++i) if (!free(trayAt(p,i,columns))) {fits=false;break;}
                if (!fits) continue;
                score=distance;out=p;
            }
        }
        return out;
    }
    void set(Button const& b,std::optional<CCPoint> p) {
        b.item->setVisible(p.has_value());b.item->setEnabled(p.has_value());
        if (p) {
            b.item->setPosition(*p);
            auto edge=b.art->getParent()->getContentSize().width;
            auto half=edge*.5f+2.f;
            m_occupied.emplace_back(p->x-half,p->y-half,half*2.f,half*2.f);
        }
    }
    void drawFrameEye() {
        auto visible=Mod::get()->getSettingValue<bool>("quick-single-frame");
        draw(m_framesEye,FrameEye,visible?skin::mint:skin::dim,visible);
        if (!visible) m_framesEye.art->drawSegment({4.f,4.f},{12.f,12.f},.65f,skin::ink(skin::dim));
    }
    void reflow() {
        m_screen=CCDirector::sharedDirector()->getWinSize();
        m_occupied.clear();
        occupied(m_ui,5);
        if (auto info=m_ui->m_objectInfoLabel;shown(info)) {
            auto s=info->getContentSize();
            auto a=convertToNodeSpace(info->convertToWorldSpace({0,0}));
            auto b=convertToNodeSpace(info->convertToWorldSpace({s.width,s.height}));
            m_occupied.emplace_back(std::min(a.x,b.x)-5,std::min(a.y,b.y)-4,
                std::abs(a.x-b.x)+10,std::abs(a.y-b.y)+8);
        }
        auto transport=Transport::from(m_ui->m_editorLayer);
        bool test=transport && transport->testing();
        bool preview=transport && transport->previewing();
        auto record=Recorder::from(m_ui->m_editorLayer);
        std::optional<CCPoint> camera,song,capture,home,inspector;
        if (test) {
            auto btn=shown(m_ui->m_playtestStopBtn)?m_ui->m_playtestStopBtn:m_ui->m_playtestBtn;
            if (btn) {auto p=center(btn);camera=findSlot({p.x+29,p.y},0,55,35);}
        } else if (m_ui->m_isPlayingMusic && m_ui->m_playbackBtn) {
            auto p=center(m_ui->m_playbackBtn);song=findSlot({p.x+28,p.y},0,55,35);
        }
        set(m_camera,camera);set(m_song,song);
        std::optional<CCPoint> zoomOut,zoomIn;
        if (camera && transport && transport->locked()) {
            zoomOut=findSlot({camera->x+size+gap,camera->y},0,35,42);
            if (zoomOut) m_occupied.push_back(hit(*zoomOut,2));
            auto next=zoomOut.value_or(*camera);
            zoomIn=findSlot({next.x+size+gap,next.y},0,35,42);
        }
        set(m_zoomOut,zoomOut);set(m_zoomIn,zoomIn);
        std::optional<CCPoint> previewPlay,previewStop;
        auto playAnchor=shown(m_ui->m_playbackBtn)?m_ui->m_playbackBtn:
            shown(m_ui->m_playtestStopBtn)?m_ui->m_playtestStopBtn:m_ui->m_playtestBtn;
        if ((!test || (preview && !transport->isolated())) && shown(playAnchor)) {
            auto p=center(playAnchor);
            previewPlay=findSlot({p.x+32,p.y},0,59,57);
            if (previewPlay && preview) {
                m_occupied.push_back(hit(*previewPlay,2));
                previewStop=findSlot({previewPlay->x+size+gap,previewPlay->y},0,44,40);
            }
        }
        set(m_previewPlay,previewPlay);set(m_previewStop,previewStop);
        std::optional<CCPoint> bundle,unbundle;
        auto linkAnchor=shown(m_ui->m_linkBtn)?m_ui->m_linkBtn:m_ui->m_enableLinkBtn;
        if (!test && shown(linkAnchor)) {
            auto p=center(linkAnchor);
            bundle=findSlot({p.x+28,p.y},0,25,32);
            if (bundle) m_occupied.push_back(hit(*bundle,2));
            auto q=shown(m_ui->m_unlinkBtn)?center(m_ui->m_unlinkBtn):p;
            unbundle=findSlot({q.x+28,q.y},0,33,36);
        }
        set(m_bundle,bundle);set(m_unbundle,unbundle);
        if (preview) {
            auto origin=previewStop.value_or(previewPlay.value_or(CCPoint{45.f,m_screen.height*.63f}));
            inspector=findSlot({origin.x+size+gap,origin.y},0,47,45);
        }
        set(m_inspector,inspector);
        int pinned=0;
        for (std::size_t i=0;i<m_pin.size();++i) {
            m_pin[i]=tools_ui::Hub::shown(i) && Mod::get()->getSettingValue<bool>(tools_ui::quick[i]);
            if (m_pin[i]) ++pinned;
        }
        m_canExpand=false;
        bool showDock=Mod::get()->getSettingValue<bool>("editor-button") && !test;
        if (showDock) {
            auto anchor=CCPoint{m_screen.width-29,m_screen.height-75};
            if (shown(m_ui->m_editObjectBtn)) {
                auto p=center(m_ui->m_editObjectBtn);anchor=CCPoint{p.x-38,p.y-31};
                if (shown(m_ui->m_deselectBtn)) {
                    auto b=center(m_ui->m_deselectBtn);anchor=CCPoint{std::min(p.x,b.x)-39,b.y};
                    if (shown(m_ui->m_goToLayerBtn)) anchor.x=std::min(anchor.x,center(m_ui->m_goToLayerBtn).x-32);
                }
            }
            if (pinned) {
                for (int columns:{pinned,std::min(5,pinned),std::min(3,pinned)}) {
                    home=findSlot(anchor,pinned,72,66,columns,true);
                    if (home) {m_columns=columns;m_canExpand=true;break;}
                }
            }
            if (!home) home=findSlot(anchor,0,85,55,1,true);
            if (!home) home=findSlot(anchor,0,85,55);
        }
        set(m_home,home);
        if (home) {
            m_homePoint=*home;
            int n=0;
            if (m_canExpand) for (std::size_t i=0;i<m_slots.size();++i) if (m_pin[i]) {
                auto p=trayAt(*home,++n,m_columns);
                m_slots[i]=p;m_occupied.push_back(hit(p,1));
            }
        }
        set(m_framesEye,home?frameEyeSlot(*home):std::nullopt);
        drawFrameEye();
        if (record && record->active() && !record->physical && showDock && home) capture=findSlot({home->x-24.f,home->y+31.f},0,25,22);
        set(m_capture,capture);
    }
    void step(float dt) {
        auto transport=Transport::from(m_ui->m_editorLayer);
        if (transport) transport->stepPreview(dt);
        if (transport && transport->locked()) transport->pointer(dt);
        bool preview=transport && transport->previewing();
        bool paused=preview && transport->layer()->m_playbackMode==PlaybackMode::Paused;
        if ((m_refresh-=dt)<=0 || (transport && transport->locked()!=m_lastCamera) ||
            (transport && transport->musicPaused()!=m_lastSong) || preview!=m_lastPreview || paused!=m_lastPreviewPaused) {
            m_refresh=.27f;
            reflow();
            m_lastCamera=transport && transport->locked();m_lastSong=transport && transport->musicPaused();
            m_lastPreview=preview;m_lastPreviewPaused=paused;
            draw(m_camera,m_lastCamera?Unlock:Lock,skin::mint,m_lastCamera);
            original(m_song,m_lastSong?"GJ_playMusicBtn_001.png":"GJ_pauseEditorBtn_001.png",m_lastSong?Play:Pause,skin::lavender);
            original(m_previewPlay,preview && !paused?"GJ_pauseEditorBtn_001.png":"GJ_playEditorBtn_001.png",
                preview && !paused?Pause:PreviewPlay,0xf8bd90,true);
        }
        auto p=convertToNodeSpace(geode::cocos::getMousePos());
        bool hovering=m_canExpand && m_home.item->isVisible() && hit(m_homePoint,4).containsPoint(p);
        if (!hovering && m_canExpand && m_open>.08f) {
            for (std::size_t i=0;i<m_pin.size();++i) if (m_pin[i] && hit(m_slots[i],4.f).containsPoint(p)) {hovering=true;break;}
        }
        m_open=std::clamp(m_open+(hovering?1.f:-1.f)*std::clamp(dt,0.f,.08f)*6.f,0.f,1.f);
        const auto t=1.f-(1.f-m_open)*(1.f-m_open)*(1.f-m_open);
        for (std::size_t i=0;i<m_tools.size();++i) {
            auto item=m_tools[i].item;
            if (!item) continue;
            bool show=m_pin[i] && m_canExpand && m_open>.01f;
            item->setVisible(show);item->setEnabled(show && t>.92f);
            if (show) {
                item->setScale(.55f+.45f*t);
                item->setPosition({m_homePoint.x+(m_slots[i].x-m_homePoint.x)*t,
                    m_homePoint.y+(m_slots[i].y-m_homePoint.y)*t});
            }
        }
    }
    void openHub(CCObject*) {tools_ui::Hub::toggle();}
    void toggleFrameControls(CCObject*) {
        auto mod=Mod::get();
        mod->setSettingValue<bool>("quick-single-frame",!mod->getSettingValue<bool>("quick-single-frame"));
        drawFrameEye();
    }
    void inspect(CCObject*) {if (!ChildPopup::isOpen()) tools_ui::InspectorPanel::open();}
    void openQuick(CCObject* sender) {tools_ui::open(static_cast<Tool>(static_cast<CCNode*>(sender)->getTag()));}
    void toggleCamera(CCObject*) {
        if (auto t=Transport::from(m_ui->m_editorLayer);t && t->testing()) {
            auto locked=t->toggleCamera();
            Notification::create(locked?"Camara libre: arrastra el lienzo. Zoom con la rueda.":"La camara sigue al jugador.",NotificationIcon::Info)->show();
        }
    }
    void zoom(CCObject* sender) {
        if (auto transport=Transport::from(m_ui->m_editorLayer))
            transport->zoomCenter(static_cast<CCNode*>(sender)->getTag()>0);
    }
    void toggleSong(CCObject*) {
        if (auto t=Transport::from(m_ui->m_editorLayer);t && !t->toggleMusic())
            Notification::create("Inicia la vista previa de la cancion primero.",NotificationIcon::Warning)->show();
    }
    void previewPlay(CCObject*) {
        if (auto transport=Transport::from(m_ui->m_editorLayer);transport) {
            auto was=transport->previewing();
            if (transport->togglePreview() && !was) Notification::create("Vista previa del nivel.",NotificationIcon::Info)->show();
        }
    }
    void previewStop(CCObject*) {
        if (auto transport=Transport::from(m_ui->m_editorLayer)) transport->stopPreview();
    }
    void record(CCObject*) {captureHere(m_ui->m_editorLayer);}
    void groupBundle(CCObject* sender) {
        picker::studio::editGroupBundle(m_ui->m_editorLayer,static_cast<CCNode*>(sender)->getTag()!=0);
    }
public:
    static bool captureHere(LevelEditorLayer* layer) {
        if (auto record=Recorder::from(layer)) {
            auto ok=record->capture();
            auto message=ok && record->frames.size()==1?"Pose inicial guardada. Mueve el objeto y vuelve a capturar.":record->status;
            Notification::create(message,ok?NotificationIcon::Success:NotificationIcon::Warning)->show();
            return true;
        }
        return false;
    }
    static void install(EditorUI* ui) {
        auto dock=new EditorToolsDock;
        if (!dock->init()) {delete dock;return;}
        dock->m_ui=ui;
        dock->setID("akiomae.editor-tools/tools-dock");
        dock->m_menu=CCMenu::create();
        dock->m_menu->setPosition({0,0});
        dock->addChild(dock->m_menu);
        dock->m_home=dock->control("akiomae.editor-tools/open",Logo,skin::lavender,menu_selector(EditorToolsDock::openHub));
        dock->m_framesEye=dock->control("akiomae.editor-tools/single-frame-visibility",FrameEye,skin::mint,
            menu_selector(EditorToolsDock::toggleFrameControls),0,eyeSize);
        dock->m_camera=dock->control("camera-lock",Lock,skin::mint,menu_selector(EditorToolsDock::toggleCamera));
        dock->m_zoomOut=dock->control("camera-zoom-out",ZoomOut,skin::mint,menu_selector(EditorToolsDock::zoom),-1);
        dock->m_zoomIn=dock->control("camera-zoom-in",ZoomIn,skin::mint,menu_selector(EditorToolsDock::zoom),1);
        dock->m_song=dock->control("music-pause",Pause,skin::lavender,menu_selector(EditorToolsDock::toggleSong));
        dock->m_previewPlay=dock->control("level-preview-play",PreviewPlay,0xf8bd90,menu_selector(EditorToolsDock::previewPlay));
        dock->m_previewStop=dock->control("level-preview-stop",PreviewStop,0xf8bd90,menu_selector(EditorToolsDock::previewStop));
        dock->original(dock->m_previewStop,"GJ_stopEditorBtn_001.png",PreviewStop,0xf8bd90,true);
        dock->m_inspector=dock->control("trigger-inspector",7,tools_ui::hues[7],menu_selector(EditorToolsDock::inspect));
        dock->m_capture=dock->control("capture-pose",Capture,0xf8bd90,menu_selector(EditorToolsDock::record));
        dock->m_bundle=dock->control("group-bundle",Bundle,0x78e4aa,menu_selector(EditorToolsDock::groupBundle));
        dock->m_unbundle=dock->control("ungroup-bundle",Unbundle,0xf9af81,menu_selector(EditorToolsDock::groupBundle),1);
        dock->original(dock->m_bundle,"gj_linkBtn_001.png",Bundle,0x78e4aa);
        dock->original(dock->m_unbundle,"gj_linkDisableBtn_001.png",Unbundle,0xf9af81);
        if (dock->m_bundle.native) dock->m_bundle.native->setColor(ccc3(135,244,173));
        if (dock->m_unbundle.native) dock->m_unbundle.native->setColor(ccc3(255,169,127));
        for (std::size_t i=0;i<dock->m_tools.size();++i)
            if (tools_ui::Hub::shown(i))
                dock->m_tools[i]=dock->control(tools_ui::quick[i],int(i),tools_ui::hues[i],menu_selector(EditorToolsDock::openQuick),int(i));
        dock->m_home.item->setZOrder(3);
        dock->m_framesEye.item->setZOrder(4);
        ui->addChild(dock,15);
        dock->step(0.f);
        dock->schedule(schedule_selector(EditorToolsDock::step),0.f);
        dock->release();
    }
};
