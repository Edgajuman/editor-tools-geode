class PrismCanvas final : public CCNode,public CCTouchDelegate {
public:
    using Mesh=trigger3d::Extrusion;
    using Point=trigger3d::Vertex;
    using Pose=trigger3d::RigPose;
    struct Source {
        std::shared_ptr<Mesh const> original;
        std::shared_ptr<Mesh const> light;
        std::shared_ptr<PrismDraftState> rig;
        Vec origin;
        double depth=30.;
        bool originalColors=false;
        bool loop=false,touch=false;
        std::array<unsigned,3> colors{};
        std::function<bool(std::shared_ptr<Mesh const>,bool,bool)> bake;
    };
private:
    static constexpr auto id="akiomae.editor-tools/prism-canvas";
    WeakRef<LevelEditorLayer> owner;
    std::optional<Source> source;
    std::shared_ptr<Mesh const> working,preview;
    CCMenu* menu=nullptr;
    CCDrawNode *drawing=nullptr,*strip=nullptr;
    CCLabelTTF *info=nullptr,*readout=nullptr;
    std::array<CCLabelTTF*,18> labels{};
    CCRect visibleMesh{};
    CCSize lastSize{};
    std::vector<CCPoint> positions;
    CCTouch* gesture=nullptr;
    CCPoint press{};
    Pose base{};
    Point pointBase{};
    unsigned mode=0,axis=0,key=0,detail=0;
    int curveHandle=-1;
    std::optional<unsigned> draggedMarker;
    bool playing=false,registered=false,dirty=true,shown=false;
    bool placeArmed=false;
    bool loop=false,touch=false;
    double elapsed=0.;
    CCPoint lastOrigin{},lastUnit{};

    PrismDraftState& rig() const {return *source->rig;}
    LevelEditorLayer* layer() const {return LevelEditorLayer::get();}
    bool active() const {
        auto l=layer();return owner.lock().data()==l && l && editorAlive(l->m_editorUI) &&
            !l->m_editorUI->m_uiHidden && !l->m_editorUI->m_isPaused && l->m_playbackMode==PlaybackMode::Not &&
            !ChildPopup::isOpen() && !PickerPanel::isOpen() && !hasNativeEditorPopup(l->m_editorUI);
    }
    CCPoint local(Point p) {
        return convertToNodeSpace(layer()->m_objectLayer->convertToWorldSpace({float(source->origin.x+p.x),float(source->origin.y+p.y)}));
    }
    CCPoint markerLocal(trigger3d::RigKey const& k) {
        auto p=k.marker?CCPoint{float((*k.marker)[0]),float((*k.marker)[1])}:chartPosition(k.time);
        return convertToNodeSpace(layer()->m_objectLayer->convertToWorldSpace(p));
    }
    CCPoint chartPosition(double t) const {
        if (auto transport=Transport::from(layer())) return transport->chartPosition(t);
        return layer()->posForTime(float(t));
    }
    double chartTime(CCPoint p) const {
        if (auto transport=Transport::from(layer())) return transport->chartTime(p);
        auto before=layer()->m_gameState.m_rotateChannel;
        auto t=layer()->timeForPos(p,0,0,false,0);
        layer()->m_gameState.m_rotateChannel=before;
        return std::isfinite(t)?std::clamp(double(t),0.,PrismDraftState::maxChartTime):0.;
    }
    CCPoint levelPoint(CCPoint p) {
        return layer()->m_objectLayer->convertToNodeSpace(convertToWorldSpace(p));
    }
    Point handle(unsigned i,bool end) const {
        auto const& a=rig().keys[i];auto const& b=rig().keys[i+1];
        auto const& k=end?b:a;auto v=k.pose.position;
        if (end?!k.curveIn:!k.curveOut) return trigger3d::mix(a.pose.position,b.pose.position,end?2./3.:1./3.);
        auto d=end?k.incoming:k.outgoing;return {v.x+d.x,v.y+d.y,v.z+d.z};
    }
    unsigned segment() const {return std::min<unsigned>(key,unsigned(rig().keys.size()-2));}
    void gotoTime(double t) {
        rig().time=std::max(0.,t);
        auto at=std::ranges::upper_bound(rig().keys,t+.001,{},&trigger3d::RigKey::time);
        key=at==rig().keys.begin()?0:unsigned(at-rig().keys.begin()-1);
        rig().current=rig().at(t,false);dirty=true;
    }
    void refresh() {
        key=std::min<unsigned>(key,unsigned(rig().keys.size()-1));
        labels[0]->setString(std::array{"Mover","Rotar","Escalar","Deformar","Vértice","Curva"}[mode]);
        labels[1]->setString(std::array{"Ejes XY","Eje X","Eje Y","Eje Z"}[axis]);
        labels[5]->setString(rig().keys[key].locked?"Desbloq.":"Bloquear");
        labels[6]->setString(rig().keys[key].smooth?"Suave":"Lineal");
        labels[7]->setString(playing?"Pausa":"Play");
        labels[8]->setString(loop?"Bucle sí":"Bucle no");
        labels[9]->setString(touch?"Al tocar":"Al pasar");
        labels[10]->setString(std::array{"Original","Ajustada","Ligera","Mínima"}[detail]);
        labels[2]->setString(placeArmed?"Cancelar":"+ Pose");
        readout->setString(fmt::format("Nivel {:.2f} s   ·   Pose {}/{}   ·   {} caras / {} vértices{}",
            rig().time,key+1,rig().keys.size(),working->faces.size(),working->vertices.size(),
            preview!=working?" (vista reducida)":"").c_str());
        info->setString(placeArmed?"Haz clic en el lienzo para guardar aquí la transformación actual.":
            "+ Pose o Ctrl+clic: colocar  ·  Clic en marcador: seleccionar  ·  Arrastrar: cambiar su tiempo");
    }
    void action(CCObject* sender) {
        auto action=static_cast<CCNode*>(sender)->getTag();
        if (!active()) return;
        if (action==12) {Ref<PrismCanvas> hold(this);removeFromParent();return;}
        if (action==11) {
            playing=false;Ref<PrismCanvas> hold(this);
            if (source->bake(working,loop,touch)) removeFromParent();
            return;
        }
        if (action==0) mode=(mode+1)%6;
        else if (action==1) axis=(axis+1)%4;
        else if (action==2) {
            playing=false;placeArmed=!placeArmed;
        } else if (action==3) {
            playing=false;gotoTime(rig().keys[key?key-1:0].time);
        } else if (action==4) {
            playing=false;
            if (key+1<rig().keys.size()) gotoTime(rig().keys[key+1].time);
            else gotoTime(rig().keys.back().time);
        } else if (action==5) rig().keys[key].locked=!rig().keys[key].locked;
        else if (action==6 && !rig().keys[key].locked) rig().keys[key].smooth=!rig().keys[key].smooth;
        else if (action==7) {
            playing=!playing;
            if (playing) elapsed=rig().time>=rig().keys.back().time?rig().keys.front().time:
                std::max(rig().keys.front().time,rig().time);
        } else if (action==8) loop=!loop;
        else if (action==9) touch=!touch;
        else if (action==10) {
            if (!rig().editedVertices.empty() || !rig().materials.empty()) {
                Notification::create("La topología no cambia mientras haya vértices o materiales editados.",NotificationIcon::Info)->show();
                return;
            }
            detail=(detail+1)%4;
            working=detail?source->light:source->original;
            if (detail>=2) {
                auto reduced=meshimport::simplify(*source->light,detail==2?350:140,detail==2?750:320);
                if (!reduced.faces.empty()) working=std::make_shared<Mesh>(std::move(reduced));
            }
            preview=working->faces.size()>4000 || working->vertices.size()>5000?source->light:working;
            rig().vertexCount=unsigned(working->vertices.size());rig().faceCount=unsigned(working->faces.size());
            rig().vertex=rig().face=0;
        } else if (action==13) {
            if (rig().keys.size()>1 && !rig().keys[key].locked) {
                rig().keys.erase(rig().keys.begin()+key);
                gotoTime(rig().keys[key?key-1:0].time);
            }
        } else if (action==14) PrismPosePopup::open(source->rig);
        dirty=true;
        refresh();
    }
    void addMarker(CCPoint p) {
        auto point=levelPoint(p);
        auto at=chartTime(point);
        if (!rig().put(at,PrismDraftState::Marker{point.x,point.y})) {
            Notification::create("Ese punto del recorrido tiene una pose bloqueada.",NotificationIcon::Info)->show();
            return;
        }
        placeArmed=false;playing=false;gotoTime(at);
    }
    void drawMesh() {
        drawing->clear();positions.clear();positions.reserve(preview->vertices.size());
        std::vector<Point> projected;projected.reserve(preview->vertices.size());
        for (unsigned i=0;i<preview->vertices.size();++i) {
            auto v=preview->vertices[i];
            if (preview==working) if (auto it=rig().editedVertices.find(i);it!=rig().editedVertices.end())
                v={v.x+it->second.x,v.y+it->second.y,v.z+it->second.z/source->depth};
            v=trigger3d::project(v,source->depth,rig().current);
            projected.push_back(v);positions.push_back(local(v));
        }
        auto order=trigger3d::visibleFaces(*preview,projected);
        CCPoint pivot=local(rig().current.position);
        float x0=pivot.x,x1=pivot.x,y0=pivot.y,y1=pivot.y;
        for (auto i:order) {
            auto const& f=preview->faces[i];auto const& p=f.ids;
            CCPoint points[]{positions[p[0]],positions[p[1]],positions[p[3]],positions[p[2]]};
            auto count=p[2]==p[3]?3u:4u;
            auto rgb=source->originalColors && f.sourceColor<=0xffffff?f.sourceColor:source->colors[std::min(2u,f.material)];
            if (preview==working) if (auto it=rig().materials.find(i);it!=rig().materials.end()) {
                if (it->second.channel>0 && layer()->m_effectManager) {
                    if (auto c=layer()->m_effectManager->getColorSprite(it->second.channel))
                        rgb=RGB{c->m_copyColor.r,c->m_copyColor.g,c->m_copyColor.b}.packed();
                } else rgb=it->second.rgb.value_or(rgb);
            }
            for (unsigned j=0;j<count;++j) {
                x0=std::min(x0,points[j].x);x1=std::max(x1,points[j].x);y0=std::min(y0,points[j].y);y1=std::max(y1,points[j].y);
            }
            drawing->drawPolygon(points,count,skin::ink(rgb,.86f),0.f,skin::ink(rgb));
        }
        visibleMesh=CCRect(x0-7,y0-7,x1-x0+14,y1-y0+14);
        for (unsigned i=0;i+1<rig().keys.size();++i) {
            auto const& a=rig().keys[i];auto const& b=rig().keys[i+1];
            auto prior=local(a.pose.position);
            std::array pair{a,b};
            for (unsigned j=1;j<=24;++j) {
                auto q=local(trigger3d::sample(pair,std::lerp(a.time,b.time,j/24.)).position);
                if (prior!=q) drawing->drawSegment(prior,q,1.f,skin::ink(skin::mint,.7f));
                prior=q;
            }
        }
        for (auto const& k:rig().keys) drawing->drawDot(local(k.pose.position),2.2f,skin::ink(k.locked?skin::warn:skin::mint));
        for (unsigned i=0;i<rig().keys.size();++i) {
            auto const& k=rig().keys[i];auto p=markerLocal(k);
            if (p.x<-10 || p.x>lastSize.width+10 || p.y<layer()->m_editorUI->m_toolbarHeight || p.y>lastSize.height+10) continue;
            auto r=i==key?6.f:4.5f;
            CCPoint diamond[]{p+CCPoint{-r,0},p+CCPoint{0,-r},p+CCPoint{r,0},p+CCPoint{0,r}};
            drawing->drawPolygon(diamond,4,skin::ink(k.locked?skin::warn:0xff8cca),.9f,
                skin::ink(i==key?0xffffff:0x4c2349));
        }
        if (playing) {
            auto world=chartPosition(rig().time);
            auto p=convertToNodeSpace(layer()->m_objectLayer->convertToWorldSpace(world));
            if (p.x>=0 && p.x<=lastSize.width) drawing->drawSegment({p.x,layer()->m_editorUI->m_toolbarHeight},
                {p.x,lastSize.height},.65f,skin::ink(0xff8cca,.7f));
        }
        drawing->drawDot(pivot,3.2f,skin::ink(0xffffff));
        drawing->drawSegment(pivot,pivot+CCPoint{23,0},1.f,skin::ink(0xfd776d));
        drawing->drawSegment(pivot,pivot+CCPoint{0,23},1.f,skin::ink(0x86efac));
        drawing->drawSegment(pivot,pivot+CCPoint{-14,-14},1.f,skin::ink(0x89abff));
        if (mode==5 && rig().keys.size()>1) {
            auto i=segment();
            for (unsigned k=0;k<2;++k) {
                auto q=local(handle(i,k!=0)),a=local(rig().keys[i+k].pose.position);
                if (a!=q) drawing->drawSegment(a,q,.65f,skin::ink(skin::lavender));
                drawing->drawDot(q,4.f,skin::ink(skin::lavender));
            }
        }
        if (mode==4 && preview==working && rig().vertex<positions.size())
            drawing->drawDot(positions[rig().vertex],3.8f,skin::ink(skin::warn));
    }
    void step(float dt) {
        bool enabled=active();
        if (enabled!=shown) {shown=enabled;menu->setVisible(enabled);drawing->setVisible(enabled);dirty=true;}
        if (!enabled) return;
        auto size=CCDirector::get()->getWinSize();
        if (size.width!=lastSize.width || size.height!=lastSize.height ||
            menu->getPositionY()!=layer()->m_editorUI->m_toolbarHeight+6.f) {
            lastSize=size;menu->setScale(std::min(1.f,(size.width-16.f)/514.f));
            menu->setPosition({size.width*.5f,layer()->m_editorUI->m_toolbarHeight+6.f});dirty=true;
        }
        if (playing) {
            auto start=rig().keys.front().time,end=rig().keys.back().time;
            auto full=end+(loop && end>start?.25:0.);
            elapsed+=std::clamp(dt,0.f,.12f);
            if ((!loop && elapsed>=full) || full==start) playing=false;
            elapsed=trigger3d::playhead(elapsed,start,full,loop);
            gotoTime(elapsed);rig().current=rig().at(elapsed,loop);
        }
        auto origin=local({}),unit=local({30,30,0});
        if (dirty || origin!=lastOrigin || unit!=lastUnit) {
            dirty=false;lastOrigin=origin;lastUnit=unit;refresh();drawMesh();
        }
    }
    bool ccTouchBegan(CCTouch* t,CCEvent*) override {
        if (!t || !active() || gesture) return false;
        auto p=convertToNodeSpace(t->getLocation());
        auto hud=menu->convertToNodeSpace(t->getLocation());
        if (CCRectMake(-263,0,526,83).containsPoint(hud) || p.y<layer()->m_editorUI->m_toolbarHeight+8.f ||
            p.x<66 || p.x>lastSize.width-80 || p.y>lastSize.height-32) return false;
        if (placeArmed || picker::platform::held(picker::platform::Key::Ctrl)) {addMarker(p);return true;}
        draggedMarker.reset();
        float limit=9.f;
        for (unsigned i=0;i<rig().keys.size();++i) {
            auto d=(markerLocal(rig().keys[i])-p).getLength();
            if (d<limit) {limit=d;draggedMarker=i;}
        }
        if (draggedMarker) {
            playing=false;gotoTime(rig().keys[*draggedMarker].time);
            if (!rig().keys[*draggedMarker].locked) {press=p;gesture=t;}
            else draggedMarker.reset();
            return true;
        }
        curveHandle=-1;
        if (mode==5) {
            if (rig().keys.size()<2) return false;
            auto i=segment();
            for (unsigned k=0;k<2;++k) if (!rig().keys[i+k].locked && (local(handle(i,k!=0))-p).getLength()<14.f) {
                curveHandle=int(i+k);pointBase=handle(i,k!=0);
                // Store the side separately, since a key can have either handle.
                handleIncoming=k==1;break;
            }
            if (curveHandle<0) return false;
        } else {
            if (!visibleMesh.containsPoint(p)) return false;
            if (mode==4) {
                if (preview!=working) {Notification::create("Elige Ajustada para editar vértices de la vista reducida.",NotificationIcon::Info)->show();return true;}
                float distance=17.f;
                auto found=positions.size();
                for (unsigned i=0;i<positions.size();++i) {
                    auto d=(positions[i]-p).getLength();
                    if (d<distance) {distance=d;found=i;}
                }
                if (found==positions.size()) return false;
                rig().vertex=unsigned(found);pointBase={};
                if (auto it=rig().editedVertices.find(rig().vertex);it!=rig().editedVertices.end()) pointBase=it->second;
            }
        }
        press=p;base=rig().current;gesture=t;playing=false;dirty=true;
        return true;
    }
    bool handleIncoming=false;
    void ccTouchMoved(CCTouch* t,CCEvent*) override {drag(t,false);}
    void ccTouchEnded(CCTouch* t,CCEvent*) override {drag(t,true);}
    void ccTouchCancelled(CCTouch* t,CCEvent*) override {if (gesture==t) {gesture=nullptr;draggedMarker.reset();}}
    void drag(CCTouch* t,bool finish) {
        if (!t || gesture!=t) return;
        if (finish) gesture=nullptr;
        if (!active()) return;
        auto p=convertToNodeSpace(t->getLocation());
        auto delta=p-press;
        if (draggedMarker) {
            if (finish) {
                auto old=std::exchange(draggedMarker,{}).value();
                if (delta.getLength()>3.f) {
                    auto point=levelPoint(p);auto at=chartTime(point);
                    if (rig().retime(old,at,{point.x,point.y})) gotoTime(at);
                    else Notification::create("Ya hay otra pose en ese instante.",NotificationIcon::Info)->show();
                }
            }
            return;
        }
        auto worldOrigin=lastOrigin,worldUnit=lastUnit;
        double ratio=std::max(.05,double((worldUnit-worldOrigin).getLength())/std::sqrt(1800.));
        auto x=double(delta.x)/ratio,y=double(delta.y)/ratio;
        auto changed=[&](Point value,double dx,double dy,double dz,double min,double max) {
            if (axis==0 || axis==1) value.x=std::clamp(value.x+dx,min,max);
            if (axis==0 || axis==2) value.y=std::clamp(value.y+dy,min,max);
            if (axis==3) value.z=std::clamp(value.z+dz,min,max);
            return value;
        };
        if (mode==0) rig().current.position=changed(base.position,x,y,y,-1890000.,1890000.);
        if (mode==1) rig().current.rotation=changed(base.rotation,-delta.y*2.,delta.x*2.,delta.x*2.,-36000.,36000.);
        if (mode==2) rig().current.scale=changed(base.scale,delta.x*.018,delta.y*.018,delta.y*.018,.025,40.);
        if (mode==3) rig().current.shear=changed(base.shear,delta.x*.014,delta.y*.014,delta.y*.014,-4.,4.);
        if (mode==4) rig().editedVertices[rig().vertex]=changed(pointBase,x,y,y,-5000.,5000.);
        if (mode==5 && curveHandle>=0) {
            auto& k=rig().keys[unsigned(curveHandle)];
            auto v=changed(pointBase,x,y,y,-100000.,100000.);
            (handleIncoming?k.incoming:k.outgoing)={v.x-k.pose.position.x,v.y-k.pose.position.y,v.z-k.pose.position.z};
            (handleIncoming?k.curveIn:k.curveOut)=true;
        }
        dirty=true;
    }
    void onEnter() override {
        CCNode::onEnter();CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this,-450,true);registered=true;
    }
    void dropTouch() {
        if (std::exchange(registered,false)) CCDirector::get()->getTouchDispatcher()->removeDelegate(this);
        gesture=nullptr;draggedMarker.reset();
    }
    void onExitTransitionDidStart() override {dropTouch();CCNode::onExitTransitionDidStart();}
    void onExit() override {dropTouch();CCNode::onExit();}
    bool init(LevelEditorLayer* l,Source config) {
        if (!CCNode::init()) return false;
        owner=WeakRef<LevelEditorLayer>(l);source=std::move(config);
        if (rig().keys.size()==1 && !rig().keys.front().marker) {
            auto at=chartTime({float(source->origin.x),float(source->origin.y)});
            auto point=chartPosition(at);
            rig().keys.front().time=at;rig().keys.front().marker=PrismDraftState::Marker{point.x,point.y};
            rig().time=at;
        }
        working=source->original;preview=working->faces.size()>4000 || working->vertices.size()>5000?source->light:working;
        loop=source->loop;touch=source->touch;
        drawing=CCDrawNode::create();addChild(drawing);
        menu=CCMenu::create();menu->setContentSize({0,0});menu->setVisible(false);addChild(menu,2);
        strip=CCDrawNode::create();menu->addChild(strip,-1);
        skin::round(strip,-258,1,516,76,6,skin::surface,skin::border,.55f,.98f);
        constexpr std::array text{"Mover","Ejes XY","+ Pose","‹ Pose","Pose ›","Bloquear","Lineal","Play","Bucle no","Al pasar",
            "Original","Generar","Cerrar","Borrar pose","Valores"};
        for (int i=0;i<int(text.size());++i) {
            float x=-224.f+(i%8)*64.f,y=i<8?64.f:43.f;
            auto body=CCNode::create();body->setContentSize({61,17});
            auto bg=CCDrawNode::create();body->addChild(bg);
            skin::round(bg,0,0,61,17,4,i==11?skin::mint:skin::button,skin::border,.35f);
            labels[i]=skin::label(body,text[i],30.5f,8.5f,8.f,i==11?skin::surface:skin::bright);
            auto b=CCMenuItemSpriteExtra::create(body,this,menu_selector(PrismCanvas::action));
            b->setTag(i);b->setPosition({x,y});menu->addChild(b);
        }
        readout=skin::label(menu,"",-241,22,8,skin::mint,true);
        info=skin::label(menu,"Arrastra la malla o los tiradores. Valores abre el ajuste preciso de vértices y materiales.",-241,8,7,skin::dim,true);
        refresh();schedule(schedule_selector(PrismCanvas::step),1.f/30.f);return true;
    }
public:
    static bool open(LevelEditorLayer* level,Source args) {
        if (!level || !level->m_editorUI || !args.original || !args.light || !args.rig) return false;
        auto node=new PrismCanvas;
        if (!node->init(level,std::move(args))) {delete node;return false;}
        if (auto current=level->m_editorUI->getChildByID(id)) current->removeFromParent();
        node->setID(id);level->m_editorUI->addChild(node,22);node->release();return true;
    }
};
