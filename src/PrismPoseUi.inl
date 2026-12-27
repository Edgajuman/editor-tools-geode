struct PrismDraftState {
    using RigPose=trigger3d::RigPose;
    using Vertex=trigger3d::Vertex;
    struct Material {int channel=0;std::optional<unsigned> rgb;};
    std::vector<trigger3d::RigKey> keys{{0.,{}}};
    std::map<unsigned,Vertex> editedVertices;
    std::map<unsigned,Material> materials;
    unsigned vertexCount=0,faceCount=0,vertex=0,face=0;
    int assemblyGroup=0;
    double time=0.;
    RigPose current{};
    using Marker=std::array<double,2>;
    static constexpr double maxChartTime=86400.;
    bool put(double at,std::optional<Marker> marker={}) {
        auto it=std::ranges::lower_bound(keys,at,{},&trigger3d::RigKey::time);
        if (it==keys.end() || std::abs(it->time-at)>=.001) {
            if (it!=keys.begin() && std::abs((it-1)->time-at)<.001) --it;
            else {keys.insert(it,{at,current,{}, {},false,false,false,false,marker});return true;}
        }
        if (it->locked) return false;
        it->pose=current;
        if (marker) it->marker=marker;
        return true;
    }
    bool retime(unsigned index,double at,Marker marker) {
        if (index>=keys.size() || keys[index].locked) return false;
        for (unsigned i=0;i<keys.size();++i) if (i!=index && std::abs(keys[i].time-at)<.001) return false;
        auto moved=keys[index];keys.erase(keys.begin()+index);
        moved.time=at;moved.marker=marker;
        keys.insert(std::ranges::lower_bound(keys,at,{},&trigger3d::RigKey::time),std::move(moved));
        return true;
    }
    RigPose at(double t,bool loop) const {
        auto last=keys.back().time;
        if (loop && t>last) {
            std::array close{keys.back(),trigger3d::RigKey{last+.25,keys.front().pose}};
            return trigger3d::sample(close,t);
        }
        return trigger3d::sample(keys,t);
    }
};

