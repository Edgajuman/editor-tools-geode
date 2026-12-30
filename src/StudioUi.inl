namespace tools_ui {
using namespace picker::studio;
using picker::props::Kind;
namespace audio=picker::audio;

enum class Tool : int { Picker, Optimize, Animation, Physics, Objects, Patterns, Rhythm, Inspector, Templates, ObjectBend, CurveGenerator, Reference, Spacing, BatchInspector, OnionLayers, ReferenceLayers, ArtConverter, Frames, TriggerMap, Bookmarks, Multitrack, SelectionInspector, Rotate3D, ObjectExchange };
enum class GuidePage : int { Start, Test, Bend, Animation, Patterns, Studio };
constexpr std::array<char const*,24> names {"Color Picker","Optimizador","Keyframes","Fisicas","Objetos locales",
    "Generador de patrones","Marcadores de ritmo","Inspector de triggers","Plantillas","Curvar objetos",
    "Generador de curvas","Assets Reference","Distribuir objetos","Inspeccion por lotes","Capas onion","Capas de referencia","Convertir arte",
    "Frame por Frame","Mapa de triggers","Marcadores de trabajo","Linea de tiempo multipista","Inspector por seleccion","Trigger Rotate 3D","Compartir objetos"};
using G=glyphs::Icon;
constexpr std::array toolGlyphs{G::Dropper,G::Optimize,G::Keyframe,G::Physics,G::Object,G::Pattern,G::Rhythm,
    G::Inspect,G::Template,G::Bend,G::Ribbon,G::Reference,G::PackX,G::Batch,G::Onion,G::Layers,G::Object,
    G::Play,G::Inspect,G::Keyframe,G::Layers,G::Inspect,G::ThreeD,G::Template};
constexpr std::array<char const*,24> quick {"quick-colors","quick-optimize","quick-keyframes","quick-physics","quick-objects",
    "quick-patterns","quick-rhythm","quick-inspector","quick-templates","quick-bend","quick-curve-generator","quick-reference","quick-spacing",
    "quick-batch-inspector","quick-onion-layers","quick-reference-layers","quick-art-converter",
    "quick-frames","quick-trigger-map","quick-work-markers","quick-multitrack","quick-selection-inspector","quick-rotate-3d","quick-object-exchange"};
constexpr std::array<unsigned,24> hues {skin::lavender,0xaabffa,skin::mint,0xf8bd90,0xf2acd6,
    0xd2b4ff,0x7bead0,0xf9bd87,0xaec2ff,0x7fe9c8,0xf6bd75,0xf2acd6,0x95baff,0x7bead0,0x83d9c5,0xeab2de,0xf9af85,
    0xf8ce98,0xa9f8db,0xcbb4ff,0x98d9fa,0xf7b8ed,0xc7a4ff,0x9debe1};
struct QuickControl {char const* id;char const* title;G icon;bool native=false;};
constexpr std::array extraControls{
    QuickControl{"level-preview-play","Playtest de triggers",G::Preview,true}, QuickControl{"level-preview-stop","Detener playtest",G::Stop,true},
    QuickControl{"start-pos-preview","Playtest desde Start Pos",G::Preview,true}, QuickControl{"music-pause","Pausar música",G::Pause,true},
    QuickControl{"camera-lock","Cámara libre",G::Lock}, QuickControl{"camera-zoom-out","Alejar cámara",G::ZoomOut},
    QuickControl{"camera-zoom-in","Acercar cámara",G::ZoomIn}, QuickControl{"capture-pose","Capturar pose",G::Record},
    QuickControl{"trigger-inspector","Inspector en playtest",G::Inspect},
    QuickControl{"group-bundle","Agrupar grupos",G::Layers,true}, QuickControl{"ungroup-bundle","Desagrupar grupos",G::PackY,true},
    QuickControl{"detach-selected-groups","Quitar enlace de la selección",G::Detach,true},
    QuickControl{picker::appearance::triggerProbe,"Probar este trigger",G::Eye,true},
    QuickControl{picker::appearance::triggerCopy,"Copiar valores del trigger",G::Copy,true},
    QuickControl{picker::appearance::triggerPaste,"Pegar valores del trigger",G::Paste,true},
    QuickControl{picker::appearance::triggerReset,"Restablecer valores del trigger",G::Reset,true},
    QuickControl{picker::appearance::frameEye,"Visibilidad de Single Frame",G::Eye},
    QuickControl{picker::appearance::creditsButton,"Editor Tools en pausa",G::Credits,true},
    QuickControl{picker::appearance::updateButton,"Actualización en pausa",G::Update,true}
};
void open(Tool tool);
void openGuide(GuidePage page,std::optional<Tool> back={});
bool toggleHub();
inline bool liveEditor(LevelEditorLayer* level);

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
        item.item->m_animationEnabled=true;
        item.item->m_scaleMultiplier=.94f;
        glyphs::clear(art);
        glyphs::paint(art,icon,{item.w*.5f,item.h*.5f},std::min(item.w,item.h)*.65f,
            ccc4f(.96f,.93f,1.f,1.f),skin::ink(tint));
    }
    void helpTap(CCObject* sender) {
        auto data=static_cast<CCNode*>(sender)->getTag();
        auto page=static_cast<GuidePage>(data/256);
        auto origin=data%256-1;
        onClose(nullptr);
        openGuide(page,origin>=0?std::optional(static_cast<Tool>(origin)):std::nullopt);
    }
    void help(GuidePage page,std::optional<Tool> origin={}) {
        auto guide=chip("?",popupWidth-59.f,popupHeight-33.f,21,22,menu_selector(WorkspacePopup::helpTap));
        paint(guide,0x33264a,skin::lavender,true);
        guide.item->setTag(static_cast<int>(page)*256+(origin?static_cast<int>(*origin)+1:0));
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
#if defined(_WIN32)
        options.filters.push_back({"Imagen PNG, JPEG, GIF o video",{"*.png","*.jpg","*.jpeg","*.gif","*.mp4","*.m4v","*.mov","*.avi","*.wmv"}});
#else
        options.filters.push_back({"Imagen PNG o JPEG",{"*.png","*.jpg","*.jpeg"}});
#endif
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
#if !defined(_WIN32)
            if (video || extension==".gif") {
                self->statusText="En Android puedes importar PNG y JPEG. La importación de GIF y video requiere Windows.";
                self->refresh();return;
            }
#endif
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
        primary(chip(
#if defined(_WIN32)
            "Importar imagen / GIF / video",
#else
            "Importar PNG / JPEG",
#endif
            99,219,149,23,menu_selector(PropsPanel::importFile)),hues[4]);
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

#include "SelectionFilter.inl"
#include "TimelineUi.inl"
#include "AdvancedUi.inl"
#include "ProductionUi.inl"

class BorderAppearance final : public WorkspacePopup {
    static constexpr std::array titles{"Paneles y tarjetas","Botones del mod","Botones de éxito","Controles del lienzo"};
    std::array<Slider*,4> sliders{};
    std::array<Chip,4> swatches{};
    std::array<CCLabelTTF*,4> values{};
    std::array<CCDrawNode*,4> samples{};
    void refresh(unsigned i,bool sync) {
        auto border=picker::appearance::outlines()[i];
        if (sync) sliders[i]->setValue(border.opacity/100.f);
        values[i]->setString(fmt::format("{}%",border.opacity).c_str());
        paint(swatches[i],border.color,0x131024);
        samples[i]->clear();
        skin::round(samples[i],0,0,72,20,4,0x233858,border.color,1.2f,1.f,false,border.opacity/100.f);
    }
    void change(CCObject* sender) {
        auto i=unsigned(static_cast<CCNode*>(sender)->getTag());if (i>=sliders.size()) return;
        auto border=picker::appearance::outlines()[i];border.opacity=int(std::lround(100*sliders[i]->getValue()));
        picker::appearance::setOutline(picker::appearance::Stroke(i),border);refresh(i,false);refreshAppearance();
    }
    void color(CCObject* sender) {
        auto i=unsigned(static_cast<CCNode*>(sender)->getTag());if (i>=sliders.size()) return;
        auto popup=UndoColorPicker::create(picker::editor::native(RGB::fromPacked(picker::appearance::outlines()[i].color)));
        if (!popup) return;
        popup->setCallback([self=WeakRef<BorderAppearance>(this),i](ccColor4B const& col) {
            auto border=picker::appearance::outlines()[i];border.color=RGB{col.r,col.g,col.b}.packed();
            picker::appearance::setOutline(picker::appearance::Stroke(i),border);
            if (auto p=self.lock()) {p->refresh(i,true);p->refreshAppearance();}
        });
        popup->show();
    }
    void reset(CCObject* sender) {
        auto i=unsigned(static_cast<CCNode*>(sender)->getTag());if (i>=sliders.size()) return;
        auto slot=picker::appearance::Stroke(i);
        picker::appearance::setOutline(slot,picker::appearance::defaultOutline(slot));refresh(i,true);refreshAppearance();
    }
    bool init() override {
        if (!surface(450,244,"Bordes","COLOR, OPACIDAD Y RESTABLECIMIENTO POR TIPO",skin::lavender)) return false;
        for (unsigned i=0;i<titles.size();++i) {
            auto y=160.f-i*33.f;
            label(titles[i],22,y,9,skin::bright,true);
            sliders[i]=Slider::create(this,menu_selector(BorderAppearance::change),.46f);
            if (!sliders[i]) return false;
            sliders[i]->setPosition({189,y});sliders[i]->getThumb()->setTag(i);sliders[i]->setLiveDragging(true);m_mainLayer->addChild(sliders[i]);
            values[i]=label("",257,y,8,skin::mint);
            swatches[i]=chip("Color",300,y,47,19,menu_selector(BorderAppearance::color));swatches[i].item->setTag(i);
            samples[i]=CCDrawNode::create();samples[i]->setPosition({329,y-10.f});m_mainLayer->addChild(samples[i]);
            chip("↻",423,y,23,20,menu_selector(BorderAppearance::reset)).item->setTag(i);
            refresh(i,true);
        }
        label("Los botones rápidos tienen su propio borde en Botones rápidos.",22,21,8,skin::dim,true);
        attachEditorMenuHistory(this,[] {
            EditorMenuState state;
            for (auto border:picker::appearance::outlines()) state.insert(state.end(),{double(border.color),double(border.opacity)});
            return state;
        },[this](EditorMenuState const& state) {
            if (state.size()!=sliders.size()*2) return false;
            for (unsigned i=0;i<sliders.size();++i) {
                picker::appearance::setOutline(picker::appearance::Stroke(i),{unsigned(state[i*2]),int(state[i*2+1])});
                refresh(i,true);
            }
            refreshAppearance();return true;
        });
        return true;
    }
public:
    static void open() {auto p=new BorderAppearance;if (!p->init()) {delete p;return;}p->autorelease();p->activate();}
};

class PanelAppearanceSettings final : public WorkspacePopup {
    using Part=picker::appearance::Part;
    std::array<Slider*,6> sliders{};
    std::array<CCLabelTTF*,6> amounts{},titles{};
    std::array<Chip,6> resets{},colors{},toggles{};
    std::array<Chip,3> pages{};
    std::array<CCDrawNode*,6> demos{};
    std::array<CCNode*,6> previews{};
    Chip context;
    unsigned page=0;
    int colorSlot=-1;
    WeakRef<UndoColorPicker> pickerPopup;
    static constexpr std::array parts{Part::Native,Part::Studio,Part::Scrim};
    static constexpr std::array panelNames{"Paneles del juego","Paneles de Editor Tools","Oscurecimiento exterior","Botón normal","Botón de éxito","Tarjetas"};
    static constexpr std::array panelColors{6,0,5,1,2,3};
    static constexpr std::array controlNames{"Playtest de triggers","Detener playtest","Camara libre","Alejar camara","Acercar camara","Pausar musica",
        "Agrupar grupos","Desagrupar grupos","Retirar seleccion","Inspector de triggers","Capturar pose","Barra de opacidad de capas"};
    static constexpr std::array frames{"GJ_playEditorBtn_001.png","GJ_stopEditorBtn_001.png","","","","GJ_pauseEditorBtn_001.png",
        "gj_linkBtn_001.png","gj_linkDisableBtn_001.png","gj_linkDisableBtn_001.png","","",""};
    static constexpr std::array icons{G::Preview,G::Stop,G::Lock,G::ZoomOut,G::ZoomIn,G::Pause,G::Layers,G::PackY,G::Detach,G::Inspect,G::Record,G::Onion};
    unsigned index(unsigned i) const {return (page==2?6u:0u)+i;}
    int colorIndex(unsigned i) const {return !page?panelColors[i]:page==2 && i==5?4:-1;}
    int minimum(unsigned i) const {return page?10:i<2?15:0;}
    void drawSample(unsigned i,int amount) {
        namespace a=picker::appearance;
        auto d=demos[i];glyphs::clear(d);
        auto holder=previews[i];holder->removeAllChildrenWithCleanup(true);
        for (int x=0;x<8;++x) for (int y=0;y<3;++y) {
            CCPoint p[]{{x*10.f,y*7.f},{x*10.f+10,y*7.f},{x*10.f+10,y*7.f+7},{x*10.f,y*7.f+7}};
            d->drawPolygon(p,4,skin::ink((x+y)%2?0x214373:0x2e5788),0,skin::ink(0));
        }
        auto alpha=amount/100.f;
        if (!page) {
            auto rgb=a::colors()[colorIndex(i)];
            if (i==0) {
                auto c=RGB::fromPacked(rgb);auto base=RGB::fromPacked(0x915535);
                rgb=((unsigned(c.r)*base.r/255u)<<16)|((unsigned(c.g)*base.g/255u)<<8)|(unsigned(c.b)*base.b/255u);
            }
            if (i==2) {
                skin::round(d,1,1,78,19,3,rgb,0x657497,.25f,.54f*alpha,false);
                skin::round(d,28,4,24,13,2,a::colors()[0],0x888098,.25f,1.f,false);
            } else {
                skin::round(d,10,2,60,17,4,rgb,i==0?0xffdfaf:skin::border,.55f,alpha,false);
                if (i>=3) d->drawSegment({27,10},{53,10},.6f,skin::ink(i==4?0x213a3a:skin::bright));
            }
            return;
        }
        auto n=index(i);
        if (!a::canvasEnabled()[n]) alpha*=.22f;
        if (n==11) {
            skin::round(d,3,4,74,13,3,a::colors()[4],0x8292bb,.45f,alpha,false);
            d->drawSegment({10,10},{65,10},1,skin::ink(0x81d9ff,alpha));
            d->drawDot({59,10},3.f,skin::ink(0xf5bc60,alpha));return;
        }
        auto sprite=*frames[n]?CCSprite::createWithSpriteFrameName(frames[n]):nullptr;
        if (sprite) {
            auto s=sprite->getContentSize();sprite->setScale(18.f/std::max({1.f,s.width,s.height}));
            sprite->setPosition({40,10.5f});sprite->setOpacity(static_cast<GLubyte>(alpha*255));
            if (n==6) sprite->setColor(ccc3(135,244,173));
            if (n==7) sprite->setColor(ccc3(255,169,127));
            if (n==8) sprite->setColor(ccc3(249,213,119));
            holder->addChild(sprite);
        } else {
            skin::round(d,30,1,20,19,4,a::colors()[1],skin::border,.4f,alpha,false);
            glyphs::paint(d,icons[n],{40,10.5f},12.f,skin::ink(skin::bright,alpha),skin::ink(skin::lavender,alpha));
        }
    }
    void refresh(bool sync=true) {
        namespace config=picker::appearance;
        if (sync) for (unsigned i=0;i<pages.size();++i) paint(pages[i],i==page?0x493268:skin::button,skin::bright,i==page);
        context.text->setString(config::contextMenu()?"Clic derecho: activado":"Clic derecho: desactivado");
        for (unsigned i=0;i<6;++i) {
            auto n=index(i);auto c=colorIndex(i);
            bool opacity=page || i<3;
            int min=minimum(i),amount=page?config::canvasOpacity()[n]:opacity?config::get(parts[i]):100;
            if (sync) {
                titles[i]->setString(page?controlNames[n]:panelNames[i]);
                sliders[i]->setVisible(opacity);amounts[i]->setVisible(opacity);
                sliders[i]->setValue(std::clamp(float(amount-min)/float(100-min),0.f,1.f));
                toggles[i].item->setVisible(page!=0);toggles[i].item->setEnabled(page!=0);
                toggles[i].item->setPositionX(page==2 && i==5?170.f:389.f);
                colors[i].item->setVisible(c>=0);colors[i].item->setEnabled(c>=0);
            }
            amounts[i]->setString(fmt::format("{}%",amount).c_str());
            bool shown=page && config::canvasEnabled()[n];
            toggles[i].text->setString(shown?"Visible":"Oculto");
            paint(toggles[i],shown?0x493268:skin::button,skin::bright,shown);
            if (c>=0) {
                auto col=config::colors()[c];auto rgb=RGB::fromPacked(col);
                paint(colors[i],col,unsigned(rgb.r)*3+unsigned(rgb.g)*6+rgb.b>1350?0x171420:0xffffff,true);
            }
            paint(resets[i],skin::button,skin::bright);
            if (sync || !page) drawSample(i,amount);
        }
        refreshAppearance();
        m_background->clear();
        skin::round(m_background,12,295,536,43,9,skin::panel,skin::border);
        for (unsigned i=0;i<6;++i) skin::round(m_background,12,83.f+(5-i)*30.f,536,27,6,skin::panel,skin::border,.25f);
    }
    void changed(CCObject* sender) {
        if (!sender) return;
        auto i=static_cast<CCNode*>(sender)->getTag();
        if (i<0 || i>=6 || !sliders[i]->isVisible()) return;
        int min=minimum(i);
        int amount=int(std::lround(min+sliders[i]->getValue()*(100-min)));
        if (page==0 && i<3) picker::appearance::set(parts[i],amount);
        else if (page) picker::appearance::setCanvasOpacity(index(i),amount);
        refresh(false);
        if (page) drawSample(unsigned(i),amount);
    }
    void watchColor(float) {
        if (colorSlot<0) return;
        auto picker=pickerPopup.lock();
        if (!picker || !picker->isRunning()) {colorSlot=-1;return;}
        if (!picker->canPreview()) return;
        auto c=picker->preview();auto rgb=RGB{c.r,c.g,c.b}.packed();
        if (picker::appearance::colors()[colorSlot]!=rgb) {picker::appearance::setColor(colorSlot,rgb);refresh();}
    }
    void chooseColor(CCObject* s) {
        auto i=static_cast<unsigned>(static_cast<CCNode*>(s)->getTag());
        if (i>=colors.size() || colorSlot>=0) return;
        auto c=colorIndex(i);if (c<0) return;
        auto original=picker::editor::native(RGB::fromPacked(picker::appearance::colors()[c]));
        auto popup=UndoColorPicker::create(original);if (!popup) return;
        colorSlot=c;pickerPopup=WeakRef<UndoColorPicker>(popup);
        popup->setCallback([self=WeakRef<PanelAppearanceSettings>(this),c](ccColor4B const& color) {
            picker::appearance::setColor(c,RGB{color.r,color.g,color.b}.packed());
            if (auto p=self.lock()) {p->colorSlot=-1;p->refresh();}
        });
        popup->show();
    }
    void resetRow(CCObject* sender) {
        auto i=static_cast<CCNode*>(sender)->getTag();
        if (page==0 && i<3) picker::appearance::set(parts[i],100);
        if (auto c=colorIndex(i);c>=0) picker::appearance::setColor(c,picker::appearance::defaultColors[c]);
        if (page) {picker::appearance::setCanvasEnabled(index(i),true);picker::appearance::setCanvasOpacity(index(i),100);}
        refresh();
    }
    void toggleRow(CCObject* s) {
        auto i=static_cast<unsigned>(static_cast<CCNode*>(s)->getTag());
        if (!page || i>=toggles.size()) return;
        auto j=index(i);picker::appearance::setCanvasEnabled(j,!picker::appearance::canvasEnabled()[j]);refresh();
    }
    void selectPage(CCObject* s) {page=static_cast<unsigned>(static_cast<CCNode*>(s)->getTag());refresh();}
    void toggleContext(CCObject*) {picker::appearance::toggleContextMenu();refresh();}
    void onClose(CCObject* sender) override {
        picker::appearance::save();WorkspacePopup::onClose(sender);
    }
    void done(CCObject* sender) {onClose(sender);}
    void editBorders(CCObject* sender) {onClose(sender);BorderAppearance::open();}
    bool init() override {
        if (!surface(560,350,"Ajustes de Editor Tools","PANELES, COLORES Y CONTROLES   /   VISTA PREVIA EN DIRECTO",skin::mint)) return false;
        constexpr std::array tabs{"Paneles y colores","Controles I","Controles II"};
        for (unsigned i=0;i<pages.size();++i) {
            pages[i]=chip(tabs[i],67.f+114.f*i,276,106,22,menu_selector(PanelAppearanceSettings::selectPage));pages[i].item->setTag(i);
        }
        context=chip("",455,276,158,22,menu_selector(PanelAppearanceSettings::toggleContext));
        for (int i=0;i<6;++i) {
            float y=246.f-30.f*i;
            titles[i]=label("",22,y,9.f,skin::bright,true);
            amounts[i]=label("",339,y,8,skin::mint);
            auto s=Slider::create(this,menu_selector(PanelAppearanceSettings::changed),.55f);
            if (!s) return false;
            s->setPosition({256,y});s->setLiveDragging(true);s->getThumb()->setTag(i);
            m_mainLayer->addChild(s,2);sliders[i]=s;
            resets[i]=chip("↻",531,y,23,19,menu_selector(PanelAppearanceSettings::resetRow));resets[i].item->setTag(i);
            colors[i]=chip("Color",389,y,61,19,menu_selector(PanelAppearanceSettings::chooseColor));colors[i].item->setTag(i);
            toggles[i]=chip("",389,y,61,19,menu_selector(PanelAppearanceSettings::toggleRow));toggles[i].item->setTag(i);
            demos[i]=CCDrawNode::create();demos[i]->setPosition({432,y-10.5f});m_mainLayer->addChild(demos[i],2);
            previews[i]=CCNode::create();demos[i]->addChild(previews[i],1);
        }
        primary(chip("Listo",492,25,86,21,menu_selector(PanelAppearanceSettings::done)),skin::mint);
        chip("Bordes",401,25,76,21,menu_selector(PanelAppearanceSettings::editBorders));
        label("Cada fila se guarda por separado. ↻ restaura solo esa fila.",24,26,8,skin::dim,true);
        refresh();schedule(schedule_selector(PanelAppearanceSettings::watchColor),.05f);
        attachEditorMenuHistory(this,[] {
            namespace a=picker::appearance;
            EditorMenuState state;
            for (auto slot:parts) state.push_back(a::get(slot));
            for (auto color:a::colors()) state.push_back(color);
            for (std::size_t i=0;i<a::controls.size();++i)
                state.insert(state.end(),{double(a::canvasOpacity()[i]),double(a::canvasEnabled()[i])});
            return state;
        },[this](EditorMenuState const& state) {
            namespace a=picker::appearance;
            if (state.size()!=parts.size()+a::colors().size()+2*a::controls.size()) return false;
            std::size_t n=0;
            for (auto slot:parts) a::set(slot,int(state[n++]));
            for (std::size_t i=0;i<a::colors().size();++i) {
                auto value=unsigned(state[n++]);if (value!=a::colors()[i]) a::setColor(i,value);
            }
            for (std::size_t i=0;i<a::controls.size();++i) {
                auto amount=int(state[n++]);auto visible=bool(state[n++]);
                if (visible!=a::canvasEnabled()[i]) a::setCanvasEnabled(i,visible);
                if (amount!=a::canvasOpacity()[i]) a::setCanvasOpacity(i,amount);
            }
            refresh();return true;
        });
        return true;
    }
public:
    static void open() {
        auto p=new PanelAppearanceSettings;
        if (!p->init()) {delete p;return;}
        p->autorelease();p->setID("akiomae.editor-tools/panel-appearance");p->activate();
    }
};

#include "EditorShortcuts.inl"

class DockAppearance final : public WorkspacePopup {
    static constexpr auto home=picker::appearance::dockHome;
    int index=-1;
    CCDrawNode* demo=nullptr;
    CCLabelTTF *caption=nullptr,*amount=nullptr;
    Slider *opacity=nullptr,*borderOpacity=nullptr;
    CCLabelTTF* borderAmount=nullptr;
    Chip background,icon,border,visibility;
    std::array<Chip,4> filters{};
    unsigned filter=0;
    static constexpr int count=int(names.size()+extraControls.size())+1;
    static constexpr std::array filterBounds{
        -1,int(names.size()),int(names.size())+12,int(names.size())+16,count-1};
    static QuickControl controlAt(int i) {
        if (i<0) return {home,"Abrir Editor Tools",G::Workspace};
        if (i<int(names.size())) return {quick[i],names[i],toolGlyphs[i]};
        return extraControls[i-int(names.size())];
    }
    QuickControl choice() const {return controlAt(index);}
    std::string_view id() const {return choice().id;}
    void refresh(bool slider=true) {
        auto style=picker::appearance::dockStyle(id());
        auto alpha=style.visible?style.opacity/100.f:.2f;
        auto control=choice();
        glyphs::clear(demo);
        skin::round(demo,0,0,120,57,9,0x305483,0x58749b,.6f,1.f,false);
        auto fill=control.native && style.background==picker::appearance::DockStyle{}.background?0x557047u:style.background;
        glyphs::rounded(demo,{60,28.5f},39,39,8,skin::ink(fill,alpha),skin::ink(style.border,style.borderOpacity/100.f),.65f);
        glyphs::paint(demo,control.icon,{60,28.5f},24,
            skin::ink(style.ink,alpha),skin::ink(style.ink,alpha));
        bounded(caption,control.title,235);
        visibility.text->setString(style.visible?"Visible":"Oculto");
        paint(visibility,style.visible?0x284742:skin::button,skin::bright,style.visible);
        amount->setString(fmt::format("{}%",style.opacity).c_str());
        borderAmount->setString(fmt::format("{}%",style.borderOpacity).c_str());
        for (unsigned i=0;i<filters.size();++i)
            paint(filters[i],i==filter?0x493268:skin::button,skin::bright,i==filter);
        paint(background,style.background,0xffffff,true);paint(icon,style.ink,0x131024,true);
        paint(border,style.border,0x131024,true);
        if (slider) {opacity->setValue((style.opacity-10)/90.f);borderOpacity->setValue(style.borderOpacity/100.f);}
    }
    void borderChanged(CCObject*) {
        auto style=picker::appearance::dockStyle(id());style.borderOpacity=int(std::lround(100*borderOpacity->getValue()));
        picker::appearance::setDockStyle(id(),style);refresh(false);
    }
    void choose(CCObject* sender) {
        auto step=static_cast<CCNode*>(sender)->getTag();
        auto from=filterBounds[filter],to=filterBounds[filter+1],span=to-from;
        index=from+(index-from+step+span)%span;
        refresh();
    }
    void selectFilter(CCObject* sender) {
        filter=static_cast<unsigned>(static_cast<CCNode*>(sender)->getTag());
        if (filter>=filters.size()) filter=0;
        index=filterBounds[filter];refresh();
    }
    void toggleVisible(CCObject*) {
        auto style=picker::appearance::dockStyle(id());style.visible=!style.visible;
        picker::appearance::setDockStyle(id(),style);refresh();
    }
    void changed(CCObject*) {
        auto style=picker::appearance::dockStyle(id());
        style.opacity=10+int(std::lround(90*opacity->getValue()));
        picker::appearance::setDockStyle(id(),style);refresh(false);
    }
    void reset(CCObject*) {picker::appearance::setDockStyle(id(),{});refresh();}
    void color(CCObject* sender) {
        auto which=static_cast<CCNode*>(sender)->getTag();
        auto style=picker::appearance::dockStyle(id());
        auto target=std::string(id());
        auto p=UndoColorPicker::create(picker::editor::native(RGB::fromPacked(which==1?style.ink:which==2?style.border:style.background)));
        if (!p) return;
        p->setCallback([self=WeakRef<DockAppearance>(this),which,target=std::move(target)](ccColor4B const& c) {
            if (auto panel=self.lock()) {
                auto s=picker::appearance::dockStyle(target);
                (which==1?s.ink:which==2?s.border:s.background)=RGB{c.r,c.g,c.b}.packed();
                picker::appearance::setDockStyle(target,s);panel->refresh();
            }
        });
        p->show();
    }
    bool init() override {
        if (!surface(365,292,"Botones rápidos","COLORES, BORDES Y VISIBILIDAD POR BOTÓN",skin::mint)) return false;
        constexpr std::array groups{"Accesos","Lienzo","Triggers","Pausa / Frames"};
        for (unsigned i=0;i<filters.size();++i) {
            filters[i]=chip(groups[i],51.f+i*87.f,219,81,21,menu_selector(DockAppearance::selectFilter));
            filters[i].item->setTag(int(i));
        }
        chip("‹",33,188,23,22,menu_selector(DockAppearance::choose)).item->setTag(-1);
        chip("›",332,188,23,22,menu_selector(DockAppearance::choose)).item->setTag(1);
        caption=label("",182,188,12,skin::bright);
        demo=CCDrawNode::create();demo->setPosition({122,117});m_mainLayer->addChild(demo,1);
        label("Opacidad",24,93,9,skin::dim,true);
        label("Opacidad borde",24,64,9,skin::dim,true);
        opacity=Slider::create(this,menu_selector(DockAppearance::changed),.75f);
        borderOpacity=Slider::create(this,menu_selector(DockAppearance::borderChanged),.75f);
        if (!opacity || !borderOpacity) return false;
        opacity->setPosition({182,93});opacity->setLiveDragging(true);m_mainLayer->addChild(opacity,2);
        borderOpacity->setPosition({182,64});borderOpacity->setLiveDragging(true);m_mainLayer->addChild(borderOpacity,2);
        amount=label("",323,93,9,skin::mint);borderAmount=label("",323,64,9,skin::mint);
        background=chip("Fondo",48,27,57,21,menu_selector(DockAppearance::color));background.item->setTag(0);
        icon=chip("Icono",111,27,57,21,menu_selector(DockAppearance::color));icon.item->setTag(1);
        border=chip("Borde",174,27,57,21,menu_selector(DockAppearance::color));border.item->setTag(2);
        visibility=chip("Visible",241,27,61,21,menu_selector(DockAppearance::toggleVisible));
        chip("Restaurar",313,27,70,21,menu_selector(DockAppearance::reset));
        refresh();
        attachEditorMenuHistory(this,[revision=std::optional<unsigned>{},cached=EditorMenuState{}]() mutable {
            namespace a=picker::appearance;
            if (revision==a::dockRevision) return cached;
            cached.clear();cached.reserve(6*count);revision=a::dockRevision;
            for (int j=-1;j<count-1;++j) {
                auto s=a::dockStyle(controlAt(j).id);
                cached.insert(cached.end(),{double(s.background),double(s.ink),double(s.opacity),double(s.border),double(s.borderOpacity),double(s.visible)});
            }
            return cached;
        },[this](EditorMenuState const& state) {
            namespace a=picker::appearance;
            if (state.size()!=6*count) return false;
            std::size_t i=0;
            for (int j=-1;j<count-1;++j,i+=6) {
                auto key=controlAt(j).id;
                auto want=a::DockStyle{unsigned(state[i]),unsigned(state[i+1]),int(state[i+2]),unsigned(state[i+3]),int(state[i+4]),bool(state[i+5])};
                if (a::dockStyle(key)!=want) a::setDockStyle(key,want);
            }
            refresh();return true;
        });
        return true;
    }
public:
    static void open() {
        auto p=new DockAppearance;
        if (!p->init()) {delete p;return;}
        p->autorelease();p->activate();
    }
};

class IconSettings final : public WorkspacePopup {
    std::array<Chip,picker::appearance::iconNames.size()> choices{};
    Chip checks,popups;
    void refresh() {
        namespace a=picker::appearance;
        for (unsigned i=0;i<choices.size();++i)
            paint(choices[i],a::iconStyle()==int(i)?0x493268:skin::button,skin::bright,a::iconStyle()==int(i));
        checks.text->setString(a::checkForUpdates()?"Buscar actualizaciones: sí":"Buscar actualizaciones: no");
        popups.text->setString(a::updatePopups()?"Aviso al entrar: sí":"Aviso al entrar: no");
    }
    void choose(CCObject* sender) {
        picker::appearance::setIconStyle(static_cast<CCNode*>(sender)->getTag());refresh();
    }
    void toggle(CCObject* sender) {
        namespace a=picker::appearance;
        auto search=static_cast<CCNode*>(sender)->getTag()==0;
        auto& option=search?a::checkForUpdates():a::updatePopups();option=!option;
        Mod::get()->setSavedValue(search?"check-release-updates":"show-release-popups",option);refresh();
    }
    bool init() override {
        if (!surface(536,252,"Iconos","CINCO DISEÑOS  /  VISTA PREVIA A TAMAÑO DE BOTÓN",skin::mint)) return false;
        constexpr auto labels=picker::appearance::iconNames;
        constexpr std::array palette{0xc7a9ffu,0x8fdcefu,0x98efd2u,0xf5c799u,0x9ab6ffu};
        constexpr std::array examples{G::Eye,G::ThreeD,G::Copy};
        for (unsigned i=0;i<labels.size();++i) {
            auto x=62.f+103.f*i;
            skin::round(m_background,x-46,77,92,103,9,skin::panel,skin::border,.45f);
            auto draw=CCDrawNode::create();m_mainLayer->addChild(draw);
            draw->drawSegment({x-24,173},{x+24,173},.7f,skin::ink(palette[i],.80f));
            for (unsigned k=0;k<examples.size();++k) {
                CCPoint slot{x-28.f+28.f*k,142};
                glyphs::rounded(draw,slot,24,27,5,skin::ink(0x242037),skin::ink(palette[i],.28f),.45f);
                glyphs::paint(draw,examples[k],slot,17,skin::ink(skin::bright),skin::ink(palette[i]),int(i));
            }
            choices[i]=chip(labels[i],x,100,80,23,menu_selector(IconSettings::choose));
            choices[i].item->setTag(int(i));
        }
        checks=chip("",189,52,182,22,menu_selector(IconSettings::toggle));checks.item->setTag(0);
        popups=chip("",375,52,173,22,menu_selector(IconSettings::toggle));popups.item->setTag(1);
        label("El botón de pausa sigue disponible si solo ocultas el aviso.",25,25,8.2f,skin::dim,true);
        refresh();return true;
    }
public:
    static void open() {auto p=new IconSettings;if (!p->init()) {delete p;return;}p->autorelease();p->activate();}
};

class ObjectExchangePanel final : public WorkspacePopup {
    void importObjects(CCObject*) {onClose(nullptr);exchange::importPreset(LevelEditorLayer::get());}
    void exportObjects(CCObject*) {onClose(nullptr);exchange::exportSelection(LevelEditorLayer::get());}
    bool init() override {
        if (!surface(364,180,"Compartir objetos","EXPORTA SELECCIONES   /   IMPORTA A LA PALETA NATIVA",skin::mint)) return false;
        label("Selecciona los objetos y sus triggers antes de exportar.",22,104,9.4f,skin::bright,true);
        label("Los fondos, canciones y archivos externos del nivel no se incluyen.",22,84,8.6f,skin::dim,true);
        chip("Exportar .gdobj",100,47,143,25,menu_selector(ObjectExchangePanel::exportObjects));
        primary(chip("Importar .gdobj",264,47,143,25,menu_selector(ObjectExchangePanel::importObjects)),skin::mint);
        return true;
    }
public:
    static void open() {
        auto p=new ObjectExchangePanel;
        if (!p->init()) {delete p;return;}
        p->autorelease();p->setID("akiomae.editor-tools/object-exchange");p->activate();
    }
};

class Hub final : public WorkspacePopup {
    struct Row {Chip icon,launch,pin,key;CCLabelTTF *headline=nullptr,*detail=nullptr;CCDrawNode* backdrop=nullptr;};
    std::array<Row,6> rows{};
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
            "Sigue triggers y objetos conectados sin hacer playtest.",
            "Proyecta giros 2.5D, extruye formas o importa una malla 3D.",
            "Comparte una seleccion como .gdobj y anadela a la paleta nativa."};
        for (std::size_t i=0;i<tabs.size();++i) paint(tabs[i],section==int(i)?0x493268:skin::button,skin::bright,section==int(i));
        std::vector<std::size_t> visibleTools;
        constexpr auto production=static_cast<std::size_t>(Tool::Frames);
        for (std::size_t i=0;i<names.size();++i) if (shown(i) && (section==3)==(i>=production && i!=std::size_t(Tool::ObjectExchange))) visibleTools.push_back(i);
        for (std::size_t i=0;i<rows.size();++i) {
            auto offset=section==3?i:std::size_t(section)*rows.size()+i;
            bool visible=offset<visibleTools.size();
            auto at=visible?visibleTools[offset]:std::size_t(-1);
            auto& row=rows[i];
            row.headline->setVisible(visible);row.detail->setVisible(visible);row.backdrop->setVisible(visible);
            for (auto item:{row.icon.item,row.pin.item,row.launch.item,row.key.item}) {
                item->setVisible(visible);item->setEnabled(visible);item->setTag(visible?int(at):-1);
            }
            if (!visible) continue;
            row.headline->setString(names[at]);row.detail->setString(desc[at]);
            paint(row.icon,0x30223f,skin::bright,true);
            setGlyph(row.icon,toolGlyphs[at],hues[at]);
            auto flag=Mod::get()->getSettingValue<bool>(quick[at]);
            row.pin.text->setString(flag?"Fijado":"Fijar");
            paint(row.pin,flag?0x493268:skin::button,skin::bright,flag);
            auto assigned=shortcuts::assignments().contains(int(at));
            paint(row.key,assigned?0x493268:skin::button,skin::bright,assigned);
            row.key.text->setString("⚙");
        }
    }
    void tab(CCObject* sender) {section=static_cast<CCNode*>(sender)->getTag();refresh();}
    void appearance(CCObject*) {onClose(nullptr);PanelAppearanceSettings::open();}
    void dockStyle(CCObject*) {onClose(nullptr);DockAppearance::open();}
    void nativeKeys(CCObject*) {onClose(nullptr);shortcuts::NativeShortcutList::open();}
    void icons(CCObject*) {onClose(nullptr);IconSettings::open();}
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
    void assign(CCObject* sender) {
        auto id=static_cast<CCNode*>(sender)->getTag(),tab=section;
        Ref<Hub> keep(this);
        onClose(nullptr);
        shortcuts::Capture::open(id,[tab]{Hub::showSection(tab);});
    }
    bool init() override {
        if (!surface(500,327,"Editor Tools","ESTUDIO CREATIVO   /   ATAJOS CONFIGURABLES",skin::lavender)) return false;
        help(GuidePage::Start);
        chip("Ajustes",260,262,62,20,menu_selector(Hub::appearance));
        chip("Iconos",328,262,59,20,menu_selector(Hub::icons));
        chip("Botones rápidos",162,262,110,20,menu_selector(Hub::dockStyle));
        chip("Atajos nativos",61,262,86,20,menu_selector(Hub::nativeKeys));
        constexpr std::array labels {"Edicion y animacion","Patrones y guias","Herramientas extra","Produccion"};
        for (std::size_t i=0;i<tabs.size();++i) {
            tabs[i]=chip(labels[i],83.f+111.f*float(i),235,108,21,menu_selector(Hub::tab));
            tabs[i].item->setTag(int(i));
        }
        for (std::size_t i=0;i<rows.size();++i) {
            auto& row=rows[i];
            auto y=205.f-25.5f*float(i);
            row.backdrop=CCDrawNode::create();
            m_background->addChild(row.backdrop);
            skin::round(row.backdrop,12,y-12.5f,476,25,6,skin::panel,skin::border,.4f);
            row.icon=chip("",39,y,38,21,menu_selector(Hub::choose));
            row.headline=label("",67,y+4,10.2f,skin::bright,true);
            row.detail=label("",67,y-5,7.6f,skin::dim,true);
            row.launch=chip("Abrir",350,y,55,20,menu_selector(Hub::choose));
            row.pin=chip("",412,y,57,20,menu_selector(Hub::togglePin));
            row.key=chip("⚙",465,y,23,20,menu_selector(Hub::assign));
        }
        label("F7: herramientas    /    F6: capturar pose    /    Rueda: zoom con camara libre",24,25,8.5f,skin::dim,true);
        refresh();
        return true;
    }
public:
    static constexpr bool shown(std::size_t i) {
        return i<names.size() && static_cast<Tool>(i)!=Tool::ReferenceLayers;
    }
    static void openTool(Tool which) { tools_ui::open(which); }
    static bool toggle() {
        if (ChildPopup::closeIfOpen()) return true;
        if (PickerPanel::isOpen()) return PickerPanel::toggle();
        if (!picker::preview::editorLayer()) return PickerPanel::toggle();
        return showSection(0);
    }
    static bool showSection(int tab) {
        if (!picker::preview::editorLayer()) return false;
        auto node=new Hub;
        node->section=tab;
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
        case Tool::Rotate3D: Trigger3DPanel::open();break;
        case Tool::ObjectExchange: ObjectExchangePanel::open();break;
    }
}
bool toggleHub() {return Hub::toggle();}
}
