class EditorToolsDock final : public CCNode {
    using Tool=tools_ui::Tool;
    using Transport=picker::studio::Transport;
    using Recorder=picker::studio::Recorder;
    struct Button { CCMenuItemSpriteExtra* item=nullptr; CCDrawNode* art=nullptr; CCSprite* native=nullptr; };
    enum Icon { Logo=20, Lock, Unlock, Pause, Play, Capture, ZoomOut, ZoomIn, PreviewPlay, PreviewStop };
    EditorUI* m_ui=nullptr;
    CCMenu* m_menu=nullptr;
    Button m_home,m_camera,m_song,m_capture,m_zoomOut,m_zoomIn,m_previewPlay,m_previewStop,m_inspector;
    std::array<Button,tools_ui::names.size()> m_tools{};
    std::array<CCPoint,tools_ui::names.size()> m_slots{};
    std::array<bool,tools_ui::names.size()> m_pin{};
    int m_columns=0;
    std::vector<CCRect> m_occupied;
    CCPoint m_homePoint{};
    CCSize m_screen{};
    float m_refresh=1.f,m_open=0.f;
    bool m_canExpand=false,m_lastCamera=false,m_lastSong=false,m_lastPreview=false,m_lastPreviewPaused=false,m_lastSpacing=false;
    static constexpr float size=24.f, gap=4.f;

