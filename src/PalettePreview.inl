namespace tools_ui {
class PalettePreview final : public WorkspacePopup {
    using Record=picker::editor::ObjectRecord;
    struct Pose {CCPoint position; float angle=0,opacity=1; ccColor3B tint=ccc3(255,255,255);};
    struct Piece {
        CCNode* node=nullptr;
        CCSprite* sprite=nullptr;
        Pose original,live;
    };
    struct Trigger {
        int id=0,target=0,center=0;
        bool spawned=false,touch=false;
        double x=0,delay=0,duration=0;
        float a=0,b=0,c=0;
        std::vector<int> groups;
    };
    struct Event {
        Trigger const* trigger=nullptr;
        double time=0;
        std::vector<unsigned> const* targets=nullptr;
    };
    static constexpr float left=23,bottom=88,width=464,height=172;
    static constexpr std::size_t maxRecords=4096,maxActions=320,maxTargetOps=70000;
    std::vector<Piece> pieces;
    std::vector<Trigger> triggers;
    std::vector<Event> events;
    std::map<int,std::vector<unsigned>> groups,channels;
    CCNode* scene=nullptr;
    CCLabelTTF *readout=nullptr,*status=nullptr;
    Slider* seek=nullptr;
    Chip playChip;
    CCPoint middle{},pan{},panSeed{};
    float fit=1,zoom=1;
    double cursor=0,length=.5;
    bool playing=false,truncated=false;
    unsigned unhandled=0;

    static double key(Record const& r,int id,double fallback=0) {return r.number(id).value_or(fallback);}
    static int integer(Record const& r,int id,int fallback=0) {
        return int(std::clamp(key(r,id,fallback),-100000.,100000.));
    }
    static std::vector<int> groupIds(std::string_view fields) {
        std::vector<int> out;
        while (!fields.empty() && out.size()<64) {
            auto dot=fields.find('.');
            auto part=fields.substr(0,dot);int group=0;
            auto n=std::from_chars(part.data(),part.data()+part.size(),group);
            if (n.ec==std::errc{} && n.ptr==part.data()+part.size() && group>0 && group<=9999 &&
                std::find(out.begin(),out.end(),group)==out.end()) out.push_back(group);
            if (dot==fields.npos) break;
            fields.remove_prefix(dot+1);
        }
        return out;
    }
    static unsigned char byte(float f) {return static_cast<unsigned char>(std::clamp(std::lround(f),0l,255l));}
    static ccColor3B paletteColor(LevelEditorLayer* l,int id) {
        auto fx=l?l->m_effectManager:nullptr;
        if (fx && id>0 && std::size_t(id)<fx->m_colorActionSpriteVector.size())
            if (auto sprite=fx->m_colorActionSpriteVector[id]) return sprite->m_color;
        return ccc3(255,255,255);
    }
    static bool triggerId(int id) {
        switch(id) {
        case 29:case 30:case 104:case 105:case 221:case 717:case 718:case 743:
        case 899:case 901:case 1006:case 1007:case 1049:case 1268:case 1346:case 2067:return true;
        default:return false;
        }
    }
    static bool legacyColor(int id) {
        switch(id) {case 29:case 30:case 104:case 105:case 221:case 717:case 718:case 743:return true;default:return false;}
    }
    static bool supported(int id) {return triggerId(id) && !legacyColor(id) && id!=2067;}
    static int targetColor(Record const& r) {return integer(r,23);}
    void readTrigger(Record const& r,int id) {
        if (!supported(id) || triggers.size()>=maxActions) {++unhandled;return;}
        Trigger t;
        t.id=id;t.target=id==899?targetColor(r):integer(r,51);
        t.center=integer(r,71);
        t.x=std::clamp(key(r,2),-1999900.,1999900.);
        t.delay=std::clamp(key(r,63),0.,90.);
        t.duration=std::clamp(key(r,10),0.,60.);
        t.spawned=integer(r,62)!=0;t.touch=integer(r,11)!=0;
        t.groups=groupIds(r.value(57));
        switch(id) {
        case 899:case 1006:
            if (integer(r,50) || integer(r,48) || integer(r,49) || integer(r,60)) {++unhandled;return;}
            t.a=float(key(r,7,255));t.b=float(key(r,8,255));t.c=float(key(r,9,255));
            if (id==1006) {
                t.delay=std::clamp(key(r,45),0.,60.);
                t.duration=std::clamp(t.delay+key(r,46)+key(r,47),0.,60.);
            }
            break;
        case 901:t.a=float(std::clamp(key(r,28),-30000.,30000.));t.b=float(std::clamp(key(r,29),-30000.,30000.));break;
        case 1346:t.a=float(std::clamp(key(r,68)+360.*key(r,69),-36000.,36000.));break;
        case 1007:t.a=float(std::clamp(key(r,35,1),0.,1.));break;
        case 1049:t.a=integer(r,56)!=0?1.f:0.f;t.duration=0;break;
        }
        if (t.target<=0 || t.touch) {++unhandled;return;}
        triggers.push_back(std::move(t));
    }
    void readPiece(LevelEditorLayer* editor,Record const& r,int id) {
        auto box=ObjectToolbox::sharedState();
        auto name=box?box->intKeyToFrame(id):nullptr;
        auto frame=name && *name?CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name):nullptr;
        if (!frame) {++unhandled;return;}
        auto node=CCSprite::createWithSpriteFrame(frame);
        if (!node) {++unhandled;return;}
        auto slot=unsigned(pieces.size());
        Pose p;
        p.position=CCPoint{float(std::clamp(key(r,2),-1999900.,1999900.)),float(std::clamp(key(r,3),-1999900.,1999900.))};
        p.angle=float(std::fmod(key(r,6),360.));
        auto base=key(r,32,1);
        node->setScaleX(float(std::clamp(key(r,128,base),.01,120.)));
        node->setScaleY(float(std::clamp(key(r,129,base),.01,120.)));
        node->setFlipX(integer(r,4)!=0);node->setFlipY(integer(r,5)!=0);
        auto channel=integer(r,21);
        if (channel<=0) channel=integer(r,22);
        if (channel>0) channels[channel].push_back(slot);
        p.tint=paletteColor(editor,channel);
        for (auto g:groupIds(r.value(57))) groups[g].push_back(slot);
        scene->addChild(node,integer(r,24)*1000+integer(r,25));
        pieces.push_back({node,node,p,p});
    }
    void scheduleTriggers() {
        if (triggers.empty()) return;
        std::map<int,std::vector<unsigned>> waiting;
        struct Item {double when;unsigned index;unsigned depth;};
        std::vector<Item> queue;
        double initial=1.e10;
        for (unsigned i=0;i<triggers.size();++i) {
            auto const& t=triggers[i];
            if (t.spawned) {for (int g:t.groups) waiting[g].push_back(i);}
            else initial=std::min(initial,t.x);
        }
        for (unsigned i=0;i<triggers.size();++i) if (!triggers[i].spawned)
            queue.push_back({(triggers[i].x-initial)/311.58,i,0});
        if (queue.empty()) {
            for (unsigned i=0;i<triggers.size();++i)
                if (triggers[i].id==1268) {queue.push_back({0,i,0});break;}
        }
        if (queue.empty()) {unhandled+=unsigned(triggers.size());return;}
        std::size_t targetOps=0;
        for (unsigned i=0;i<queue.size();++i) {
            auto next=std::min_element(queue.begin()+i,queue.end(),[](Item const& a,Item const& b){return a.when<b.when;});
            std::iter_swap(queue.begin()+i,next);
            auto [at,index,depth]=queue[i];auto const& t=triggers[index];
            if (at>120. || events.size()>=maxActions) {truncated=true;break;}
            if (t.id==1268) {
                if (depth>=16 || queue.size()>=maxActions) {truncated=true;continue;}
                auto branch=waiting.find(t.target);
                if (branch!=waiting.end()) for (auto child:branch->second) {
                    if (queue.size()>=maxActions) {truncated=true;break;}
                    queue.push_back({at+t.delay,child,depth+1});
                }
                continue;
            }
            auto const& list=(t.id==899 || (t.id==1006 && channels.contains(t.target)))?channels:groups;
            auto target=list.find(t.target);
            if (target==list.end()) {++unhandled;continue;}
            targetOps+=target->second.size();
            if (targetOps>maxTargetOps) {truncated=true;break;}
            events.push_back({&t,at,&target->second});
            length=std::max(length,at+t.duration+.30);
        }
    }
    void compose() {
        for (auto& item:pieces) item.live=item.original;
        for (auto const& e:events) {
            if (cursor<e.time) break;
            auto& t=*e.trigger;
            float f=t.duration<=0?1.f:float(std::clamp((cursor-e.time)/t.duration,0.,1.));
            if (t.id==1006) f=f>=1?0:float(std::sin(f*std::numbers::pi));
            CCPoint pivot{};
            auto const& list=*e.targets;
            if (t.id==1346 && !list.empty()) {
                auto center=groups.find(t.center);
                if (center!=groups.end() && !center->second.empty()) pivot=pieces[center->second.front()].live.position;
                else {
                    for (auto index:list) pivot=pivot+pieces[index].live.position;
                    pivot=pivot/float(list.size());
                }
            }
            for (auto index:list) {
                auto& p=pieces[index].live;
                switch(t.id) {
                case 899:case 1006:
                    p.tint=ccc3(byte(std::lerp(float(p.tint.r),std::clamp(t.a,0.f,255.f),f)),
                        byte(std::lerp(float(p.tint.g),std::clamp(t.b,0.f,255.f),f)),
                        byte(std::lerp(float(p.tint.b),std::clamp(t.c,0.f,255.f),f)));break;
                case 901:p.position=p.position+CCPoint{t.a*f,t.b*f};break;
                case 1346:{
                    auto radians=-t.a*f*std::numbers::pi_v<float>/180.f;
                    auto delta=p.position-pivot;
                    p.position=pivot+CCPoint{std::cos(radians)*delta.x-std::sin(radians)*delta.y,
                        std::sin(radians)*delta.x+std::cos(radians)*delta.y};
                    p.angle+=t.a*f;break;
                }
                case 1007:p.opacity=std::lerp(p.opacity,t.a,f);break;
                case 1049:p.opacity=t.a;break;
                }
            }
        }
        for (auto& item:pieces) {
            auto& p=item.live;
            item.node->setPosition(p.position);item.node->setRotation(p.angle);
            if (item.sprite) {item.sprite->setColor(p.tint);item.sprite->setOpacity(byte(p.opacity*255.f));}
        }
        readout->setString(fmt::format("{}  /  {}",cut_ui::timecode(cursor),cut_ui::timecode(length)).c_str());
    }
    void layoutStage() {
        auto scale=fit*zoom;
        scene->setScale(scale);scene->setPosition(CCPoint{left+width*.5f,bottom+height*.5f}+pan-middle*scale);
    }
    void fitStage() {
        if (pieces.empty()) return;
        float x1=1.e10f,y1=x1,x2=-x1,y2=x2;
        for (auto const& piece:pieces) {
            auto r=piece.node->boundingBox();auto s=piece.node->getContentSize();
            auto w=std::max(9.f,std::max(s.width,r.size.width))*.5f,h=std::max(9.f,std::max(s.height,r.size.height))*.5f;
            auto p=piece.original.position;
            x1=std::min(x1,p.x-w);x2=std::max(x2,p.x+w);y1=std::min(y1,p.y-h);y2=std::max(y2,p.y+h);
        }
        middle=CCPoint{(x1+x2)*.5f,(y1+y2)*.5f};
        fit=std::clamp(std::min((width-30)/std::max(1.f,x2-x1),(height-26)/std::max(1.f,y2-y1)),.005f,8.f);
        layoutStage();
    }
    void transport() {playChip.text->setString(playing?"Pausar":"Reproducir");}
    void play(CCObject*) {
        if (events.empty()) return;
        if (cursor>=length) cursor=0;
        playing=!playing;transport();
    }
    void stop(CCObject*) {playing=false;cursor=0;seek->setValue(0);compose();transport();}
    void jump(CCObject*) {playing=false;cursor=length*seek->getValue();compose();transport();}
    void zoomTap(CCObject* sender) {
        auto action=static_cast<CCNode*>(sender)->getTag();
        if (!action) {zoom=1;pan=CCPoint{};}
        else zoom=std::clamp(zoom*(action>0?1.25f:.8f),.2f,8.f);
        layoutStage();
    }
    void tick(float dt) {
        if (!playing || !std::isfinite(dt)) return;
        cursor=std::min(length,cursor+double(std::clamp(dt,0.f,.25f)));
        if (cursor>=length) {playing=false;transport();}
        seek->setValue(float(cursor/length));compose();
    }
    static bool hits(CreateMenuItem* item,CCPoint mouse,EditorUI* ui) {
        if (!item || !item->isRunning() || !item->isEnabled()) return false;
        auto size=item->getContentSize();
        if (!CCRectMake(0,0,size.width,size.height).containsPoint(item->convertToNodeSpace(mouse))) return false;
        for (auto it=static_cast<CCNode*>(item);it;it=it->getParent()) {
            if (!it->isVisible()) return false;
            if (it==ui) return true;
        }
        return false;
    }
    static CreateMenuItem* underCursor(EditorUI* ui,CCPoint mouse) {
        auto scan=[&](CCArray* items)->CreateMenuItem* {
            for (unsigned i=0;items && i<std::min(items->count(),12000u);++i) {
                auto item=typeinfo_cast<CreateMenuItem*>(items->objectAtIndex(i));
                if (hits(item,mouse,ui)) return item;
            }
            return nullptr;
        };
        auto bar=[&](EditButtonBar* b){return b && b->isVisible()?scan(b->m_buttonArray):nullptr;};
        if (auto item=bar(ui->m_createButtonBar)) return item;
        if (auto item=bar(ui->m_customTabBar)) return item;
        auto bars=ui->m_createButtonBars;
        for (unsigned i=0;bars && i<bars->count();++i) if (auto item=bar(typeinfo_cast<EditButtonBar*>(bars->objectAtIndex(i)))) return item;
        return scan(ui->m_customObjectButtonArray);
    }
    bool init(LevelEditorLayer* editor,int id,std::string_view records,bool custom) {
        if (!surface(510,343,custom?"Objeto guardado":"Objeto de Geometry Dash","VISTA PREVIA AISLADA  /  SOLO LECTURA",skin::mint)) return false;
        auto backdrop=CCDrawNode::create();m_mainLayer->addChild(backdrop,0);
        skin::round(backdrop,left-1,bottom-1,width+2,height+2,7,0x15182b,0x514a65);
        for (auto x=left+20;x<left+width;x+=20)
            backdrop->drawSegment({x,bottom+2},{x,bottom+height-2},.25f,skin::ink(0x222740));
        for (auto y=bottom+20;y<bottom+height;y+=20)
            backdrop->drawSegment({left+2,y},{left+width-2,y},.25f,skin::ink(0x222740));
        auto stencil=CCDrawNode::create();cut_ui::rect(stencil,left+1,bottom+1,width-2,height-2,0xffffff);
        auto clip=CCClippingNode::create(stencil);m_mainLayer->addChild(clip,1);
        scene=CCNode::create();clip->addChild(scene);
        if (custom) {
            for (std::size_t i=0;!records.empty();++i) {
                if (i>=maxRecords) {truncated=true;break;}
                auto end=records.find(';');auto raw=records.substr(0,end);
                if (!raw.empty()) {
                    Record r(raw);
                    if (r.valid()) {
                        auto type=integer(r,1);
                        if (triggerId(type)) readTrigger(r,type);
                        else readPiece(editor,r,type);
                    } else ++unhandled;
                }
                if (end==records.npos) break;
                records.remove_prefix(end+1);
            }
            scheduleTriggers();
        } else {
            Record r(fmt::format("1,{},2,0,3,0",id));
            readPiece(editor,r,id);
        }
        auto displayed=pieces.size();
        if (pieces.empty()) {
            auto icon=CCNode::create();scene->addChild(icon);
            cut_ui::glyph(icon,id,56.f,G::Inspect);
            if (custom) icon->setVisible(false);
            pieces.push_back({icon,nullptr,{},{}});
        }
        label(custom?fmt::format("{} objetos  |  {} acciones de trigger",displayed,events.size()).c_str():
            fmt::format("ID nativo #{}",id).c_str(),26,274,9,skin::mint,true);
        auto zoomOut=chip("-",383,274,24,19,menu_selector(PalettePreview::zoomTap));zoomOut.item->setTag(-1);
        auto zoomIn=chip("+",413,274,24,19,menu_selector(PalettePreview::zoomTap));zoomIn.item->setTag(1);
        auto zoomFit=chip("Ajustar",459,274,57,19,menu_selector(PalettePreview::zoomTap));zoomFit.item->setTag(0);
        cut_ui::TimelineTouch::attach(m_mainLayer,{left,bottom},{width,height},[this](CCPoint p){panSeed=p-pan;return true;},
            [this](CCPoint p,bool,bool canceled){if (!canceled) {pan=p-panSeed;layoutStage();}});
        playChip=chip("Reproducir",67,59,84,20,menu_selector(PalettePreview::play));
        auto stopChip=chip("Reiniciar",148,59,69,20,menu_selector(PalettePreview::stop));
        playChip.item->setEnabled(!events.empty());stopChip.item->setEnabled(!events.empty());
        seek=Slider::create(this,menu_selector(PalettePreview::jump),.76f);
        if (!seek) return false;
        seek->setPosition({277,59});seek->setLiveDragging(true);seek->setValue(0);
        seek->setVisible(!events.empty());m_mainLayer->addChild(seek,3);
        readout=label("",436,59,9,skin::mint);
        if (events.empty()) readout->setVisible(false);
        status=label("",24,25,8.5f,skin::dim,true);
        bounded(status,truncated?"Vista parcial: el contenido supera el presupuesto seguro de la vista previa.":
            unhandled?fmt::format("{} elemento(s) sin vista compatible o con dependencias externas.",unhandled):
            "Arrastra para recorrer la vista. El nivel no se modifica.",460);
        fitStage();compose();schedule(schedule_selector(PalettePreview::tick),1.f/30.f);return true;
    }
public:
    static void install() {
        static auto listener=geode::MouseInputEvent().listen([](geode::MouseInputData& input) {
            using Mouse=geode::MouseInputData;
            static bool captured=false;
            if (input.button!=Mouse::Button::Right) return false;
            if (input.action==Mouse::Action::Release) return std::exchange(captured,false);
            captured=false;
            auto l=LevelEditorLayer::get();
            if (!liveEditor(l) || !editorAlive(l->m_editorUI) || hasNativeEditorPopup(l->m_editorUI) ||
                ChildPopup::isOpen() || PickerPanel::isOpen()) return false;
            auto ui=l->m_editorUI;
            auto item=underCursor(ui,geode::cocos::getMousePos());
            if (!item) return false;
            bool saved=ui->m_customObjectButtonArray && ui->m_customObjectButtonArray->containsObject(item);
            int id=item->m_objectID;
            if (!saved && id<=0) return false;
            std::string data;
            if (saved) {
                auto gm=GameManager::sharedState();
                if (!gm) return false;
                data=gm->stringForCustomObject(id);
                if (data.empty()) return false;
                if (data.size()>16*1024*1024) {
                    Notification::create("El objeto guardado es demasiado grande para la vista previa.",NotificationIcon::Info,3)->show();
                    return captured=true;
                }
            }
            Loader::get()->queueInMainThread([owner=WeakRef<LevelEditorLayer>(l),id,saved,data=std::move(data)] {
                auto target=owner.lock();
                if (!liveEditor(target.data()) || !editorAlive(target->m_editorUI) ||
                    hasNativeEditorPopup(target->m_editorUI) || ChildPopup::isOpen() || PickerPanel::isOpen()) return;
                auto p=new PalettePreview;
                if (!p->init(target.data(),id,data,saved)) {delete p;return;}
                p->autorelease();p->setID("akiomae.editor-tools/palette-preview");p->activate();
            });
            return captured=true;
        },-20);
    }
};
}
