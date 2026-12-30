class EditorToolsDock final : public CCNode {
    using Tool=tools_ui::Tool;
    using Transport=picker::studio::Transport;
    using Recorder=picker::studio::Recorder;
    struct Button { CCMenuItemSpriteExtra* item=nullptr; CCDrawNode* art=nullptr; CCSprite* native=nullptr; };
    enum Icon { Logo=int(tools_ui::names.size()), Lock, Unlock, Pause, Play, Capture, ZoomOut, ZoomIn, PreviewPlay, PreviewStop, Bundle, Unbundle, Detach, Eye, EyeOff };
    EditorUI* m_ui=nullptr;
    CCMenu* m_menu=nullptr;
    Button m_home,m_camera,m_song,m_capture,m_zoomOut,m_zoomIn,m_previewPlay,m_previewStop,m_inspector;
    Button m_bundle,m_unbundle,m_detach,m_frameEye;
    struct StartButton {Button button;WeakRef<StartPosObject> marker;};
    std::vector<StartButton> m_starts;
    std::array<Button,tools_ui::names.size()> m_tools{};
    std::array<CCPoint,tools_ui::names.size()> m_slots{};
    std::array<bool,tools_ui::names.size()> m_pin{};
    int m_columns=0;
    std::vector<CCRect> m_occupied;
    CCPoint m_homePoint{};
    CCSize m_screen{};
    float m_refresh=1.f,m_open=0.f,m_startRefresh=0.f;
    picker::work::Budget m_budget;
    unsigned m_styleRevision=0;
    bool m_canExpand=false,m_lastCamera=false,m_lastSong=false,m_lastPreview=false,m_lastPreviewPaused=false;
    static constexpr float size=24.f, gap=4.f;

    void draw(Button const& b,int icon,unsigned tint,bool active) {
        auto d=b.art;
        glyphs::clear(d);
        auto id=b.item->getID();
        auto style=picker::appearance::dockStyle(id);
        auto stroke=picker::appearance::outlines()[unsigned(picker::appearance::Stroke::Control)];
        auto alpha=style.opacity/100.f;
        auto press=skin::ink(tint);
        bool outlined=style.border!=picker::appearance::DockStyle{}.border || style.borderOpacity!=100;
        glyphs::rounded(d,{size*.5f,size*.5f},size,size,6.f,
            skin::ink(active && style.background==0x211c36?0x423067:style.background,alpha),
            outlined?skin::ink(style.border,style.borderOpacity/100.f*alpha):skin::ink(stroke.color,stroke.opacity/100.f*alpha),
            (!outlined || style.borderOpacity)? .55f:0.f);
        using G=glyphs::Icon;
        static constexpr std::array commands {G::Workspace,G::Lock,G::Unlock,G::Pause,G::Play,G::Record,
            G::ZoomOut,G::ZoomIn,G::Preview,G::Stop,G::Layers,G::PackY,G::Detach,G::Eye,G::EyeOff};
        auto symbol=icon>=Logo?commands[static_cast<std::size_t>(icon-Logo)]:tools_ui::toolGlyphs[static_cast<std::size_t>(icon)];
        glyphs::paint(d,symbol,{size*.5f,size*.5f},15.f,
            skin::ink(style.ink,alpha),style.ink==0xeae3ff?ccc4f(press.r,press.g,press.b,alpha):skin::ink(style.ink,alpha));
    }
    Button control(char const* id,int icon,unsigned tint,SEL_MenuHandler click,int index=0) {
        auto body=CCNode::create();body->setContentSize({size,size});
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
        glyphs::clear(button.art);
        if (!button.native) {
            button.native=CCSprite::createWithSpriteFrame(spriteFrame);
            auto body=button.art->getParent();
            body->addChild(button.native,-1);
            button.native->setPosition({size*.5f,size*.5f});
        } else button.native->setDisplayFrame(spriteFrame);
        auto s=button.native->getContentSize();
        button.native->setScale(size/std::max({1.f,s.width,s.height}));
        namespace a=picker::appearance;
        auto style=a::dockStyle(button.item->getID());
        if (style.ink!=a::DockStyle{}.ink && !badge) {
            button.native->setVisible(false);
            draw(button,backup,tint,false);
            return;
        }
        button.native->setVisible(true);
        auto normal=backup==Bundle?ccc3(135,244,173):backup==Unbundle?ccc3(255,169,127):backup==Detach?ccc3(249,213,119):ccc3(255,255,255);
        button.native->setColor(style.background==a::DockStyle{}.background?normal:picker::editor::native(RGB::fromPacked(style.background)));
        if (style.border!=a::DockStyle{}.border || style.borderOpacity!=100)
            glyphs::rounded(button.art,{size*.5f,size*.5f},size-2,size-2,6.f,ccc4f(0,0,0,0),
                skin::ink(style.border,style.borderOpacity/100.f),style.borderOpacity?.55f:0.f);
        if (badge) {
            button.art->drawDot({20.f,4.5f},3.75f,ccc4f(.15f,.08f,.05f,1.f));
            button.art->drawDot({20.f,4.5f},2.55f,skin::ink(style.ink==a::DockStyle{}.ink?0xffb34f:style.ink));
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
        auto style=picker::appearance::dockStyle(b.item->getID());
        auto opacity=picker::appearance::controlOpacity(b.item->getID());
        if (!style.visible) opacity=0;
        if (!opacity) p.reset();
        b.art->setOpacity(static_cast<GLubyte>(opacity*255/100));
        if (b.native) b.native->setOpacity(static_cast<GLubyte>(opacity*style.opacity*255/10000));
        b.item->setVisible(p.has_value());b.item->setEnabled(p.has_value());
        if (p) { b.item->setPosition(*p);m_occupied.push_back(hit(*p,2)); }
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
        std::optional<CCPoint> bundle,unbundle,detach;
        auto linkAnchor=shown(m_ui->m_linkBtn)?m_ui->m_linkBtn:m_ui->m_enableLinkBtn;
        if (!test && shown(linkAnchor)) {
            auto p=center(linkAnchor);
            bundle=findSlot({p.x+28,p.y},0,25,32);
            if (bundle) m_occupied.push_back(hit(*bundle,2));
            auto q=shown(m_ui->m_unlinkBtn)?center(m_ui->m_unlinkBtn):p;
            unbundle=findSlot({q.x+28,q.y},0,33,36);
            if (unbundle) m_occupied.push_back(hit(*unbundle,2));
            if (m_ui->m_linkControlsDisabled && shown(m_ui->m_enableLinkBtn) && hasGroupedSelection()) {
                auto toggle=center(m_ui->m_enableLinkBtn);
                detach=findSlot({toggle.x+size+gap,toggle.y},0,35,30);
            }
        }
        set(m_bundle,bundle);set(m_unbundle,unbundle);set(m_detach,detach);
        if (preview) {
            auto origin=previewStop.value_or(previewPlay.value_or(CCPoint{45.f,m_screen.height*.63f}));
            inspector=findSlot({origin.x+size+gap,origin.y},0,47,45);
        }
        set(m_inspector,inspector);
        int pinned=0;
        for (std::size_t i=0;i<m_pin.size();++i) {
            m_pin[i]=tools_ui::Hub::shown(i) && picker::appearance::dockStyle(tools_ui::quick[i]).visible &&
                Mod::get()->getSettingValue<bool>(tools_ui::quick[i]);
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
        std::optional<CCPoint> frameEye;
        if (home && m_home.item->isVisible() && Mod::get()->getSettingValue<bool>("quick-single-frame")) {
            auto preferred=*home+CCPoint{0,27};
            frameEye=free(preferred)?std::optional{preferred}:findSlot(preferred,0,18,16);
        }
        set(m_frameEye,frameEye);
        if (home) {
            m_homePoint=*home;
            int n=0;
            if (m_canExpand) for (std::size_t i=0;i<m_slots.size();++i) if (m_pin[i]) {
                auto p=trayAt(*home,++n,m_columns);
                m_slots[i]=p;m_occupied.push_back(hit(p,1));
            }
        }
        if (record && record->active() && !record->physical && showDock && home)
            capture=findSlot({home->x-27,home->y+29},0,35,26);
        set(m_capture,capture);
    }
    void step(float dt) {
        if (!editorAlive(m_ui)) return;
        m_budget.frame(dt,!m_ui->m_isPaused);
        const bool reduced=m_budget.reduce() || picker::platform::memoryPressure();
        if (m_styleRevision!=picker::appearance::dockRevision) {
            m_styleRevision=picker::appearance::dockRevision;
            draw(m_home,Logo,skin::lavender,false);
            draw(m_zoomOut,ZoomOut,skin::mint,false);draw(m_zoomIn,ZoomIn,skin::mint,false);
            draw(m_capture,Capture,0xf8bd90,false);draw(m_inspector,7,tools_ui::hues[7],false);
            draw(m_frameEye,picker::appearance::framePanelsHidden()?EyeOff:Eye,skin::mint,false);
            original(m_previewStop,"GJ_stopEditorBtn_001.png",PreviewStop,0xf8bd90,true);
            original(m_bundle,"gj_linkBtn_001.png",Bundle,0x78e4aa);
            original(m_unbundle,"gj_linkDisableBtn_001.png",Unbundle,0xf9af81);
            original(m_detach,"gj_linkDisableBtn_001.png",Detach,0xf4c274);
            for (auto& start:m_starts) original(start.button,"GJ_playEditorBtn_001.png",PreviewPlay,0xf8bd90,true);
            m_refresh=0.f;
            for (std::size_t i=0;i<m_tools.size();++i)
                if (m_tools[i].item) draw(m_tools[i],int(i),tools_ui::hues[i],false);
        }
        auto transport=Transport::from(m_ui->m_editorLayer);
        if (transport) transport->stepPreview(dt);
        if (transport && transport->locked()) transport->pointer(dt);
        bool preview=transport && transport->previewing();
        bool paused=preview && transport->layer()->m_playbackMode==PlaybackMode::Paused;
        if ((m_refresh-=dt)<=0 || (transport && transport->locked()!=m_lastCamera) ||
            (transport && transport->musicPaused()!=m_lastSong) || preview!=m_lastPreview || paused!=m_lastPreviewPaused) {
            m_refresh=reduced?.55f:.27f;
            reflow();
            m_lastCamera=transport && transport->locked();m_lastSong=transport && transport->musicPaused();
            m_lastPreview=preview;m_lastPreviewPaused=paused;
            draw(m_camera,m_lastCamera?Unlock:Lock,skin::mint,m_lastCamera);
            original(m_song,m_lastSong?"GJ_playMusicBtn_001.png":"GJ_pauseEditorBtn_001.png",m_lastSong?Play:Pause,skin::lavender);
            original(m_previewPlay,preview && !paused?"GJ_pauseEditorBtn_001.png":"GJ_playEditorBtn_001.png",
                preview && !paused?Pause:PreviewPlay,0xf8bd90,true);
        }
        if ((m_startRefresh-=dt)<=0 || !dt) {
            m_startRefresh=reduced?.15f:.05f;
            startButtons(transport);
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
    void startButtons(Transport* transport) {
        std::size_t visible=0;
        auto layer=m_ui->m_editorLayer;
        if (transport && !transport->testing() && !m_ui->m_uiHidden && !m_ui->m_isPaused &&
            layer->m_objectLayer && picker::appearance::controlOpacity("level-preview-play") &&
            picker::appearance::dockStyle("start-pos-preview").visible) {
            // Only selected Start Positions may receive controls. Never scan
            // every Start Pos (or allocate its WeakRef) on each rendered frame.
            auto list=m_ui->m_selectedObjects;
            auto starts=layer->m_startPosObjects;
            if (list && starts && starts->count() && starts->count()<list->count()) list=starts;
            std::array<StartPosObject*,48> markers{};
            std::size_t count=0;
            auto collect=[&](GameObject* obj) {
                if (!obj || obj->m_objectID!=31 || (!obj->m_isSelected && obj!=m_ui->m_selectedObject)) return;
                if (auto p=typeinfo_cast<StartPosObject*>(obj);p && count<markers.size()) markers[count++]=p;
            };
            if (m_ui->m_selectedObject && (!list || !list->containsObject(m_ui->m_selectedObject))) collect(m_ui->m_selectedObject);
            for (unsigned i=0;list && i<list->count() && count<markers.size();++i) collect(static_cast<GameObject*>(list->objectAtIndex(i)));
            for (std::size_t i=0;i<count;++i) {
                auto pos=markers[i];
                if (!pos || !pos->m_startSettings || pos->m_isHide) continue;
                auto p=convertToNodeSpace(layer->m_objectLayer->convertToWorldSpace(pos->getPosition()));
                p=p+CCPoint{43.f,25.f};
                if (p.x<12 || p.x>m_screen.width-12 || p.y<m_ui->m_toolbarHeight+11 || p.y>m_screen.height-11) continue;
                auto occupied=std::ranges::any_of(m_occupied,[&](CCRect const& r){return r.containsPoint(p);});
                if (occupied) continue;
                bool overlaps=false;
                for (std::size_t j=0;j<visible;++j)
                    if (hit(m_starts[j].button.item->getPosition(),-3.f).containsPoint(p)) {overlaps=true;break;}
                if (overlaps) continue;
                if (visible==m_starts.size()) {
                    auto button=control("start-pos-preview",PreviewPlay,0xf8bd90,menu_selector(EditorToolsDock::previewStart),int(visible));
                    original(button,"GJ_playEditorBtn_001.png",PreviewPlay,0xf8bd90,true);
                    button.item->setScale(.63f);
                    button.item->m_baseScale=.63f;
                    m_starts.push_back({button,{}});
                }
                auto& entry=m_starts[visible++];
                if (entry.marker.lock().data()!=pos) entry.marker=WeakRef<StartPosObject>(pos);
                if (entry.button.native) entry.button.native->setOpacity(
                    static_cast<GLubyte>(255*picker::appearance::dockStyle("start-pos-preview").opacity/100));
                entry.button.item->setPosition(p);entry.button.item->setVisible(true);entry.button.item->setEnabled(true);
            }
        }
        for (;visible<m_starts.size();++visible) {
            auto& entry=m_starts[visible];
            entry.marker={};entry.button.item->setVisible(false);entry.button.item->setEnabled(false);
        }
    }
    void previewStart(CCObject* sender) {
        auto i=static_cast<unsigned>(static_cast<CCNode*>(sender)->getTag());
        if (i>=m_starts.size() || !editorAlive(m_ui) || hasNativeEditorPopup(m_ui)) return;
        auto marker=m_starts[i].marker.lock();
        if (marker && (marker->m_isSelected || m_ui->m_selectedObject==marker.data()))
            if (auto transport=Transport::from(m_ui->m_editorLayer);transport && !transport->testing())
            if (!transport->togglePreview(marker.data()))
                Notification::create("No se pudo iniciar desde ese Start Pos.",NotificationIcon::Warning)->show();
    }
    void openHub(CCObject*) {tools_ui::Hub::toggle();}
    void toggleFrames(CCObject*) {
        if (!editorAlive(m_ui) || hasNativeEditorPopup(m_ui)) return;
        namespace a=picker::appearance;
        a::setFramePanelsHidden(!a::framePanelsHidden());
        draw(m_frameEye,a::framePanelsHidden()?EyeOff:Eye,skin::mint,false);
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
    void detachGroups(CCObject*) {
        if (m_ui->m_linkControlsDisabled) picker::studio::detachSelectedGroups(m_ui->m_editorLayer);
    }
    bool hasGroupedSelection() const {
        if (!m_ui || !m_ui->m_editorLayer || !m_ui->m_editorLayer->m_level) return false;
        auto bundles=picker::studio::bundleGroups(m_ui->m_editorLayer);
        auto selected=m_ui?m_ui->getSelectedObjects():nullptr;
        for (unsigned i=0;selected && i<selected->count();++i)
            if (auto object=typeinfo_cast<GameObject*>(selected->objectAtIndex(i));object &&
                (object->m_linkedGroup>0 || std::ranges::any_of(bundles,[&](int id){return picker::studio::member(object,id);}))) return true;
        return false;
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
        dock->m_refresh=0.f;
        dock->setID("akiomae.editor-tools/tools-dock");
        dock->m_menu=CCMenu::create();
        dock->m_menu->setPosition({0,0});
        dock->addChild(dock->m_menu);
        dock->m_home=dock->control("akiomae.editor-tools/open",Logo,skin::lavender,menu_selector(EditorToolsDock::openHub));
        dock->m_frameEye=dock->control(picker::appearance::frameEye,
            picker::appearance::framePanelsHidden()?EyeOff:Eye,skin::mint,menu_selector(EditorToolsDock::toggleFrames));
        dock->m_frameEye.item->setScale(.75f);dock->m_frameEye.item->m_baseScale=.75f;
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
        dock->m_detach=dock->control("detach-selected-groups",Detach,0xf4c274,menu_selector(EditorToolsDock::detachGroups));
        dock->original(dock->m_bundle,"gj_linkBtn_001.png",Bundle,0x78e4aa);
        dock->original(dock->m_unbundle,"gj_linkDisableBtn_001.png",Unbundle,0xf9af81);
        dock->original(dock->m_detach,"gj_linkDisableBtn_001.png",Detach,0xf4c274);
        if (dock->m_bundle.native) dock->m_bundle.native->setColor(ccc3(135,244,173));
        if (dock->m_unbundle.native) dock->m_unbundle.native->setColor(ccc3(255,169,127));
        if (dock->m_detach.native) dock->m_detach.native->setColor(ccc3(249,213,119));
        for (std::size_t i=0;i<dock->m_tools.size();++i)
            if (tools_ui::Hub::shown(i))
                dock->m_tools[i]=dock->control(tools_ui::quick[i],int(i),tools_ui::hues[i],menu_selector(EditorToolsDock::openQuick),int(i));
        dock->m_home.item->setZOrder(3);
        ui->addChild(dock,15);
        dock->step(0.f);
        dock->schedule(schedule_selector(EditorToolsDock::step),0.f);
        dock->release();
    }
};
