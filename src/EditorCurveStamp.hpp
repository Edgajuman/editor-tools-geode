#pragma once

#include "EditorPatterns.hpp"
#include "CurveCanvas.hpp"
#include "EditorGlyphs.hpp"

namespace picker::studio {
class CurveStampDraft final : public CCNode {
    EditorUI* ui=nullptr;
    std::vector<WeakRef<GameObject>> actors;
    std::vector<Pose> originals;
    std::vector<CCNode*> ghosts;
    std::vector<GameObject*> ghostSources;
    Ref<CCNode> view;
    CCDrawNode* guide=nullptr;
    CCMenu* quick=nullptr;
    CCMenuItemSpriteExtra* minusPoint=nullptr;
    Vec a{},b{},dragStart{};
    Curve curve,dragCurve;
    std::optional<CurveHit> grabbed;
    int endpoint=-1;
    bool editing=false,tangent=true,roundCaps=false;
    unsigned quality=70;
    unsigned fillCount=0;
    double thickness=4.;
    std::optional<std::size_t> selectedPoint;
    std::optional<CurveHit> selectedHandle;
    int selectedEnd=-1;
    struct Draft {
        std::vector<WeakRef<GameObject>> actors;
        std::vector<Pose> originals;
        Vec a,b;Curve curve;
        bool tangent,roundCaps;
        unsigned quality,fillCount;
        double thickness;
    };
    std::vector<Draft> parked;