    void draw(Button const& b,int icon,unsigned tint,bool active) {
        auto d=b.art;
        d->clear();
        skin::round(d,0,0,size,size,6,active?0x4B3369:skin::panel,active?tint:skin::border,.65f);
        auto ink=skin::ink(tint);
        auto line=[&](float x,float y,float u,float v,float weight=.76f) {d->drawSegment({x,y},{u,v},weight,ink);};
        auto square=[&](float x,float y,float w,float h) {line(x,y,x+w,y);line(x+w,y,x+w,y+h);line(x+w,y+h,x,y+h);line(x,y+h,x,y);};
        switch (icon) {
            case Logo: for (float x:{7.5f,14.f}) for (float y:{7.5f,14.f}) square(x,y,3,3);break;
            case 0: skin::eyedropper(d,12,11.6f,.79f,tint);break;
            case 1: square(6.5f,6.5f,11,11);line(9,15,15,9);line(12,9,15,9);line(15,9,15,12);break;
            case 2: line(6.5f,8,17.5f,16);d->drawDot({6.5f,8},2.f,ink);d->drawDot({17.5f,16},2.f,ink);break;
            case 3: line(6.5f,6.5f,17.5f,6.5f);line(7,7.5f,13,15);d->drawDot({14.5f,15.5f},2.4f,ink);break;
            case 4: square(6,7,12,10);line(7.5f,9,11,13);line(11,13,16,8);break;
            case 5: d->drawDot({7,7},1.5f,ink);d->drawDot({12,16},1.5f,ink);d->drawDot({17,9},1.5f,ink);
                line(7,7,12,16);line(12,16,17,9);break;
            case 6: line(6,9,6,13);line(10,7,10,17);line(14,9,14,15);line(18,11,18,13);break;
            case 7: line(6,7,13,7);line(6,11,11,11);line(6,15,11,15);d->drawDot({16,14},2.8f,ink);line(16.8f,12,19,9);break;
            case 8: square(7,8,10,10);line(7,14,17,14);line(7,10,17,10);break;
            case 9: line(6,8,10,15);line(10,15,14,16);line(14,16,19,9);
                d->drawDot({6,8},1.5f,ink);d->drawDot({19,9},1.5f,ink);break;
            case 10: for (float y:{7.f,12.f,17.f}) line(6,y,18,y,.8f);line(9,6,9,18,.8f);line(15,6,15,18,.8f);break;
            case 11: square(6,7,12,10);d->drawDot({12,12},2.1f,ink);line(12,14,12,18);break;
            case 12: line(6,7,18,7);line(6,12,18,12);line(6,17,18,17);d->drawDot({9,7},1.6f,ink);d->drawDot({15,12},1.6f,ink);break;
            case 13: square(6,6,12,12);line(8,10,11,13);line(11,13,16,8);d->drawDot({18,17},1.8f,ink);break;
            case 14: square(6,6,12,12);line(12,2,12,22,.7f);line(2,12,22,12,.7f);break;
            case 15: square(5,6,13,10);line(5,10,18,10);line(5,17,10,17);line(13,17,18,17);break;
            case Lock: case Unlock:
                square(7.5f,6.5f,9,7);line(9.5f,13.5f,9.5f,17);line(9.5f,17,14.5f,17);
                if (icon==Lock) line(14.5f,17,14.5f,13.5f);
                else line(14.5f,17,14.5f,15.7f);
                d->drawDot({12,10},.9f,ink);break;
            case Pause: line(9,8,9,16,1.3f);line(15,8,15,16,1.3f);break;
            case Play: {CCPoint shape[]={{9,7},{17,12},{9,17}};d->drawPolygon(shape,3,ink,0,ink);break;}
            case Capture: d->drawDot({12,12},4,ink);line(5,12,7,12);line(17,12,19,12);break;
            case ZoomIn: line(12,7,12,17,1.f); [[fallthrough]];
            case ZoomOut: line(7,12,17,12,1.f);break;
            case PreviewPlay: line(7,6,7,18);line(11,8,17,12);line(17,12,11,16);line(11,16,11,8);break;
            case PreviewStop: {CCPoint shape[]={{8,8},{16,8},{16,16},{8,16}};d->drawPolygon(shape,4,ink,0,ink);break;}
        }
    }
    Button control(char const* id,int icon,unsigned tint,SEL_MenuHandler click,int index=0) {
        auto body=CCNode::create();body->setContentSize({size,size});
        auto art=CCDrawNode::create();body->addChild(art);
        auto item=CCMenuItemSpriteExtra::create(body,this,click);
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
        if (auto item=typeinfo_cast<CCMenuItem*>(node)) {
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
    bool free(CCPoint p) const {
        if (p.x<15 || p.x>m_screen.width-15 || p.y<15 || p.y>m_screen.height-15) return false;
        const auto r=hit(p);
        return std::ranges::none_of(m_occupied,[&](auto const& o) {
            return r.getMinX()<o.getMaxX() && r.getMaxX()>o.getMinX() && r.getMinY()<o.getMaxY() && r.getMaxY()>o.getMinY();
        });
    }
    static CCPoint trayAt(CCPoint base,int index,int columns) {
        return {base.x-float(1+(index-1)%columns)*(size+gap),base.y-float((index-1)/columns)*(size+gap)};
    }
    std::optional<CCPoint> findSlot(CCPoint expect,int tray,float rangeX,float rangeY,int columns=1) const {
        std::optional<CCPoint> out;
        float score=1.e9f;
        for (float y=expect.y-rangeY;y<=expect.y+rangeY;y+=5.f) {
            for (float x=expect.x-rangeX;x<=expect.x+rangeX;x+=5.f) {
                CCPoint p{x,y};
                if (!free(p)) continue;
                bool fits=true;
                for (int i=1;i<=tray;++i) if (!free(trayAt(p,i,columns))) {fits=false;break;}
                if (!fits) continue;
                float d=(x-expect.x)*(x-expect.x)+(y-expect.y)*(y-expect.y)*1.2f;
                if (d<score) {score=d;out=p;}
            }
        }
        return out;
    }
    void set(Button const& b,std::optional<CCPoint> p) {
        b.item->setVisible(p.has_value());b.item->setEnabled(p.has_value());
        if (p) { b.item->setPosition(*p);m_occupied.push_back(hit(*p,2)); }
    }
    void reflow() {
        m_screen=CCDirector::sharedDirector()->getWinSize();
        m_occupied.clear();
        occupied(m_ui,5);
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
        if (preview) {
            auto origin=previewStop.value_or(previewPlay.value_or(CCPoint{45.f,m_screen.height*.63f}));
            inspector=findSlot({origin.x+size+gap,origin.y},0,47,45);
        }
        set(m_inspector,inspector);
        int pinned=0;
        for (std::size_t i=0;i<m_pin.size();++i) {
            m_pin[i]=Mod::get()->getSettingValue<bool>(tools_ui::quick[i]);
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
                    home=findSlot(anchor,pinned,72,66,columns);
                    if (home) {m_columns=columns;m_canExpand=true;break;}
                }
            }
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
        if (record && record->active() && !record->physical && showDock && home) capture=findSlot({home->x,home->y+31},0,21,22);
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
        if (auto spacing=picker::studio::SpacingOverlay::from(m_ui->m_editorLayer);spacing && spacing->active()!=m_lastSpacing) {
            m_lastSpacing=spacing->active();
            draw(m_tools[12],12,skin::mint,m_lastSpacing);
        }
        for (std::size_t i=0;i<m_tools.size();++i) {
            auto item=m_tools[i].item;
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
        dock->setID("akiomae.color-picker/tools-dock");
        dock->m_menu=CCMenu::create();
        dock->m_menu->setPosition({0,0});
        dock->addChild(dock->m_menu);
        dock->m_home=dock->control("akiomae.color-picker/open",Logo,skin::lavender,menu_selector(EditorToolsDock::openHub));
        dock->m_camera=dock->control("camera-lock",Lock,skin::mint,menu_selector(EditorToolsDock::toggleCamera));
        dock->m_zoomOut=dock->control("camera-zoom-out",ZoomOut,skin::mint,menu_selector(EditorToolsDock::zoom),-1);
        dock->m_zoomIn=dock->control("camera-zoom-in",ZoomIn,skin::mint,menu_selector(EditorToolsDock::zoom),1);
        dock->m_song=dock->control("music-pause",Pause,skin::lavender,menu_selector(EditorToolsDock::toggleSong));
        dock->m_previewPlay=dock->control("level-preview-play",PreviewPlay,0xf8bd90,menu_selector(EditorToolsDock::previewPlay));
        dock->m_previewStop=dock->control("level-preview-stop",PreviewStop,0xf8bd90,menu_selector(EditorToolsDock::previewStop));
        dock->original(dock->m_previewStop,"GJ_stopEditorBtn_001.png",PreviewStop,0xf8bd90,true);
        dock->m_inspector=dock->control("trigger-inspector",7,tools_ui::hues[7],menu_selector(EditorToolsDock::inspect));
        dock->m_capture=dock->control("capture-pose",Capture,0xf8bd90,menu_selector(EditorToolsDock::record));
        for (std::size_t i=0;i<dock->m_tools.size();++i)
            dock->m_tools[i]=dock->control(tools_ui::quick[i],int(i),tools_ui::hues[i],menu_selector(EditorToolsDock::openQuick),int(i));
        dock->m_home.item->setZOrder(3);
        ui->addChild(dock,15);
        dock->step(0.f);
        dock->schedule(schedule_selector(EditorToolsDock::step),0.f);
        dock->release();
    }
};