class PrismPosePopup final : public WorkspacePopup {
    std::shared_ptr<PrismDraftState> draft;
    TextInput *seconds=nullptr,*element=nullptr,*group=nullptr;
    std::array<TextInput*,3> axes{};
    CCLabelTTF *helpText=nullptr,*keyList=nullptr;
    Chip tab;
    unsigned mode=0;
    static constexpr std::array titles{"Posición","Rotación °","Escala XYZ","Deformación","Vértice XYZ","Cara: HSV"};
    trigger3d::Vertex values() const {
        auto const& p=draft->current;
        if (mode==4) {
            if (auto it=draft->editedVertices.find(draft->vertex);it!=draft->editedVertices.end()) return it->second;
            return {};
        }
        if (mode==5) {
            auto it=draft->materials.find(draft->face);
            auto hsv=picker::toHSV(RGB::fromPacked(it!=draft->materials.end() && it->second.rgb?*it->second.rgb:0xffffff));
            return {hsv.h,hsv.s*100.,hsv.v*100.};
        }
        return std::array{p.position,p.rotation,p.scale,p.shear}[mode];
    }
    void refresh() {
        auto p=values();
        axes[0]->setString(fmt::format("{:.5g}",p.x));axes[1]->setString(fmt::format("{:.5g}",p.y));axes[2]->setString(fmt::format("{:.5g}",p.z));
        seconds->setString(fmt::format("{:.3f}",draft->time));
        element->setString(fmt::format("{}",(mode==5?draft->face:draft->vertex)+1));
        auto found=draft->materials.find(draft->face);
        group->setString(fmt::format("{}",mode==5?(found==draft->materials.end()?0:found->second.channel):draft->assemblyGroup));
        tab.text->setString(titles[mode]);
        bounded(helpText,mode==4?fmt::format("Vértice 1–{} · desplazamiento en unidades del editor",draft->vertexCount):
            mode==5?fmt::format("Cara 1–{} · H / S% / V% · canal RGB 0 = automático",draft->faceCount):
            "Grupo de malla: 0 automático o un ID libre hasta 9999.",305);
        std::string times;
        for (auto const& key:draft->keys) times+=fmt::format("{:.2f}  ",key.time);
        bounded(keyList,fmt::format("{} poses · {}",draft->keys.size(),times),304);
    }
    void stepTab(CCObject*) {mode=(mode+1)%titles.size();refresh();}
    void readElement(CCObject*) {
        if (mode==4 && draft->vertexCount) draft->vertex=unsigned(number(element,1,1,draft->vertexCount))-1;
        if (mode==5 && draft->faceCount) draft->face=unsigned(number(element,1,1,draft->faceCount))-1;
        refresh();
    }
    void apply(CCObject*) {
        auto get=[&](double min,double max) {
            auto p=values();return trigger3d::Vertex{number(axes[0],p.x,min,max),number(axes[1],p.y,min,max),number(axes[2],p.z,min,max)};
        };
        draft->time=number(seconds,draft->time,0.,PrismDraftState::maxChartTime);
        if (mode!=5) draft->assemblyGroup=int(number(group,draft->assemblyGroup,0.,9999.));
        if (mode==0) draft->current.position=get(-1890000.,1890000.);
        else if (mode==1) draft->current.rotation=get(-2880.,2880.);
        else if (mode==2) draft->current.scale=get(.05,8.);
        else if (mode==3) draft->current.shear=get(-2.,2.);
        else if (mode==4 && draft->vertexCount) draft->editedVertices[draft->vertex]=get(-600.,600.);
        else if (mode==5 && draft->faceCount) {
            auto hsv=values();
            auto h=number(axes[0],hsv.x,0.,360.),s=number(axes[1],hsv.y,0.,100.),v=number(axes[2],hsv.z,0.,100.);
            auto& material=draft->materials[draft->face];
            material.channel=int(number(group,material.channel,0.,999.));
            material.rgb=picker::toRGB({float(h==360.?0.:h),float(s/100.),float(v/100.)}).packed();
        }
        refresh();
    }
    void record(CCObject*) {
        apply(nullptr);
        draft->put(draft->time);refresh();
    }
    void seek(CCObject* sender) {
        const auto at=number(seconds,draft->time,0.,PrismDraftState::maxChartTime);
        auto step=static_cast<CCNode*>(sender)->getTag();
        if (step<0) {
            auto it=std::ranges::lower_bound(draft->keys,at-.0005,{},&trigger3d::RigKey::time);
            draft->time=it==draft->keys.begin()?it->time:(it-1)->time;
        } else if (step>0) {
            auto it=std::ranges::upper_bound(draft->keys,at+.0005,{},&trigger3d::RigKey::time);
            draft->time=it==draft->keys.end()?draft->keys.back().time:it->time;
        } else draft->time=at;
        draft->current=draft->at(draft->time,false);refresh();
    }
    void eraseKey(CCObject*) {
        auto at=number(seconds,draft->time,0.,PrismDraftState::maxChartTime);
        if (draft->keys.size()>1)
            std::erase_if(draft->keys,[&](auto const& key){return !key.locked && std::abs(key.time-at)<.001;});
        draft->time=std::min(at,draft->keys.back().time);
        draft->current=draft->at(draft->time,false);refresh();
    }
    bool init(std::shared_ptr<PrismDraftState> state) {
        if (!surface(340,278,"Poses del Prisma","MALLA EDITABLE  /  MUESTRA EN EL LIENZO",skin::mint)) return false;
        draft=std::move(state);
        setOpacity(0);
        tab=chip("",100,203,155,21,menu_selector(PrismPosePopup::stepTab));
        label("Tiempo",222,203,8,skin::dim,true);seconds=input(287,203,58,"0");
        for (unsigned i=0;i<3;++i) {
            auto x=64.f+106.f*i;
            label(std::array{"X / H","Y / S","Z / V"}[i],x,176,8,skin::dim);
            axes[i]=input(x,155,86,"0");
        }
        label("Elemento",19,129,8,skin::dim,true);element=input(92,129,42,"1");
        chip("Ir",137,129,34,18,menu_selector(PrismPosePopup::readElement));
        label("ID canal/grupo",174,129,8,skin::dim,true);group=input(289,129,62,"0");
        helpText=label("",19,106,8,skin::dim,true);
        chip("Aplicar valores",69,84,105,20,menu_selector(PrismPosePopup::apply));
        primary(chip("Guardar pose",180,84,112,20,menu_selector(PrismPosePopup::record)),skin::mint);
        chip("Borrar pose",283,84,86,20,menu_selector(PrismPosePopup::eraseKey));
        chip("‹",34,54,30,19,menu_selector(PrismPosePopup::seek)).item->setTag(-1);
        chip("Ver tiempo",100,54,85,19,menu_selector(PrismPosePopup::seek));
        chip("›",163,54,30,19,menu_selector(PrismPosePopup::seek)).item->setTag(1);
        keyList=label("",22,26,8,skin::dim,true);refresh();return true;
    }
public:
    static void open(std::shared_ptr<PrismDraftState> draft) {
        auto p=new PrismPosePopup;
        if (!p->init(std::move(draft))) {delete p;return;}
        p->autorelease();p->setID("akiomae.editor-tools/prism-poses");p->show();
    }
};
