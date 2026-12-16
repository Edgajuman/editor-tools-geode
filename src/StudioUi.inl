namespace tools_ui {
using namespace picker::studio;
using picker::props::Kind;
namespace audio=picker::audio;

enum class Tool : int { Picker, Optimize, Animation, Physics, Objects, Patterns, Rhythm, Inspector, Templates, ObjectBend, CurveGenerator, Reference, Spacing, BatchInspector, OnionLayers, ReferenceLayers, ArtConverter, Frames, TriggerMap, Bookmarks, Multitrack, SelectionInspector };
enum class GuidePage : int { Start, Test, Bend, Animation, Patterns, Studio };
constexpr std::array<char const*,22> names {"Color Picker","Optimizador","Keyframes","Fisicas","Objetos locales",
    "Generador de patrones","Marcadores de ritmo","Inspector de triggers","Plantillas","Curvar objetos",
    "Generador de curvas","Assets Reference","Distribuir objetos","Inspeccion por lotes","Capas onion","Capas de referencia","Convertir arte (BETA)",
    "Frame por Frame","Mapa de triggers","Marcadores de trabajo","Linea de tiempo multipista","Inspector por seleccion"};
using G=glyphs::Icon;
constexpr std::array toolGlyphs{G::Dropper,G::Optimize,G::Keyframe,G::Physics,G::Object,G::Pattern,G::Rhythm,
    G::Inspect,G::Template,G::Bend,G::Ribbon,G::Reference,G::PackX,G::Batch,G::Onion,G::Layers,G::Object,
    G::Play,G::Inspect,G::Keyframe,G::Layers,G::Inspect};
constexpr std::array<char const*,22> quick {"quick-colors","quick-optimize","quick-keyframes","quick-physics","quick-objects",
    "quick-patterns","quick-rhythm","quick-inspector","quick-templates","quick-bend","quick-curve-generator","quick-reference","quick-spacing",
    "quick-batch-inspector","quick-onion-layers","quick-reference-layers","quick-art-converter",
    "quick-frames","quick-trigger-map","quick-work-markers","quick-multitrack","quick-selection-inspector"};
constexpr std::array<unsigned,22> hues {skin::lavender,0xaabffa,skin::mint,0xf8bd90,0xf2acd6,
    0xd2b4ff,0x7bead0,0xf9bd87,0xaec2ff,0x7fe9c8,0xf6bd75,0xf2acd6,0x95baff,0x7bead0,0x83d9c5,0xeab2de,0xf9af85,
    0xf8ce98,0xa9f8db,0xcbb4ff,0x98d9fa,0xf7b8ed};
void open(Tool tool);
void openGuide(GuidePage page,std::optional<Tool> back={});
bool toggleHub();

class WorkspacePopup : public ChildPopup {
protected:
    float popupWidth=0,popupHeight=0;
    bool surface(float w,float h,char const* title,char const* sub,unsigned accent) {
        if (!prepare(w,h)) return false;
        popupWidth=w;popupHeight=h;
        skin::round(m_background,12,h-55,w-24,43,9,skin::panel,skin::border,.4f);
        skin::round(m_background,12,10,w-24,30,8,skin::panel,skin::border,.4f);
        label(title,24,h-29,17.f,skin::bright,true);
        label(sub,25,h-44,7.7f,accent,true);
        chip("x",w-32,h-33,22,22,menu_selector(WorkspacePopup::closeTap));
        return true;
    }
    TextInput* input(float x,float y,float w,std::string text,bool numeric=true) {
        auto field=TextInput::create(w,numeric?"0":"Nombre","chatFont.fnt");
        field->setPosition({x,y});
        field->setScale(.88f);
        field->setMaxCharCount(numeric?10:48);
        if (numeric) field->setFilter("0123456789.-");
        field->setString(text.c_str());
        m_mainLayer->addChild(field,1);
        return field;
    }
    static double number(TextInput* field,double value,double min,double max) {
        auto text=field->getString();
        double n=0;
        auto r=std::from_chars(text.data(),text.data()+text.size(),n);
        return r.ec==std::errc{} && r.ptr==text.data()+text.size() && std::isfinite(n)?std::clamp(n,min,max):value;
    }
    static void primary(Chip const& item,unsigned accent=skin::lavender) { paint(item,accent,skin::surface); }
    static void setGlyph(Chip const& item,glyphs::Icon icon,unsigned tint=skin::lavender) {
        auto face=item.text->getParent();
        auto art=static_cast<CCDrawNode*>(face->getChildByID("akiomae.editor-tools/chip-glyph"));
        if (!art) {
            art=CCDrawNode::create();art->setID("akiomae.editor-tools/chip-glyph");face->addChild(art,2);
        }
        item.text->setVisible(false);
        item.item->m_animationEnabled=false;
        art->clear();
        glyphs::paint(art,icon,{item.w*.5f,item.h*.5f},std::min(item.w,item.h)*.65f,
            ccc4f(.96f,.93f,1.f,1.f),skin::ink(tint));
    }
    void helpTap(CCObject* sender) {
        auto data=static_cast<CCNode*>(sender)->getTag();
        auto page=static_cast<GuidePage>(data/16);
        auto origin=data%16-1;
        onClose(nullptr);
        openGuide(page,origin>=0?std::optional(static_cast<Tool>(origin)):std::nullopt);
    }
    void help(GuidePage page,std::optional<Tool> origin={}) {
        auto guide=chip("?",popupWidth-59.f,popupHeight-33.f,21,22,menu_selector(WorkspacePopup::helpTap));
        paint(guide,0x33264a,skin::lavender,true);
        guide.item->setTag(static_cast<int>(page)*16+(origin?static_cast<int>(*origin)+1:0));
    }
};

#include "GuideUi.inl"
#include "ArtUi.inl"

class AnimationPanel final : public WorkspacePopup {
    static constexpr float W=520,H=333;
    Recorder* recorder=nullptr;
    CCLabelTTF *headline=nullptr,*status=nullptr,*duration=nullptr;
    TextInput *step=nullptr,*segment=nullptr,*startOffset=nullptr,*turns=nullptr;
    Chip loop,easing,record,ghost,curvesButton,timelineMode,prevButton,nextButton;
    Slider* timelineSlider=nullptr;
    CCDrawNode* timelineArt=nullptr;
    std::array<Chip,5> keyItems;
    std::size_t page=0,index=0;
    bool advancedTimeline=false;

    void readSettings() {
        recorder->step=number(step,recorder->step,.025,20.);
    }
    void refresh() {
        auto length=recorder->frames.size();
        if (length && index>=length) index=length-1;
        auto seconds=length?recorder->frames.back().at:0.;
        headline->setString(fmt::format("{} poses  /  {} objetos",length,recorder->objects()).c_str());
        duration->setString(fmt::format("{:.2f} s",seconds).c_str());
        bounded(status,recorder->status.empty()?"Captura una pose con F6 y vuelve al editor para mover la seleccion.":recorder->status,478);
        loop.text->setString(recorder->loop?"Ruta cerrada":"Ruta abierta");
        easing.text->setString(recorder->easing?"Suave":"Lineal");
        paint(loop,recorder->loop?0x493268:skin::button,skin::bright,recorder->loop);
        paint(easing,recorder->easing?0x493268:skin::button,skin::bright,recorder->easing!=0);
        record.text->setString(length?"Capturar pose":"Iniciar toma");
        ghost.text->setString(recorder->ghostPoses()?"Poses fantasma: si":"Poses fantasma: no");
        paint(ghost,recorder->ghostPoses()?0x493268:skin::button,skin::bright,recorder->ghostPoses());
        curvesButton.text->setString(recorder->curveEditing?"Curvas activas":"Editar curvas");
        paint(curvesButton,recorder->curveEditing?0x493268:skin::button,skin::bright,recorder->curveEditing);
        timelineMode.text->setString(advancedTimeline?"Linea de tiempo":"Lista de poses");
        paint(timelineMode,advancedTimeline?0x493268:skin::button,skin::bright,advancedTimeline);
        auto timelineVisible=advancedTimeline && length>1;
        timelineArt->setVisible(advancedTimeline);
        timelineSlider->setVisible(timelineVisible);
        prevButton.item->setVisible(!advancedTimeline);prevButton.item->setEnabled(!advancedTimeline);
        nextButton.item->setVisible(!advancedTimeline);nextButton.item->setEnabled(!advancedTimeline);
        for (auto& button:keyItems) {button.item->setVisible(!advancedTimeline);button.item->setEnabled(!advancedTimeline);}
        timelineArt->clear();
        if (advancedTimeline && length>1) {
            auto left=279.f,right=493.f,y=157.f;
            timelineArt->drawSegment({left,y},{right,y},1.2f,ccc4f(.43f,.34f,.55f,.9f));
            auto end=std::max(.001,seconds);
            for (std::size_t i=0;i<length;++i) {
                auto x=left+(right-left)*float(recorder->frames[i].at/end);
                timelineArt->drawDot({x,y},i==index?4.1f:2.1f,i==index?ccc4f(.52f,1.f,.82f,1.f):ccc4f(.75f,.64f,.91f,.94f));
            }
            timelineSlider->setValue(float(recorder->frames[index].at/end));
        } else if (advancedTimeline) bounded(status,length<2?"Captura dos o mas poses para usar la linea de tiempo.":recorder->status,478);
        for (std::size_t i=0;i<keyItems.size();++i) {
            auto at=page*keyItems.size()+i;
            auto& button=keyItems[i];
            button.item->setVisible(!advancedTimeline && at<length);
            button.item->setEnabled(!advancedTimeline && at<length);
            if (at>=length) continue;
            auto const& f=recorder->frames[at];
            auto point=center(f.poses);
            auto text=fmt::format("{:02}   {:.2f} s      ({:.0f}, {:.0f})",at+1,f.at,point.x,point.y);
            bounded(button.text,text,215);
            paint(button,at==index?0x493268:skin::button,skin::bright,at==index);
        }
    }
    void pick(CCObject* sender) {
        auto at=page*keyItems.size()+static_cast<std::size_t>(static_cast<CCNode*>(sender)->getTag());
        if (at>=recorder->frames.size()) return;
        index=at;
        recorder->focus(index);
        turns->setString(at && at<=recorder->curves.size()?std::to_string(recorder->curves[at-1].turns):"0");
        segment->setString(fmt::format("{:.3f}",at?recorder->frames[at].at-recorder->frames[at-1].at:0.).c_str());
        refresh();
    }
    void prev(CCObject*) {if(page) --page;refresh();}
    void next(CCObject*) {if((page+1)*keyItems.size()<recorder->frames.size()) ++page;refresh();}
    void toggleTimeline(CCObject*) {
        advancedTimeline=!advancedTimeline;
        Mod::get()->setSavedValue("keyframes-advanced-timeline",advancedTimeline);
        page=0;refresh();
    }
    void seekTimeline(CCObject*) {
        if (recorder->frames.size()<2) return;
        auto end=recorder->frames.back().at;
        auto target=timelineSlider->getValue()*end;
        auto it=std::ranges::min_element(recorder->frames,[&](Frame const& a,Frame const& b) {
            return std::abs(a.at-target)<std::abs(b.at-target);
        });
        index=static_cast<std::size_t>(it-recorder->frames.begin());
        recorder->focus(index);
        turns->setString(index && index<=recorder->curves.size()?std::to_string(recorder->curves[index-1].turns):"0");
        segment->setString(fmt::format("{:.3f}",index?recorder->frames[index].at-recorder->frames[index-1].at:0.).c_str());
        refresh();
    }
    void timing(CCObject*) {
        readSettings();
        if (recorder->physical || !index) recorder->status="Elige una pose intermedia de la grabacion para editar su duracion.";
        else {
            recorder->replaceLength(index,number(segment,recorder->step,.025,20.));
            recorder->status="Duracion actualizada.";
        }
        refresh();
    }
    void capture(CCObject*) {
        readSettings();
        if (recorder->capture()) onClose(nullptr); else refresh();
    }
    void erase(CCObject*) {recorder->removeLast(); if (page && page*keyItems.size()>=recorder->frames.size()) --page;refresh();}
    void clear(CCObject*) {recorder->clear();page=index=0;refresh();}
    void toggleLoop(CCObject*) {recorder->loop=!recorder->loop;recorder->refreshPath();refresh();}
    void toggleEasing(CCObject*) {recorder->easing=recorder->easing?0:1;recorder->refreshPath();refresh();}
    void toggleGhost(CCObject*) {recorder->toggleOnions();refresh();}
    void bendSelection(CCObject*) {onClose(nullptr);tools_ui::open(Tool::ObjectBend);}
    void multitrack(CCObject*) {onClose(nullptr);tools_ui::open(Tool::Multitrack);}
    void editCurves(CCObject*) {
        if (recorder->physical || recorder->frames.size()<2) {recorder->status="Graba al menos dos poses para editar el tramo.";refresh();return;}
        recorder->curveEditing=!recorder->curveEditing;
        if (recorder->curveEditing) focusCurve(CurveOwner::Keyframes);
        recorder->focus(index?index:1);
        if (!recorder->curveEditing) {refresh();return;}
        onClose(nullptr);
        Notification::create("Ctrl + clic divide el tramo. Arrastra el punto dorado o los tiradores verdes.",NotificationIcon::Info,4.f)->show();
    }
    void saveTurns(CCObject*) {
        if (!index || index>recorder->curves.size() || recorder->physical) {
            recorder->status="Selecciona la pose de destino del tramo.";refresh();return;
        }
        recorder->curves[index-1].turns=static_cast<int>(std::lround(number(turns,0.,-12.,12.)));
        recorder->refreshPath();
        recorder->status="Giro actualizado. Las vueltas se suman al giro entre poses.";
        refresh();
    }
    void resetCurve(CCObject*) {
        if (!index || index>recorder->curves.size()) return;
        auto& curve=recorder->curves[index-1];curve.in={};curve.out={};curve.knots.clear();
        recorder->refreshPath();recorder->status="Tramo recto restaurado.";refresh();
    }
    void previewRun(CCObject*) {readSettings();if (recorder->previewAnimation()) onClose(nullptr);else refresh();}
    void generate(CCObject*) {
        readSettings();
        auto out=recorder->publish(number(startOffset,-90.,-2400.,2400.));
        recorder->status=out.error.empty()?fmt::format("{} triggers nativos creados en {} secuencia(s).",out.objects,out.tracks):out.error;
        refresh();
        if (out.error.empty()) {
            auto text=fmt::format("{} triggers creados. Ctrl+Z para deshacer.",out.objects);
            onClose(nullptr);
            Notification::create(text,NotificationIcon::Success,3.f)->show();
        }
    }
    bool init(Recorder* state) {
        recorder=state;
        advancedTimeline=Mod::get()->getSavedValue<bool>("keyframes-advanced-timeline",false);
        if (!surface(W,H,"Keyframe Studio","GRABA POSICION, ROTACION Y ESCALA   /   EXPORTACION NATIVA",skin::mint)) return false;
        help(GuidePage::Animation,Tool::Animation);
        chip("Curvar objetos",W-132,H-33,105,21,menu_selector(AnimationPanel::bendSelection));
        chip("Multipista",W-228,H-33,80,21,menu_selector(AnimationPanel::multitrack));
        skin::round(m_background,12,239,496,33,8,skin::panel,skin::border,.4f);
        curvesButton=chip("",71,255,100,22,menu_selector(AnimationPanel::editCurves));
        chip("Enderezar",164,255,76,21,menu_selector(AnimationPanel::resetCurve));
        label("Vueltas",210,255,8.7f,skin::dim,true);
        turns=input(266,255,42,"0");
        chip("Aplicar",319,255,58,21,menu_selector(AnimationPanel::saveTurns));
        ghost=chip("",424,255,136,22,menu_selector(AnimationPanel::toggleGhost));
        skin::round(m_background,12,50,232,183,9,skin::panel,skin::border,.4f);
        skin::round(m_background,252,50,256,183,9,skin::panel,skin::border,.4f);
        headline=label("",28,218,11.f,skin::bright,true);
        duration=label("",467,217,9.2f,skin::mint);
        timelineMode=chip("",363,218,100,19,menu_selector(AnimationPanel::toggleTimeline));
        label("Paso de captura (s)",25,197,9.1f,skin::dim,true);
        step=input(188,196,62,fmt::format("{:.2f}",recorder->step));
        label("Arranque: desplazamiento X",25,169,8.7f,skin::dim,true);
        startOffset=input(188,167,64,"-90");
        loop=chip("",75,143,95,19,menu_selector(AnimationPanel::toggleLoop));
        easing=chip("",176,143,93,19,menu_selector(AnimationPanel::toggleEasing));
        label("Duracion hacia la pose (s)",25,121,8.6f,skin::dim,true);
        segment=input(185,120,66,fmt::format("{:.3f}",recorder->step));
        chip("Guardar duracion",76,94,103,20,menu_selector(AnimationPanel::timing));
        chip("Borrar toma",187,94,89,20,menu_selector(AnimationPanel::clear));
        record=chip("",124,66,199,24,menu_selector(AnimationPanel::capture));
        primary(record,skin::mint);
        for (std::size_t i=0;i<keyItems.size();++i) {
            auto b=chip("",380,195.f-20.f*float(i),234,18,menu_selector(AnimationPanel::pick));
            b.item->setTag(int(i));
            keyItems[i]=b;
        }
        prevButton=chip("<",276,95,23,16,menu_selector(AnimationPanel::prev));
        chip("Quitar ultima",380,95,115,16,menu_selector(AnimationPanel::erase));
        nextButton=chip(">",485,95,23,16,menu_selector(AnimationPanel::next));
        timelineArt=CCDrawNode::create();m_mainLayer->addChild(timelineArt,1);
        timelineSlider=Slider::create(this,menu_selector(AnimationPanel::seekTimeline),.75f);
        if (!timelineSlider) return false;
        timelineSlider->setPosition({386,157});timelineSlider->setLiveDragging(true);m_mainLayer->addChild(timelineSlider,2);
        timelineArt->setVisible(false);timelineSlider->setVisible(false);
        chip("Ver recorrido",321,66,112,23,menu_selector(AnimationPanel::previewRun));
        primary(chip("Crear triggers",437,66,111,23,menu_selector(AnimationPanel::generate)),skin::mint);
        status=label("",24,25,9.f,skin::dim,true);
        refresh();
        return true;
    }
public:
    static void open() {
        auto state=Recorder::current();
        if (!state) return;
        auto node=new AnimationPanel;
        if (!node->init(state)) {delete node;return;}
        node->autorelease();
        node->setID("akiomae.editor-tools/keyframes");
        node->activate();
    }
};

class PhysicsPanel final : public WorkspacePopup {
    static constexpr float W=500,H=297;
    Recorder* recorder=nullptr;
    std::array<TextInput*,6> fields {};
    Chip floor,solid,ramps,rotation,tip;
    CCLabelTTF* status=nullptr;
    bool hitFloor=true,hitSolid=true,hitRamps=true,spin=true,overhang=false;
    void refresh() {
        auto flag=[](Chip const& button,char const* title,bool on) {
            button.text->setString(fmt::format("{}: {}",title,on?"si":"no").c_str());
            paint(button,on?0x493268:skin::button,on?skin::bright:skin::dim,on);
        };
        flag(floor,"Suelo",hitFloor);flag(solid,"Bloques",hitSolid);
        flag(ramps,"Rampas",hitRamps);flag(rotation,"Giro",spin);
        flag(tip,"Vuelco",overhang);
        bounded(status,recorder->physical && !recorder->status.empty()?recorder->status:
            "Activa Rampas para que la seleccion choque y se deslice por pendientes.",453);
    }
    void toggleFloor(CCObject*) {hitFloor=!hitFloor;refresh();}
    void toggleSolid(CCObject*) {hitSolid=!hitSolid;refresh();}
    void toggleRamps(CCObject*) {hitRamps=!hitRamps;Mod::get()->setSavedValue("physics-ramps",hitRamps);refresh();}
    void toggleSpin(CCObject*) {spin=!spin;Mod::get()->setSavedValue("physics-spin",spin);refresh();}
    void toggleTip(CCObject*) {overhang=!overhang;Mod::get()->setSavedValue("physics-overhang",overhang);refresh();}
    void calculate(bool exportNow) {
        Physics p;
        p.gravity=number(fields[0],980,-6000,6000);
        p.velocityX=number(fields[1],0,-6000,6000);
        p.velocityY=number(fields[2],0,-6000,6000);
        p.bounce=number(fields[3],32,0,95)*.01;
        p.friction=number(fields[4],22,0,100)*.01;
        p.seconds=number(fields[5],3,.1,12);
        p.rotateOnContact=spin;
        p.tipOnEdge=overhang;
        if (!recorder->simulateNow(p,hitFloor,hitSolid,hitRamps)) {
            bounded(status,recorder->status,453);return;
        }
        if (exportNow) {
            auto out=recorder->publish(-90);
            if (!out.error.empty()) {recorder->status=std::move(out.error);refresh();return;}
            Notification::create(fmt::format("{} elementos de fisica creados.",out.objects),NotificationIcon::Success,3.f)->show();
        } else recorder->previewAnimation();
        onClose(nullptr);
    }
    void simulate(CCObject*) {calculate(false);}
    void bakePhysics(CCObject*) {calculate(true);}
    bool init(Recorder* state) {
        recorder=state;
        if (!surface(W,H,"Physics Studio","SIMULACION PRECALCULADA   /   SIN FISICA EXTRA AL PUBLICAR",hues[3])) return false;
        hitRamps=Mod::get()->getSavedValue<bool>("physics-ramps",true);
        spin=Mod::get()->getSavedValue<bool>("physics-spin",true);
        overhang=Mod::get()->getSavedValue<bool>("physics-overhang",false);
        skin::round(m_background,12,45,476,191,9,skin::panel,skin::border,.4f);
        constexpr std::array titles {"Gravedad (u/s2)","Velocidad X (u/s)","Velocidad Y (u/s)","Rebote (%)","Friccion (%)","Duracion (s)"};
        constexpr std::array initial {"980","0","0","32","22","3"};
        for (std::size_t i=0;i<fields.size();++i) {
            auto col=i/3;
            float x=25.f+237.f*float(col),y=215.f-30.f*float(i%3);
            label(titles[i],x,y,9.5f,skin::dim,true);
            fields[i]=input(x+151,y,87,initial[i]);
        }
        floor=chip("",66,118,86,21,menu_selector(PhysicsPanel::toggleFloor));
        solid=chip("",158,118,86,21,menu_selector(PhysicsPanel::toggleSolid));
        ramps=chip("",250,118,86,21,menu_selector(PhysicsPanel::toggleRamps));
        rotation=chip("",342,118,86,21,menu_selector(PhysicsPanel::toggleSpin));
        tip=chip("",434,118,86,21,menu_selector(PhysicsPanel::toggleTip));
        label("Vuelco: deja caer la estructura si su centro de masa queda fuera del apoyo.",25,92,7.8f,skin::dim,true);
        chip("Simular / ver",101,65,145,24,menu_selector(PhysicsPanel::simulate));
        primary(chip("Generar triggers nativos",363,65,206,24,menu_selector(PhysicsPanel::bakePhysics)),hues[3]);
        status=label("",24,25,9.f,skin::dim,true);
        refresh();
        return true;
    }
public:
    static void open() {
        if (auto state=Recorder::current()) {
            auto node=new PhysicsPanel;
            if (!node->init(state)) {delete node;return;}
            node->autorelease();
            node->setID("akiomae.editor-tools/physics");
            node->activate();
        }
    }
};

class PropsPanel final : public WorkspacePopup {
    static constexpr float W=535,H=299;
    static inline bool choosing=false;
    std::array<Chip,5> rows {};
    std::array<Chip,5> modes {};
    std::size_t page=0;
    std::string picked,statusText,confirmRemove;
    std::vector<picker::props::Preset> m_visible;
    CCLabelTTF *status=nullptr,*pages=nullptr;
    TextInput *title=nullptr,*artW=nullptr,*artH=nullptr,*pulse=nullptr,*opacity=nullptr;
    CCLabelTTF* hitHint=nullptr;
    Slider* frameSlider=nullptr;
    CCLabelTTF* frameValue=nullptr;
    Chip place,savePreset,framePrev,frameToggle,frameNext,deletePreset;
    CCSprite* thumbnail=nullptr;
    std::shared_ptr<picker::props::Media> thumbMedia;
    double thumbClock=0.;
    std::size_t thumbIndex=0;
    bool thumbPaused=false;
    Kind mode=Kind::Decoration;
    bool closed=false,referenceOnly=false,decodingVideo=false;

    void gather() {
        m_visible.clear();
        for (auto const& asset:picker::props::Library::get().assets())
            if (asset.listed && referenceOnly==(asset.kind==Kind::Reference)) m_visible.push_back(asset);
    }
    void refresh() {
        gather();
        auto const& assets=m_visible;
        auto total=std::max<std::size_t>(1,(assets.size()+rows.size()-1)/rows.size());
        page=std::min(page,total-1);
        pages->setString(fmt::format("{} / {}",page+1,total).c_str());
        for (std::size_t i=0;i<rows.size();++i) {
            auto at=page*rows.size()+i;
            auto& row=rows[i];
            row.item->setVisible(at<assets.size());
            row.item->setEnabled(at<assets.size());
            if (at>=assets.size()) continue;
            bounded(row.text,assets[at].label.empty()?"Imagen local":assets[at].label,150);
            paint(row,assets[at].id==picked?0x493268:skin::button,skin::bright,assets[at].id==picked);
        }
        for (std::size_t i=0;i<modes.size();++i) if (modes[i].item)
            paint(modes[i],i==unsigned(mode)?0x493268:skin::button,skin::bright,i==unsigned(mode));
        auto exists=!picked.empty();
        place.item->setEnabled(exists);
        savePreset.item->setEnabled(exists);
        deletePreset.item->setEnabled(exists && !decodingVideo);
        auto confirm=exists && confirmRemove==picked;
        deletePreset.text->setString(confirm?"Confirmar borrado":"Eliminar");
        paint(deletePreset,confirm?0x7a3741:skin::button,exists?skin::bright:skin::dim,confirm);
        paint(place,exists?skin::lavender:skin::button,exists?skin::surface:skin::dim);
        for (auto field:{title,artW,artH}) field->setEnabled(exists);
        hitHint->setVisible(mode==Kind::Solid || mode==Kind::Hazard);
        pulse->setEnabled(exists && mode==Kind::Music);
        opacity->setEnabled(exists);
        if (frameValue) frameValue->setString(fmt::format("{}",framesToSample()).c_str());
        bounded(status,statusText.empty()?mode==Kind::Reference?"Referencia privada: se muestra en el editor y no en el gameplay.":"Arte local: los demas solo reciben el objeto nativo, no la imagen.":statusText,494);
    }
    void select(std::string id) {
        confirmRemove.clear();
        if (thumbnail) {thumbnail->removeFromParent();thumbnail=nullptr;}
        unschedule(schedule_selector(PropsPanel::advanceThumb));
        auto& library=picker::props::Library::get();
        auto p=library.lookup(id);
        if (!p) {
            picked.clear();thumbMedia.reset();
            for (auto button:{framePrev.item,frameToggle.item,frameNext.item}) {
                button->setVisible(false);button->setEnabled(false);
            }
            refresh();return;
        }
        picked=std::move(id);mode=referenceOnly?Kind::Reference:p->kind;
        title->setString(p->label.c_str());
        artW->setString(fmt::format("{:.2f}",p->width).c_str());
        artH->setString(fmt::format("{:.2f}",p->height).c_str());
        pulse->setString(fmt::format("{:.0f}",100*p->pulse).c_str());
        opacity->setString(fmt::format("{:.0f}",100*p->opacity).c_str());
        thumbMedia=library.spriteMedia(picked);
        thumbClock=0.;thumbIndex=0;thumbPaused=false;
        if (thumbMedia) {
            thumbnail=CCSprite::createWithTexture(thumbMedia->at());
            if (thumbnail) {
                picker::props::media::straightAlpha(thumbnail);
                auto dim=thumbnail->getContentSize();
                thumbnail->setScale(32.f/std::max({dim.width,dim.height,1.f}));
                thumbnail->setPosition({231,203});
                m_mainLayer->addChild(thumbnail,2);
                if (thumbMedia->animated()) schedule(schedule_selector(PropsPanel::advanceThumb),1.f/40.f);
            }
        }
        auto animated=thumbMedia && thumbMedia->animated();
        for (auto button:{framePrev.item,frameToggle.item,frameNext.item}) {button->setVisible(animated);button->setEnabled(animated);}
        refresh();
    }
    void advanceThumb(float dt) {
        if (!thumbnail || !thumbMedia || thumbPaused) return;
        thumbClock+=std::clamp<double>(dt,0.,.15)*1000.;
        if (auto frame=thumbMedia->at(thumbClock);frame!=thumbnail->getTexture()) {
            thumbnail->setTexture(frame);picker::props::media::straightAlpha(thumbnail);
        }
        auto seek=static_cast<unsigned>(std::fmod(thumbClock,double(thumbMedia->frames.back().endMs)));
        auto frame=std::upper_bound(thumbMedia->frames.begin(),thumbMedia->frames.end(),seek,[](unsigned t,auto const& f){return t<f.endMs;});
        thumbIndex=frame==thumbMedia->frames.end()?0:std::size_t(frame-thumbMedia->frames.begin());
    }
    void frameAt(std::size_t index) {
        if (!thumbnail || !thumbMedia || !thumbMedia->animated()) return;
        thumbPaused=true;thumbIndex=index%thumbMedia->frames.size();
        thumbClock=thumbIndex?thumbMedia->frames[thumbIndex-1].endMs:0.;
        thumbnail->setTexture(thumbMedia->frames[thumbIndex].texture.data());
        picker::props::media::straightAlpha(thumbnail);
        setGlyph(frameToggle,G::Play);
    }
    void prevFrame(CCObject*) {if (thumbMedia && thumbMedia->animated()) frameAt((thumbIndex+thumbMedia->frames.size()-1)%thumbMedia->frames.size());}
    void nextFrame(CCObject*) {if (thumbMedia && thumbMedia->animated()) frameAt((thumbIndex+1)%thumbMedia->frames.size());}
    void toggleFrames(CCObject*) {
        thumbPaused=!thumbPaused;
        setGlyph(frameToggle,thumbPaused?G::Play:G::Pause);
        if (!thumbPaused && thumbMedia && thumbIndex<thumbMedia->frames.size())
            thumbClock=thumbIndex?thumbMedia->frames[thumbIndex-1].endMs:0.;
    }
    std::optional<picker::props::Preset> current() {
        const auto p=picker::props::Library::get().lookup(picked);
        if (!p) return {};
        auto next=*p;
        std::string label(title->getString().c_str());
        if (!label.empty()) next.label=label.substr(0,48);
        next.kind=mode;
        next.width=number(artW,p->width,4,480);next.height=number(artH,p->height,4,480);
        next.pulse=number(pulse,p->pulse*100,0,150)*.01;
        next.opacity=number(opacity,p->opacity*100,5,100)*.01;
        return next;
    }
    unsigned framesToSample() const {
        if (!frameSlider) return 30u;
        return 1u+static_cast<unsigned>(std::lround(std::clamp(frameSlider->getValue(),0.f,1.f)*44.f));
    }
    void frameSlide(CCObject*) {
        if (frameValue) frameValue->setString(fmt::format("{}",framesToSample()).c_str());
    }
    void importFile(CCObject*) {
        if (choosing || decodingVideo) return;
        using namespace geode::utils::file;
        FilePickOptions options;
        options.filters.push_back({"Imagen PNG, JPEG, GIF o video",{"*.png","*.jpg","*.jpeg","*.gif","*.mp4","*.m4v","*.mov","*.avi","*.wmv"}});
        choosing=true;
        async::spawn(pick(PickMode::OpenFile,std::move(options)),[self=Ref(this)](PickResult result) {
            choosing=false;
            if (self->closed || result.isErr()) return;
            auto selected=std::move(result).unwrap();
            if (!selected) return;
            auto source=std::filesystem::path(selected->native());
            auto extension=source.extension().string();
            std::ranges::transform(extension,extension.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
            bool video=extension==".mp4" || extension==".m4v" || extension==".mov" || extension==".avi" || extension==".wmv";
            auto frames=self->framesToSample();
            if (video) {
                self->decodingVideo=picker::props::media::VideoImport::get().start(std::move(source),frames);
                self->statusText=self->decodingVideo?"Decodificando video sin audio...":"Ya hay otro video en proceso.";
                self->refresh();
                if (self->decodingVideo) self->schedule(schedule_selector(PropsPanel::pollVideo),.12f);
                return;
            }
            std::string error;
            std::shared_ptr<picker::props::Media> preview;
            auto id=picker::props::Library::get().import(source,frames,error,preview);
            self->finishImport(std::move(id),std::move(error),preview,false);
        });
    }
    void pollVideo(float) {
        auto result=picker::props::media::VideoImport::get().take();
        if (!result) return;
        unschedule(schedule_selector(PropsPanel::pollVideo));decodingVideo=false;
        if (closed) return;
        std::shared_ptr<picker::props::Media> preview;
        auto id=result->pixels.empty()?std::string{}:picker::props::Library::get().importVideo(result->source,
            std::move(result->pixels),referenceOnly?Kind::Reference:Kind::Decoration,result->error,preview);
        finishImport(std::move(id),std::move(result->error),preview,true);
    }
    void finishImport(std::string id,std::string error,std::shared_ptr<picker::props::Media> const& preview,bool video) {
        if (id.empty() || !preview) {statusText=error.empty()?"No se pudo importar el archivo.":std::move(error);refresh();return;}
        auto& library=picker::props::Library::get();
        if (referenceOnly) if (auto created=library.lookup(id);created && created->kind!=Kind::Reference) {
            auto next=*created;next.kind=Kind::Reference;library.update(next);
        }
        gather();
        auto at=std::ranges::find(m_visible,id,&picker::props::Preset::id);
        if (at!=m_visible.end()) page=std::size_t(at-m_visible.begin())/rows.size();
        statusText=fmt::format("{} importado: {} cuadro(s). Ajusta opacidad y tamano.",video?"Video":"Imagen",preview->frames.size());
        select(std::move(id));
    }
    void row(CCObject* sender) {
        auto const& assets=m_visible;
        auto at=page*rows.size()+static_cast<std::size_t>(static_cast<CCNode*>(sender)->getTag());
        if (at<assets.size()) select(assets[at].id);
    }
    void prev(CCObject*) {if (page) --page;refresh();}
    void next(CCObject*) {++page;refresh();}
    void setKind(CCObject* sender) {mode=static_cast<Kind>(static_cast<CCNode*>(sender)->getTag());refresh();}
    void save(CCObject*) {
        if (auto p=current()) {
            picker::props::Library::get().update(*p);
            picker::props::Overlay::sync(picker::preview::editorLayer());
            statusText="Ajustes guardados para las proximas piezas. Las ya colocadas no cambian.";
            select(p->id);
        }
    }
    void remove(CCObject*) {
        if (picked.empty() || decodingVideo) return;
        auto& library=picker::props::Library::get();
        if (confirmRemove!=picked) {
            confirmRemove=picked;
            auto count=library.usage(picked);
            statusText=count?fmt::format("Confirma para quitarlo de la lista. Se conservaran {} colocaciones.",count):
                "Confirma para borrar definitivamente el archivo local.";
            refresh();return;
        }
        auto id=picked;confirmRemove.clear();
        if (!library.removePreset(id,statusText)) {refresh();return;}
        gather();
        select(m_visible.empty()?std::string{}:m_visible[std::min(m_visible.size()-1,page*rows.size())].id);
    }
    void insert(CCObject*) {
        if (auto p=current()) {
            auto& library=picker::props::Library::get();
            if (!library.place(picker::preview::editorLayer(),*p,statusText)) {refresh();return;}
            onClose(nullptr);
            Notification::create("Objeto local colocado en el centro de la vista.",NotificationIcon::Success,2.4f)->show();
        }
    }
    bool init(Kind initial=Kind::Decoration) {
        mode=initial;
        auto titleText=initial==Kind::Reference?"Assets Reference":"Objetos locales";
        auto subtitle=initial==Kind::Reference?"IMAGENES DE REFERENCIA   /   SOLO VISIBLES EN EL EDITOR":"BIBLIOTECA PRIVADA   /   TEXTURAS SIN SUBIR A INTERNET";
        if (!surface(W,H,titleText,subtitle,hues[4])) return false;
        skin::round(m_background,12,48,174,189,9,skin::panel,skin::border,.4f);
        skin::round(m_background,195,48,328,189,9,skin::panel,skin::border,.4f);
        primary(chip("Importar imagen / GIF / video",99,219,149,23,menu_selector(PropsPanel::importFile)),hues[4]);
        for (std::size_t i=0;i<rows.size();++i) {
            rows[i]=chip("",99,192.f-24.f*float(i),149,20,menu_selector(PropsPanel::row));
            rows[i].item->setTag(int(i));
        }
        chip("<",34,66,26,18,menu_selector(PropsPanel::prev));
        pages=label("",99,66,8.7f);
        chip(">",164,66,26,18,menu_selector(PropsPanel::next));
        skin::round(m_background,203,164,56,58,5,skin::button,skin::border,.5f);
        label("NOMBRE LOCAL",269,219,7.8f,skin::dim,true);
        title=input(388,194,247,"",false);
        for (std::size_t i=0;i<modes.size();++i) {
            if (referenceOnly!=(i==unsigned(Kind::Reference))) continue;
            auto row=i<3?0u:1u;
            auto col=i<3?i:i-3;
            auto x=referenceOnly?354.f:i<3?278.f+82.f*float(col):319.f+82.f*float(col);
            auto y=row && !referenceOnly?130.f:153.f;
            modes[i]=chip(picker::props::name(static_cast<Kind>(i)),x,y,76,19,menu_selector(PropsPanel::setKind));
            modes[i].item->setTag(int(i));
        }
        label("Imagen W / H",204,106,8.6f,skin::dim,true);
        artW=input(312,106,55,"60");artH=input(369,106,55,"60");
        hitHint=label("Colision nativa: ajustada a la imagen",204,80,8.2f,skin::dim,true);
        label("Pulso %",464,124,8.6f);
        pulse=input(465,106,68,"35");
        label("Opacidad %",464,98,8.2f);
        opacity=input(465,80,68,"100");
        label("Cuadros a muestrear",204,64,8.2f,skin::dim,true);
        frameSlider=Slider::create(this,menu_selector(PropsPanel::frameSlide),.30f);
        if (!frameSlider) return false;
        frameSlider->setPosition({318,64});frameSlider->setValue((30.f-1.f)/44.f);
        frameSlider->setLiveDragging(true);m_mainLayer->addChild(frameSlider,1);
        frameValue=label("30",372,64,8.6f,skin::mint);
        framePrev=chip("",210,173,19,17,menu_selector(PropsPanel::prevFrame));
        frameToggle=chip("",234,173,19,17,menu_selector(PropsPanel::toggleFrames));
        frameNext=chip("",258,173,19,17,menu_selector(PropsPanel::nextFrame));
        setGlyph(framePrev,G::Previous);setGlyph(frameToggle,G::Pause);setGlyph(frameNext,G::Next);
        framePrev.item->setVisible(false);frameToggle.item->setVisible(false);frameNext.item->setVisible(false);
        savePreset=chip("Guardar ajustes",289,42,157,21,menu_selector(PropsPanel::save));
        deletePreset=chip("Eliminar",99,42,149,21,menu_selector(PropsPanel::remove));
        place=chip("Colocar objeto",448,42,139,21,menu_selector(PropsPanel::insert));
        status=label("",24,16,8.9f,skin::dim,true);
        gather();
        if (!m_visible.empty()) select(m_visible.front().id);else refresh();
        return true;
    }
    void onExit() override {closed=true;WorkspacePopup::onExit();}
public:
    static void open() {
        auto node=new PropsPanel;
        if (!node->init()) {delete node;return;}
        node->autorelease();
        node->setID("akiomae.editor-tools/props");
        node->activate();
    }
    static void openReference() {
        auto node=new PropsPanel;
        node->referenceOnly=true;
        if (!node->init(Kind::Reference)) {delete node;return;}
        node->autorelease();
        node->setID("akiomae.editor-tools/reference-assets");
        node->activate();
    }
};

#include "AdvancedUi.inl"
#include "ProductionUi.inl"

class PanelAppearanceSettings final : public WorkspacePopup {
    using Part=picker::appearance::Part;
    std::array<Slider*,3> sliders{};
    std::array<CCLabelTTF*,3> amounts{};
    CCDrawNode* demo=nullptr;
    static constexpr std::array parts{Part::Native,Part::Studio,Part::Scrim};
    void refresh(bool syncSliders) {
        namespace config=picker::appearance;
        for (std::size_t i=0;i<parts.size();++i) {
            auto amount=config::get(parts[i]);
            amounts[i]->setString(fmt::format("{}%",amount).c_str());
            if (syncSliders) sliders[i]->setValue(float(amount-(i==2?0:15))/float(i==2?100:85));
        }
        refreshAppearance();
        demo->clear();
        skin::round(demo,274,76,180,145,8,0x244974,0x545a82);
        for (int x=285;x<451;x+=12) demo->drawSegment({float(x),79},{float(x),217},.25f,skin::ink(0x426994));
        for (int y=88;y<220;y+=12) demo->drawSegment({276,float(y)},{452,float(y)},.25f,skin::ink(0x426994));
        skin::round(demo,293,99,142,100,7,0x925737,0xefd39d,.7f,config::get(Part::Native)/100.f);
        skin::round(demo,320,112,86,17,4,0x7baa48,0xc0eca2);
    }
    void changed(CCObject* sender) {
        if (!sender) return;
        auto thumb=static_cast<CCNode*>(sender);
        auto index=thumb->getTag();
        if (index<0 || index>=int(parts.size())) return;
        auto value=sliders[index]->getValue();
        picker::appearance::set(parts[index],int(std::lround((index==2?0.f:15.f)+value*(index==2?100.f:85.f))));
        refresh(false);
    }
    void restoreDefaults(CCObject*) {
        for (auto part:parts) picker::appearance::set(part,100);
        picker::appearance::save();
        refresh(true);
    }
    void onClose(CCObject* sender) override {
        picker::appearance::save();WorkspacePopup::onClose(sender);
    }
    void done(CCObject* sender) {onClose(sender);}
    bool init() override {
        if (!surface(480,284,"Ajustes visuales","OPACIDAD DEL EDITOR  /  FUENTES Y CONTROLES NO CAMBIAN",skin::mint)) return false;
        constexpr std::array labels{"Paneles del juego","Paneles de Editor Tools","Oscurecimiento exterior"};
        for (int i=0;i<3;++i) {
            float y=190.f-52.f*i;
            label(labels[i],25,y+15,10,skin::bright,true);
            amounts[i]=label("",235,y+15,9,skin::mint);
            auto s=Slider::create(this,menu_selector(PanelAppearanceSettings::changed),.9f);
            if (!s) return false;
            s->setPosition({125,y-2});s->setLiveDragging(true);s->getThumb()->setTag(i);
            m_mainLayer->addChild(s,2);sliders[i]=s;
        }
        demo=CCDrawNode::create();m_mainLayer->addChild(demo,1);
        label("VISTA PREVIA DEL PANEL NATIVO",364,179,8.5f,skin::bright)->setZOrder(2);
        label("OK",363,120,9.f,0xffffff)->setZOrder(2);
        chip("Restablecer",79,51,108,21,menu_selector(PanelAppearanceSettings::restoreDefaults));
        primary(chip("Listo",410,51,89,21,menu_selector(PanelAppearanceSettings::done)),skin::mint);
        label("Se guarda al cerrar. Solo cambia el fondo, no los botones ni el nivel.",24,24,8,skin::dim,true);
        refresh(true);return true;
    }
public:
    static void open() {
        auto p=new PanelAppearanceSettings;
        if (!p->init()) {delete p;return;}
        p->autorelease();p->setID("akiomae.editor-tools/panel-appearance");p->activate();
    }
};

class Hub final : public WorkspacePopup {
    struct Row {Chip icon,launch,pin;CCLabelTTF *headline=nullptr,*detail=nullptr;CCDrawNode* backdrop=nullptr;};
    std::array<Row,5> rows{};
    std::array<Chip,4> tabs{};
    int section=0;
    void refresh() {
        constexpr std::array desc {"Toma muestras, guarda colores y aplica RGB o HSV.",
            "Reduce estructuras respetando la forma y las hitboxes.",
            "Captura poses, dibuja curvas y exporta animaciones.",
            "Simula gravedad, rampas y rebotes y hornea el recorrido.",
            "Importa arte privado, GIF, hitboxes y objetos musicales.",
            "Crea anillos, espirales u objetos sobre una curva.",
            "Coloca pulsos y ajusta capturas a tu tempo.",
            "Consulta que eventos se dispararon en la vista previa.",
            "Guarda una animacion y vuelvela a aplicar a otra seleccion.",
            "Deforma una fila de bloques o pinchos con tiradores.",
            "Dibuja una curva con una pieza decorativa y define su densidad.",
            "Importa PNG, JPEG o GIF privado como referencia del editor.",
            "Ajusta en simultaneo el espaciado horizontal y vertical.",
            "Resume tipos, capas, limites, grupos y escala de una seleccion.",
            "Controla la opacidad temporal de cada capa nativa del editor.",
            "Ordena, oculta y ajusta la opacidad de cada referencia.",
            "Convierte una seleccion, PNG o JPEG en decoracion nativa.",
            "Captura siluetas por frame y exporta con Toggle o Alpha.",
            "Explora que triggers activan o modifican cada grupo.",
            "Guarda lugares de trabajo con camara y zoom.",
            "Combina tomas de keyframes y ajusta su inicio.",
            "Sigue triggers y objetos conectados sin hacer playtest."};
        for (std::size_t i=0;i<tabs.size();++i) paint(tabs[i],section==int(i)?0x493268:skin::button,skin::bright,section==int(i));
        std::vector<std::size_t> visibleTools;
        constexpr auto production=static_cast<std::size_t>(Tool::Frames);
        for (std::size_t i=0;i<names.size();++i) if (shown(i) && (section==3)==(i>=production)) visibleTools.push_back(i);
        for (std::size_t i=0;i<rows.size();++i) {
            auto offset=section==3?i:std::size_t(section)*rows.size()+i;
            bool visible=offset<visibleTools.size();
            auto at=visible?visibleTools[offset]:std::size_t(-1);
            auto& row=rows[i];
            row.headline->setVisible(visible);row.detail->setVisible(visible);row.backdrop->setVisible(visible);
            for (auto item:{row.icon.item,row.pin.item,row.launch.item}) {
                item->setVisible(visible);item->setEnabled(visible);item->setTag(visible?int(at):-1);
            }
            if (!visible) continue;
            row.headline->setString(names[at]);row.detail->setString(desc[at]);
            paint(row.icon,0x30223f,skin::bright,true);
            setGlyph(row.icon,toolGlyphs[at],hues[at]);
            auto flag=Mod::get()->getSettingValue<bool>(quick[at]);
            row.pin.text->setString(flag?"Fijado":"Fijar");
            paint(row.pin,flag?0x493268:skin::button,skin::bright,flag);
        }
    }
    void tab(CCObject* sender) {section=static_cast<CCNode*>(sender)->getTag();refresh();}
    void appearance(CCObject*) {onClose(nullptr);PanelAppearanceSettings::open();}
    void choose(CCObject* sender) {
        auto index=static_cast<CCNode*>(sender)->getTag();
        onClose(nullptr);
        openTool(static_cast<Tool>(index));
    }
    void togglePin(CCObject* sender) {
        auto i=static_cast<std::size_t>(static_cast<CCNode*>(sender)->getTag());
        if (i>=quick.size()) return;
        auto mod=Mod::get();
        mod->setSettingValue<bool>(quick[i],!mod->getSettingValue<bool>(quick[i]));
        refresh();
    }
    bool init() override {
        if (!surface(500,327,"Editor Tools","ESTUDIO CREATIVO   /   ATAJOS CONFIGURABLES",skin::lavender)) return false;
        help(GuidePage::Start);
        chip("Ajustes",394,294,67,22,menu_selector(Hub::appearance));
        constexpr std::array labels {"Edicion y animacion","Patrones y guias","Herramientas extra","Produccion"};
        for (std::size_t i=0;i<tabs.size();++i) {
            tabs[i]=chip(labels[i],83.f+111.f*float(i),254,108,23,menu_selector(Hub::tab));
            tabs[i].item->setTag(int(i));
        }
        for (std::size_t i=0;i<rows.size();++i) {
            auto& row=rows[i];
            auto y=217.f-36.f*float(i);
            row.backdrop=CCDrawNode::create();
            m_background->addChild(row.backdrop);
            skin::round(row.backdrop,12,y-16,476,32,7,skin::panel,skin::border,.4f);
            row.icon=chip("",39,y,38,23,menu_selector(Hub::choose));
            row.headline=label("",67,y+5,10.7f,skin::bright,true);
            row.detail=label("",67,y-7,8.1f,skin::dim,true);
            row.launch=chip("Abrir",366,y,61,22,menu_selector(Hub::choose));
            row.pin=chip("",446,y,63,22,menu_selector(Hub::togglePin));
        }
        label("F7: herramientas    /    F6: capturar pose    /    Rueda: zoom con camara libre",24,25,8.5f,skin::dim,true);
        refresh();
        return true;
    }
public:
    static constexpr bool shown(std::size_t i) {
        auto tool=static_cast<Tool>(i);
        return tool!=Tool::Spacing && tool!=Tool::OnionLayers && tool!=Tool::ReferenceLayers;
    }
    static void openTool(Tool which) { tools_ui::open(which); }
    static bool toggle() {
        if (ChildPopup::closeIfOpen()) return true;
        if (PickerPanel::isOpen()) return PickerPanel::toggle();
        if (!picker::preview::editorLayer()) return PickerPanel::toggle();
        auto node=new Hub;
        if (!node->init()) {delete node;return false;}
        node->autorelease();node->setID("akiomae.editor-tools/hub");node->activate();
        return true;
    }
};
void open(Tool tool) {
    switch (tool) {
        case Tool::Picker: PickerPanel::toggle();break;
        case Tool::Optimize: OptimizePanel::open({},{});break;
        case Tool::Animation: AnimationPanel::open();break;
        case Tool::Physics: PhysicsPanel::open();break;
        case Tool::Objects: PropsPanel::open();break;
        case Tool::Patterns: PatternPanel::open();break;
        case Tool::Rhythm: RhythmPanel::open();break;
        case Tool::Inspector: InspectorPanel::open();break;
        case Tool::Templates: TemplatePanel::open();break;
        case Tool::ObjectBend: ObjectCurvePanel::open();break;
        case Tool::CurveGenerator: CurveGeneratorPanel::open();break;
        case Tool::Reference: PropsPanel::openReference();break;
        case Tool::Spacing: SpacingOverlay::toggle();break;
        case Tool::BatchInspector: BatchInspectorPanel::open();break;
        case Tool::OnionLayers: OnionOverlay::toggle();break;
        case Tool::ReferenceLayers: break;
        case Tool::ArtConverter: openArt(false);break;
        case Tool::Frames: FrameStrip::open();break;
        case Tool::TriggerMap: TriggerMapPanel::open();break;
        case Tool::Bookmarks: WorkMarkersPanel::open();break;
        case Tool::Multitrack: MultitrackPanel::open();break;
        case Tool::SelectionInspector: SelectionInspector::open();break;
    }
}
bool toggleHub() {return Hub::toggle();}
}