    LevelEditorLayer* layer() const {return ui?ui->m_editorLayer:nullptr;}
    static CCPoint cp(Vec p) {return {float(p.x),float(p.y)};}
    static void fade(CCNode* node) {
        if (!node) return;
        if (auto sprite=typeinfo_cast<CCSprite*>(node)) sprite->setOpacity(78);
        auto children=node->getChildren();
        for (unsigned i=0;children && i<children->count();++i) fade(static_cast<CCNode*>(children->objectAtIndex(i)));
    }
    Vec local(CCPoint p) const {
        auto value=layer()->m_objectLayer->convertToNodeSpace(p);
        return {value.x,value.y};
    }
    double spacing() const {
        auto layerNow=layer();
        double extent=30.;
        if (layerNow) for (auto const& actor:actors) if (auto object=actor.lock();object.data()) {
            auto rect=object->boundingBox();
            extent=std::max(extent,double(std::max(rect.size.width,rect.size.height)));
        }
        return std::clamp(extent*(1.3-.78*quality/100.),8.,160.);
    }
    std::vector<Anchor> anchors() const {
        if (!fillCount) return sampleCurve(a,b,curve,spacing(),tangent);
        return selectedPath(fillCount,tangent);
    }
    struct Brush {double w,h;bool vertical;};
    std::optional<Brush> brush() const {
        if (!tangent || actors.size()!=1 || fillCount) return {};
        auto object=actors.front().lock();
        if (!object.data()) return {};
        auto size=object->getContentSize();
        auto w=double(size.width)*std::abs(object->getScaleX());
        auto h=double(size.height)*std::abs(object->getScaleY());
        if (std::min(w,h)<.1 || !std::isfinite(w+h)) return {};
        return Brush{w,h,h>w*1.4};
    }
    std::vector<RibbonStamp> ribbon(Brush) const {
        auto spans=curveRibbon(a,b,curve,thickness,quality);
        if (roundCaps && !spans.empty()) {
            auto first=spans.front().angle,last=spans.back().angle;
            auto radius=thickness*.5;
            for (unsigned i=0;i<8;++i) {
                auto d0=radius*i/8.,d1=radius*(i+1)/8.,d=(d0+d1)*.5;
                auto width=2.*std::sqrt(std::max(0.,radius*radius-d*d));
                spans.push_back({a-rotate({d,0},first),first,d1-d0+.08,width});
                spans.push_back({b+rotate({d,0},last),last,d1-d0+.08,width});
            }
        }
        return spans;
    }
    Inserted buildRibbon(GameObject* object,Brush dimensions) {
        auto spans=ribbon(dimensions);
        if (spans.empty()) return {0,0,"La curva es demasiado corta o compleja. Baja la calidad o dividela."};
        auto raw=object->getSaveString(layer());
        editor::ObjectRecord record(std::string_view(raw.c_str(),raw.size()));
        auto bias=saveOrigin(object,layer());
        if (!record.valid() || !bias) return {0,0,"No se pudo leer la decoracion seleccionada."};
        std::string native;
        for (auto const& span:spans) {
            auto x=dimensions.vertical?span.thickness:span.length;
            auto y=dimensions.vertical?span.length:span.thickness;
            auto sx=std::clamp(originals.front().sx*x/dimensions.w,.015,30.);
            auto sy=std::clamp(originals.front().sy*y/dimensions.h,.015,30.);
            auto angle=span.angle+(dimensions.vertical?90.:0.);
            auto point=span.center+*bias;
            auto row=record.copyAt(point.x,point.y,angle,false,std::pair{sx,sy});
            if (row.empty()) return {0,0,"Una pieza de la curva quedaria fuera del area del editor."};
            native+=row;
        }
        return insertPattern(layer(),native,static_cast<unsigned>(spans.size()));
    }
    void ensureView() {
        if (view.data() || !layer() || !layer()->m_objectLayer) return;
        view=CCNode::create();
        view->setID("akiomae.editor-tools/stamp-canvas");
        layer()->m_objectLayer->addChild(view.data(),202);
        guide=CCDrawNode::create();
        view->addChild(guide,300);
        quick=CCMenu::create();quick->setPosition({0,0});view->addChild(quick,301);
        using G=glyphs::Icon;
        auto button=[&](int tag,G glyph) {
            auto body=CCNode::create();body->setContentSize({19,19});
            auto art=CCDrawNode::create();body->addChild(art);
            glyphs::rounded(art,{9.5f,9.5f},18,18,4,ccc4f(.14f,.105f,.22f,1),ccc4f(.61f,.5f,.83f,1),.55f);
            glyphs::paint(art,glyph,{9.5f,9.5f},12.f,ccc4f(.94f,.89f,1,1),ccc4f(.57f,.94f,.82f,1));
            auto item=CCMenuItemSpriteExtra::create(body,this,menu_selector(CurveStampDraft::action));
            item->m_scaleMultiplier=.94f;item->setTag(tag);item->setPosition({float(tag-3)*21,0});quick->addChild(item);
            return item;
        };
        button(0,G::Play);button(1,G::Bend);button(2,G::Optimize);
        button(3,G::ZoomOut);button(4,G::ZoomIn);button(5,G::Reference);
        minusPoint=button(6,G::Remove);
        button(7,G::Stop);
        schedule(schedule_selector(CurveStampDraft::placeQuick),1.f/60.f);
    }
    void placeQuick(float) {
        if (!quick) return;
        auto show=editing && active() && layer() && layer()->m_objectLayer && layer()->m_playbackMode==PlaybackMode::Not;
        quick->setVisible(show);
        if (!show) return;
        auto p=selectedPoint && *selectedPoint<curve.knots.size()?knotPoint(a,b,curve.knots[*selectedPoint]):bezier(a,b,curve,.5);
        if (selectedEnd>=0) p=selectedEnd==0?a:b;
        else if (!selectedPoint && selectedHandle) p=curveControlPoint(a,b,curve,*selectedHandle);
        auto canvas=layer()->m_objectLayer;
        minusPoint->setVisible(selectedPoint.has_value());minusPoint->setEnabled(selectedPoint.has_value());
        anchorCurveControls(quick,canvas,cp(p),ui->m_toolbarHeight);
    }
    void action(CCObject* sender) {
        auto tag=static_cast<CCNode*>(sender)->getTag();
        if (tag==0) {
            auto ok=apply();Notification::create(status,ok?NotificationIcon::Success:NotificationIcon::Warning)->show();
        } else if (tag==1) {
            toggleTangent();Notification::create(tangent?"Tangente activada":"Tangente desactivada",NotificationIcon::Info,1.3f)->show();
        } else if (tag==2) {
            setQuality(quality>=100?25:std::min(100u,quality+25));
            Notification::create(fmt::format("Calidad: {}%",quality),NotificationIcon::Info,1.3f)->show();
        } else if (tag==3 || tag==4) {
            thickness=std::clamp(thickness+(tag==4?1.:-1.),1.,40.);paint();
            Notification::create(fmt::format("Grosor: {:g}",thickness),NotificationIcon::Info,1.3f)->show();
        } else if (tag==5) {
            roundCaps=!roundCaps;paint();
            Notification::create(roundCaps?"Puntas redondeadas":"Puntas rectas",NotificationIcon::Info,1.3f)->show();
        } else if (tag==7) {
            setEditing(false);
        } else if (selectedPoint) {
            joinCurve(a,b,curve,*selectedPoint);selectedPoint.reset();selectedHandle.reset();endDrag();paint();
        }
    }
    void paint() {
        ensureView();
        if (!guide) return;
        view->setVisible(editing && active() && layer()->m_playbackMode==PlaybackMode::Not);
        if (!active() || !editing) {guide->clear();placeQuick(0.f);return;}
        guide->clear();
        auto zoom=std::max(.08f,std::abs(layer()->m_objectLayer->getScaleX()));
        auto ink=ccc4f(.43f,1.f,.82f,.96f);
        for (auto const& draft:parked) drawCurve(guide,draft.a,draft.b,draft.curve,zoom,ccc4f(.72f,.62f,.98f,.76f),false);
        placeQuick(0.f);
        if (auto dimensions=brush()) {
            for (auto ghost:ghosts) if (ghost) ghost->removeFromParent();
            ghosts.clear();ghostSources.clear();
            for (auto const& span:ribbon(*dimensions)) {
                auto delta=rotate({span.length*.5,0.},span.angle);
                guide->drawSegment(cp(span.center-delta),cp(span.center+delta),float(span.thickness*.5),
                    ccc4f(.88f,.94f,1.f,.54f));
            }
        }
        drawCurve(guide,a,b,curve,zoom,ink,editing);
        for (auto point:{a,b}) {
            guide->drawDot(cp(point),5.f/zoom,ccc4f(.08f,.07f,.13f,.94f));
            guide->drawDot(cp(point),3.4f/zoom,ccc4f(1.f,.76f,.42f,1.f));
        }
        if (brush()) return;
        auto list=anchors();
        if (fillCount && list.size()>2) {list.erase(list.begin());list.pop_back();}
        std::vector<Ref<GameObject>> held;
        std::vector<GameObject*> selected;
        for (auto const& weak:actors) if (auto current=weak.lock()) {
            selected.push_back(current.data());held.push_back(std::move(current));
        }
        auto perAnchor=std::min<std::size_t>(selected.size(),128);
        auto limit=std::min<std::size_t>(list.size()*perAnchor,128);
        bool stale=ghosts.size()!=limit || ghostSources.size()!=selected.size();
        for (std::size_t i=0;!stale && i<selected.size();++i) stale=ghostSources[i]!=selected[i];
        if (stale) {
            for (auto node:ghosts) if (node) node->removeFromParent();
            ghosts.clear();ghostSources.clear();
            for (auto object:selected) ghostSources.push_back(object);
            for (std::size_t i=0;i<limit;++i) {
                auto ghost=preview::clone({selected[i%perAnchor],{},{}},layer()->m_effectManager);
                if (ghost) {fade(ghost);view->addChild(ghost,static_cast<int>(i));}
                ghosts.push_back(ghost);
            }
        }
        auto origin=std::vector<Pose>{};
        for (auto object:selected) origin.push_back(poseOf(object));
        auto centerPoint=center(origin);
        for (std::size_t i=0;i<ghosts.size() && perAnchor;++i) {
            auto ghost=ghosts[i];
            if (!ghost) continue;
            auto source=selected[i%perAnchor];
            auto const& station=list[i/perAnchor];
            auto p=station.p+rotate(poseOf(source).p-centerPoint,station.angle);
            ghosts[i]->setPosition(cp(p));
            ghosts[i]->setRotation(float(poseOf(source).angle+station.angle));
        }
        if (list.size()*perAnchor>limit) guide->drawDot(cp(list.back().p),2.f/zoom,ccc4f(1.f,.76f,.42f,.9f));
    }
public:
    std::string status;
    static void install(EditorUI* editor) {
        auto node=new CurveStampDraft;
        if (!node->init()) {delete node;return;}
        node->ui=editor;
        node->setID("akiomae.editor-tools/curve-stamp");
        editor->addChild(node);
        node->release();
    }
    static CurveStampDraft* from(LevelEditorLayer* editor) {
        auto node=editor && editor->m_editorUI?editor->m_editorUI->getChildByID("akiomae.editor-tools/curve-stamp"):nullptr;
        return static_cast<CurveStampDraft*>(node);
    }
    bool active() const {return !actors.empty();}
    bool isEditing() const {return editing;}
    std::size_t count() const {
        if (auto dimensions=brush()) return ribbon(*dimensions).size();
        return anchors().size()*actors.size();
    }
    unsigned getQuality() const {return quality;}
    void setQuality(unsigned value) {quality=std::clamp(value,1u,100u);paint();}
    bool alignToCurve() const {return tangent;}
    void toggleTangent() {tangent=!tangent;paint();}
    std::vector<Anchor> selectedPath(unsigned count,bool orient) const {
        if (!active()) return {};
        auto sample=sampleCurve(a,b,curve,8.,false);
        std::vector<Vec> points;
        for (auto const& p:sample) points.push_back(p.p);
        return repeat(points,count,orient,false);
    }
    Draft snapshot() const {return {actors,originals,a,b,curve,tangent,roundCaps,quality,fillCount,thickness};}
    void load(Draft draft) {
        actors=std::move(draft.actors);originals=std::move(draft.originals);
        a=draft.a;b=draft.b;curve=std::move(draft.curve);tangent=draft.tangent;
        roundCaps=draft.roundCaps;quality=draft.quality;fillCount=draft.fillCount;thickness=draft.thickness;
        editing=true;selectedPoint.reset();selectedHandle.reset();selectedEnd=-1;endDrag();
    }
    bool begin(unsigned fill=0) {
        auto editor=layer();
        auto chosen=selection(editor);
        if (!editor || !editor->m_objects || editor->m_playbackMode!=PlaybackMode::Not || chosen.empty() || chosen.size()>500) {
            status="Selecciona hasta 500 objetos decorativos sin hitbox como plantilla.";return false;
        }
        std::vector<Pose> poses;
        for (auto object:chosen) {
            if (object->isTrigger() || object->getType()==GameObjectType::Solid || object->getType()==GameObjectType::Hazard) {
                status="La curva solo copia decoracion sin colision. Quita bloques y peligros de la seleccion.";return false;
            }
            poses.push_back(poseOf(object));
        }
        if (fill && (chosen.size()!=2 || chosen[0]->m_objectID!=chosen[1]->m_objectID ||
            norm(poses[1].p-poses[0].p)<1.)) {
            status="Selecciona dos copias del mismo objeto separadas en el lienzo.";return false;
        }
        if (active() && parked.size()>=15) {status="Hay 16 borradores en el lienzo.";return false;}
        if (active()) parked.push_back(snapshot());
        actors.clear();curve={};selectedPoint.reset();selectedHandle.reset();selectedEnd=-1;endDrag();
        fillCount=fill;a=fill?poses[0].p:center(poses);b=fill?poses[1].p:a+Vec{240.,0.};
        if (fill) {chosen.resize(1);poses.resize(1);tangent=false;}
        for (auto object:chosen) actors.emplace_back(object);
        originals=std::move(poses);
        editing=true;status="Arrastra los extremos o los tiradores verdes para dibujar. La plantilla no cambia.";
        paint();return true;
    }
    void setEditing(bool value) {editing=value&&active();paint();}
    bool beginDrag(CCPoint world,bool shift,bool ctrl) {
        if (!editing || !active() || !layer() || layer()->m_playbackMode!=PlaybackMode::Not) return false;
        auto point=local(world);
        auto radius=10./std::max(.08f,std::abs(layer()->m_objectLayer->getScaleX()));
        for (std::size_t i=0;i<parked.size();++i) {
            auto const& draft=parked[i];
            if (hitCurve(draft.a,draft.b,draft.curve,point,radius,false,true,false) &&
                !hitCurve(a,b,curve,point,radius,true,true,false)) {
                auto next=std::move(parked[i]);parked[i]=snapshot();load(std::move(next));paint();return true;
            }
        }
        if (ctrl) {
            auto hit=hitCurve(a,b,curve,point,radius,shift,!shift,shift);
            if (!hit) return false;
            grabbed.reset();endpoint=-1;
            if (shift?joinCurve(a,b,curve,hit->index):splitCurve(a,b,curve,hit->index,hit->t)) {
                selectedPoint=shift?std::nullopt:std::optional(hit->index);
                selectedHandle.reset();selectedEnd=-1;
                status=fmt::format("{} tramos en la curva.",curve.knots.size()+1);
                paint();
            }
            return true;
        }
        if (norm(point-a)<radius) endpoint=0;
        else if (norm(point-b)<radius) endpoint=1;
        else endpoint=-1;
        if (endpoint<0) {
            grabbed=hitCurve(a,b,curve,point,radius,true,!shift,shift);
            if (!grabbed) return false;
            selectedPoint=grabbed->part==CurvePart::Knot?std::optional(grabbed->index):std::nullopt;
            selectedEnd=-1;selectedHandle=grabbed;
            dragCurve=curve;dragStart=point;
            placeQuick(0.f);
            return true;
        }
        selectedEnd=endpoint;selectedPoint.reset();selectedHandle.reset();
        dragStart=point;placeQuick(0.f);
        return true;
    }
    void drag(CCPoint world) {
        if (!editing || !layer() || !layer()->m_objectLayer) return;
        auto delta=local(world)-dragStart;
        if (endpoint>=0) {
            if (endpoint==0) a=a+delta;else b=b+delta;
            dragStart=local(world);
            paint();return;
        }
        if (grabbed) {curve=dragCurve;dragOnCurve(curve,*grabbed,delta);paint();}
    }
    void endDrag() {grabbed.reset();endpoint=-1;}
    void testing(bool running) {if (view.data()) view->setVisible(!running && editing);endDrag();}
    void refresh() {paint();}
    bool apply() {
        auto editor=layer();
        std::vector<Ref<GameObject>> held;
        std::vector<GameObject*> chosen;
        if (!active() || !editor || !editor->m_objects || editor->m_playbackMode!=PlaybackMode::Not) {
            status="Vuelve a seleccionar la misma plantilla antes de generar.";return false;
        }
        for (std::size_t i=0;i<actors.size();++i) {
            auto old=actors[i].lock();
            if (!old.data() || !editor->m_objects->containsObject(old.data()) || !equal(poseOf(old.data()),originals[i],.04)) {
                status="La plantilla cambio. Vuelve a prepararla para evitar copias incorrectas.";return false;
            }
            chosen.push_back(old.data());held.push_back(std::move(old));
        }
        Inserted result;
        if (auto dimensions=brush()) result=buildRibbon(chosen.front(),*dimensions);
        else {
            auto path=anchors();
            if (fillCount && path.size()>2) {path.erase(path.begin());path.pop_back();}
            if (path.size()<(fillCount?1u:2u) || path.size()*chosen.size()>1800) {
                status="La curva necesita entre 2 y 1.800 objetos. Reduce calidad o la seleccion.";return false;
            }
            result=copyPattern(editor,path,false,chosen);
        }
        if (!result.error.empty()) {status=result.error;return false;}
        status=fmt::format("Curva generada con {} piezas. Ctrl+Z para deshacer.",result.objects);
        paint();return true;
    }
    void clear() {
        if (view.data()) view->removeFromParent();
        unschedule(schedule_selector(CurveStampDraft::placeQuick));
        view=nullptr;guide=nullptr;quick=nullptr;minusPoint=nullptr;parked.clear();ghosts.clear();ghostSources.clear();
        actors.clear();originals.clear();curve={};grabbed.reset();selectedPoint.reset();selectedHandle.reset();endpoint=-1;selectedEnd=-1;editing=false;
    }
    void onExit() override {clear();CCNode::onExit();}
};
}
