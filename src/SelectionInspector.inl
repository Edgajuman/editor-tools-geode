class SelectionInspector final : public WorkspacePopup {
    using Kind=picker::selection_links::Kind;
    using Match=picker::selection_links::Match;
    using Record=picker::selection_links::Record;
    struct Key {
        unsigned index=0;int unique=0,id=0;
        GameObject* address=nullptr;
    };
    struct Edge {Key key;Match match;};
    struct Meta {
        std::array<int,groupLimit> groups{};
        unsigned count=0;
        Record record;
        Record view() const {
            auto out=record;out.groups={groups.data(),count};return out;
        }
    };
    static constexpr float w=570,h=360;
    static constexpr std::size_t pageSize=5;
    static constexpr auto noEdge=std::size_t(-1);
    WeakRef<LevelEditorLayer> owner;
    Key root{};
    std::vector<Key> trail;
    std::array<std::vector<Edge>,3> branches;
    std::array<Chip,3> tabs{};
    std::array<Chip,pageSize> entries{};
    std::array<CCNode*,pageSize> icons{};
    std::array<CCLabelTTF*,pageSize> descriptions{};
    Chip travel,inspect;
    CCDrawNode* lines=nullptr;
    CCNode* rootIcon=nullptr;
    CCNode* itemIcon=nullptr;
    CCLabelTTF *rootText=nullptr,*title=nullptr,*pos=nullptr,*links=nullptr,*kind=nullptr,*status=nullptr,*pager=nullptr;
    unsigned tab=0;
    std::size_t page=0,current=noEdge;

    static char const* name(GameObject* o) {
        if (!o->isTrigger()) return "Objeto";
        switch(o->m_objectID) {
        case 899:return "Color";case 901:return "Move";case 1006:return "Pulse";case 1007:return "Alpha";
        case 1049:return "Toggle";case 1268:return "Spawn";case 1346:return "Rotate";case 1347:return "Follow";
        case 1595:return "Touch";case 1611:return "Count";case 1811:return "Instant Count";
        case 2067:return "Scale";case 3033:return "Keyframe";default:return "Trigger";
        }
    }
    static Meta describe(GameObject* o) {
        Meta out;auto& r=out.record;
        if (auto groups=reinterpret_cast<short const*>(o->m_groups)) {
            for (int i=0;i<std::clamp<int>(o->m_groupCount,0,groupLimit);++i)
                if (groups[i]>0) out.groups[out.count++]=groups[i];
        }
        r.trigger=o->isTrigger() && o->m_objectID!=31;
        if (!r.trigger) {
            if (o->m_baseColor) r.colors[0]=o->m_baseColor->getColorMode();
            if (o->m_detailColor) r.colors[1]=o->m_detailColor->getColorMode();
            return out;
        }
        if (auto effect=typeinfo_cast<EffectGameObject*>(o)) {
            r.spawned=effect->m_isSpawnTriggered;
            auto id=o->m_objectID;
            if (o->isColorTrigger()) r.channel=effect->getTargetColorIndex();
            else if (id==1006 && effect->m_pulseTargetType!=1) r.channel=effect->m_targetGroupID;
            else if (id!=3032) r.target=effect->m_targetGroupID;
            if (id==901 || id==1346 || id==1347 || id==2067 || id==3033) r.reference=effect->m_centerGroupID;
            r.dispatches=id==1268 || id==1595 || id==1611 || id==1811;
        }
        return out;
    }
    static Key key(unsigned index,GameObject* o) {return {index,o->m_uniqueID,o->m_objectID,o};}
    LevelEditorLayer* editor() const {
        auto l=owner.lock();
        return liveEditor(l.data()) && editorAlive(l->m_editorUI)?l.data():nullptr;
    }
    GameObject* resolve(Key const& id) const {
        auto l=editor();auto a=l?l->m_objects:nullptr;
        if (!a || !id.address) return nullptr;
        auto test=[&](CCObject* obj)->GameObject* {
            if (obj!=id.address) return nullptr;
            auto live=typeinfo_cast<GameObject*>(obj);
            return live && live->m_uniqueID==id.unique && live->m_objectID==id.id?live:nullptr;
        };
        if (id.index<a->count()) if (auto o=test(a->objectAtIndex(id.index))) return o;
        for (unsigned i=0;i<a->count();++i) if (auto o=test(a->objectAtIndex(i))) return o;
        return nullptr;
    }
    static std::string groupsLabel(Meta const& item) {
        std::string out;
        for (auto id:item.view().groups) {
            if (!out.empty()) out+=", ";
            out+=fmt::format("G{}",id);
        }
        return out.empty()?"Sin grupos":out;
    }
    void build() {
        for (auto& branch:branches) branch.clear();
        page=0;current=noEdge;
        auto l=editor();auto o=resolve(root);
        if (!l || !o || !l->m_objects) return;
        auto source=describe(o);
        auto list=l->m_objects;
        for (unsigned i=0;i<list->count();++i) {
            auto candidate=typeinfo_cast<GameObject*>(list->objectAtIndex(i));
            if (!candidate || candidate==o) continue;
            auto target=describe(candidate);
            for (unsigned j=0;j<branches.size();++j) {
                auto match=picker::selection_links::relation(source.view(),target.view(),static_cast<Kind>(j));
                if (match) branches[j].push_back({key(i,candidate),match});
            }
        }
        cut_ui::glyph(rootIcon,o->m_objectID,22.f,G::Inspect);
        auto meta=source.view();
        bounded(rootText,fmt::format("{} #{}   /   {}{}",name(o),o->m_objectID,groupsLabel(source),
            meta.target>0?fmt::format("   > G{}",meta.target):meta.channel>0?fmt::format("   > C{}",meta.channel):""),475);
        tab=!branches[0].empty()?0:!branches[1].empty()?1:!branches[2].empty()?2:meta.trigger?0:1;
    }
    void detailCard() {
        auto const& edges=branches[tab];
        auto item=current<edges.size()?resolve(edges[current].key):nullptr;
        itemIcon->setVisible(item!=nullptr);travel.item->setEnabled(item!=nullptr);inspect.item->setEnabled(item!=nullptr);
        if (!item) {
            title->setString("Elige una rama");
            pos->setString("Primero se abre la ficha.");
            links->setString("");kind->setString("");return;
        }
        auto p=item->getPosition();
        auto const& edge=edges[current];
        cut_ui::glyph(itemIcon,item->m_objectID,28.f);
        bounded(title,fmt::format("{} #{}",name(item),item->m_objectID),121);
        bounded(pos,fmt::format("X {:.1f}  /  Y {:.1f}  /  Capa {}",p.x,p.y,item->m_editorLayer),158);
        bounded(links,groupsLabel(describe(item)),158);
        bounded(kind,fmt::format("{} {}{}",tab==0?"Destino":tab==1?"Origen":"Referencia",edge.match.channel?"C":"G",edge.match.id),158);
    }
    void refresh() {
        auto const& edges=branches[tab];
        auto pages=std::max<std::size_t>(1,(edges.size()+pageSize-1)/pageSize);
        page=std::min(page,pages-1);
        lines->clear();
        auto line=[&](CCPoint a,CCPoint b,unsigned c=0x665683) {lines->drawSegment(a,b,.62f,skin::ink(c));};
        line({287,259},{287,250});line({91,250},{483,250});
        constexpr std::array labels{"Destinos","Lo accionan","Referencias"};
        for (unsigned i=0;i<tabs.size();++i) {
            float x=91.f+196.f*i;
            line({x,250},{x,242},tab==i?0xbc9fff:0x665683);
            bounded(tabs[i].text,fmt::format("{} ({})",labels[i],branches[i].size()),163.f);
            paint(tabs[i],tab==i?0x51396f:skin::button,skin::bright,tab==i);
        }
        if (!edges.empty()) {
            float x=91.f+196.f*tab;
            line({x,220},{x,215});line({x,215},{28,215});line({28,215},{28,65});
        }
        for (unsigned i=0;i<pageSize;++i) {
            auto at=page*pageSize+i;
            auto const& row=entries[i];
            auto o=at<edges.size()?resolve(edges[at].key):nullptr;
            row.item->setVisible(o!=nullptr);row.item->setEnabled(o!=nullptr);
            if (!o) continue;
            auto const& edge=edges[at];auto p=o->getPosition();
            if (icons[i]->getTag()!=o->m_objectID) {
                icons[i]->setTag(o->m_objectID);cut_ui::glyph(icons[i],o->m_objectID,22.f);
            }
            line({28,195.f-28.f*i},{39,195.f-28.f*i},at==current?0xbc9fff:0x665683);
            bounded(row.text,fmt::format("{} #{}",name(o),o->m_objectID),244);
            bounded(descriptions[i],fmt::format("{}{}    /    X {:.0f}, Y {:.0f}",
                edge.match.channel?"C":"G",edge.match.id,p.x,p.y),244);
            paint(row,at==current?0x51396f:skin::button,skin::bright,at==current);
        }
        pager->setString(fmt::format("{} / {}",page+1,pages).c_str());
        bounded(status,edges.empty()?"No hay coincidencias directas en esta rama.":
            "Analisis estatico: las condiciones de ejecucion no se simulan.",500);
        detailCard();
    }
    void branch(CCObject* sender) {tab=unsigned(static_cast<CCNode*>(sender)->getTag());page=0;current=noEdge;refresh();}
    void paged(CCObject* sender) {
        if (static_cast<CCNode*>(sender)->getTag()>0) {
            if ((page+1)*pageSize<branches[tab].size()) ++page;
        } else if (page) --page;
        current=noEdge;refresh();
    }
    void pick(CCObject* sender) {current=page*pageSize+unsigned(static_cast<CCNode*>(sender)->getTag());refresh();}
    void navigate(CCObject*) {
        auto l=editor();auto const& edges=branches[tab];
        if (!l || current>=edges.size()) return;
        auto obj=resolve(edges[current].key);
        if (!obj) {refresh();return;}
        auto p=obj->getPosition();
        if (auto transport=Transport::from(l)) {transport->inspectAt(p);onClose(nullptr);}
    }
    void focus(CCObject*) {
        auto const& edges=branches[tab];
        if (current>=edges.size() || !resolve(edges[current].key)) return;
        if (trail.size()>=32) trail.erase(trail.begin());
        trail.push_back(root);root=edges[current].key;build();refresh();
    }
    void back(CCObject*) {
        if (trail.empty()) return;
        root=trail.back();trail.pop_back();build();refresh();
    }
    bool init(LevelEditorLayer* l,Key initial) {
        if (!surface(w,h,"Inspector por seleccion","CONEXIONES DIRECTAS   /   SIN PLAYTEST",skin::mint)) return false;
        owner=WeakRef<LevelEditorLayer>(l);root=initial;
        auto tree=CCDrawNode::create();m_mainLayer->addChild(tree,0);
        skin::round(tree,34,259,502,30,6,0x242039,0x4c4164);
        skin::round(tree,371,53,179,158,7,0x201a30,0x4c4164);
        lines=CCDrawNode::create();m_mainLayer->addChild(lines,1);
        rootIcon=CCNode::create();rootIcon->setPosition({54,274});m_mainLayer->addChild(rootIcon,2);
        rootText=label("",71,274,9.3f,skin::bright,true);
        for (unsigned i=0;i<tabs.size();++i) {
            tabs[i]=chip("",91.f+196.f*i,231,162,22,menu_selector(SelectionInspector::branch));
            tabs[i].item->setTag(i);
        }
        for (unsigned i=0;i<pageSize;++i) {
            auto& row=entries[i];row=chip("",199.5f,195.f-28.f*i,319,25,menu_selector(SelectionInspector::pick));
            row.item->setTag(i);
            auto face=row.item->getNormalImage();
            icons[i]=CCNode::create();icons[i]->setTag(-1);icons[i]->setPosition({16,12});face->addChild(icons[i]);
            row.text->setAnchorPoint({0,.5f});row.text->setPosition({33,16.5f});
            descriptions[i]=skin::label(face,"",33,6.4f,7.f,skin::dim,true);
        }
        itemIcon=CCNode::create();itemIcon->setPosition({394,187});m_mainLayer->addChild(itemIcon,2);
        title=label("",418,187,10.2f,skin::bright,true);
        pos=label("",381,158,8.5f,skin::dim,true);
        links=label("",381,139,8.5f,skin::mint,true);
        kind=label("",381,121,8.5f,skin::dim,true);
        travel=chip("Ir en el editor",459,96,153,20,menu_selector(SelectionInspector::navigate));primary(travel,skin::mint);
        inspect=chip("Explorar sus conexiones",459,70,153,20,menu_selector(SelectionInspector::focus));
        chip("Atras",67,53,60,20,menu_selector(SelectionInspector::back));
        chip("<",155,53,32,20,menu_selector(SelectionInspector::paged)).item->setTag(-1);
        pager=label("",198,53,9,skin::mint);
        chip(">",240,53,32,20,menu_selector(SelectionInspector::paged)).item->setTag(1);
        status=label("",24,24,8.2f,skin::dim,true);
        build();refresh();return true;
    }
public:
    static void open() {
        auto l=LevelEditorLayer::get();
        if (!liveEditor(l) || !editorAlive(l->m_editorUI) || !l->m_objects) return;
        auto selected=l->m_editorUI->getSelectedObjects();
        if (!selected || selected->count()!=1) {
            Notification::create("Selecciona exactamente un trigger u objeto.",NotificationIcon::Info,3)->show();return;
        }
        auto o=typeinfo_cast<GameObject*>(selected->objectAtIndex(0));
        if (!o) return;
        unsigned at=0;
        while (at<l->m_objects->count() && l->m_objects->objectAtIndex(at)!=o) ++at;
        if (at==l->m_objects->count()) return;
        auto p=new SelectionInspector;
        if (!p->init(l,key(at,o))) {delete p;return;}
        p->autorelease();p->setID("akiomae.editor-tools/selection-inspector");p->activate();
    }
};
