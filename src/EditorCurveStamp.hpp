#pragma once

#include "EditorPatterns.hpp"
#include "CurveCanvas.hpp"

namespace picker::studio {
class CurveStampDraft final : public CCNode {
    EditorUI* ui=nullptr;
    std::vector<WeakRef<GameObject>> actors;
    std::vector<Pose> originals;
    std::vector<CCNode*> ghosts;
    std::vector<GameObject*> ghostSources;
    Ref<CCNode> view;
    CCDrawNode* guide=nullptr;
    Vec a{},b{},dragStart{};
    Curve curve,dragCurve;
    std::optional<CurveHit> grabbed;
    int endpoint=-1;
    bool editing=false,tangent=true;
    unsigned quality=70;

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
    std::vector<Anchor> anchors() const {return sampleCurve(a,b,curve,spacing(),tangent);}
    struct Brush {double w,h;bool vertical;};
    std::optional<Brush> brush() const {
        if (!tangent || actors.size()!=1) return {};
        auto object=actors.front().lock();
        if (!object.data()) return {};
        auto size=object->getContentSize();
        auto w=double(size.width)*std::abs(object->getScaleX());
        auto h=double(size.height)*std::abs(object->getScaleY());
        if (std::min(w,h)<.1 || !std::isfinite(w+h)) return {};
        return Brush{w,h,h>w*1.4};
    }
    std::vector<RibbonStamp> ribbon(Brush dimensions) const {
        auto native=dimensions.vertical?dimensions.w:dimensions.h;
        auto thickness=std::min(native,std::clamp(native*.20,2.,6.));
        return curveRibbon(a,b,curve,thickness,quality);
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
        layer()->m_objectLayer->addChild(view.data(),202);
        guide=CCDrawNode::create();
        view->addChild(guide,300);
    }
    void paint() {
        ensureView();
        if (!guide) return;
        if (!active()) {guide->clear();return;}
        guide->clear();
        auto zoom=std::max(.08f,std::abs(layer()->m_objectLayer->getScaleX()));
        auto ink=ccc4f(.43f,1.f,.82f,.96f);
        if (auto dimensions=brush()) {
            for (auto ghost:ghosts) ghost->removeFromParent();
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
        std::vector<Ref<GameObject>> held;
        std::vector<GameObject*> selected;
        for (auto const& weak:actors) if (auto current=weak.lock()) {
            selected.push_back(current.data());held.push_back(std::move(current));
        }
        auto limit=std::min<std::size_t>(list.size(),96);
        bool stale=ghosts.size()!=limit || ghostSources.size()!=selected.size();
        for (std::size_t i=0;!stale && i<selected.size();++i) stale=ghostSources[i]!=selected[i];
        if (stale) {
            for (auto node:ghosts) if (node) node->removeFromParent();
            ghosts.clear();ghostSources.clear();
            for (auto object:selected) ghostSources.push_back(object);
            for (std::size_t i=0;i<limit && !selected.empty();++i) {
                auto ghost=preview::clone({selected[i%selected.size()],{},{}},layer()->m_effectManager);
                if (!ghost) continue;
                fade(ghost);
                view->addChild(ghost,static_cast<int>(i));
                ghosts.push_back(ghost);
            }
        }
        auto origin=std::vector<Pose>{};
        for (auto object:selected) origin.push_back(poseOf(object));
        auto centerPoint=center(origin);
        for (std::size_t i=0;i<ghosts.size() && i<list.size() && !selected.empty();++i) {
            auto source=selected[i%selected.size()];
            auto p=list[i].p+rotate(poseOf(source).p-centerPoint,list[i].angle);
            ghosts[i]->setPosition(cp(p));
            ghosts[i]->setRotation(float(poseOf(source).angle+list[i].angle));
        }
        if (list.size()>limit) guide->drawDot(cp(list.back().p),2.f/zoom,ccc4f(1.f,.76f,.42f,.9f));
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
    bool begin() {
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
        clear();
        for (auto object:chosen) actors.emplace_back(object);
        originals=std::move(poses);
        a=center(originals);b=a+Vec{240.,0.};
        editing=true;status="Arrastra los extremos o los tiradores verdes para dibujar. La plantilla no cambia.";
        paint();return true;
    }
    void setEditing(bool value) {editing=value&&active();paint();}
    bool beginDrag(CCPoint world,bool shift,bool ctrl) {
        if (!editing || !active() || !layer() || layer()->m_playbackMode!=PlaybackMode::Not) return false;
        auto point=local(world);
        auto radius=10./std::max(.08f,std::abs(layer()->m_objectLayer->getScaleX()));
        if (ctrl) {
            auto hit=hitCurve(a,b,curve,point,radius,shift,!shift,shift);
            if (!hit) return false;
            grabbed.reset();endpoint=-1;
            if (shift?joinCurve(a,b,curve,hit->index):splitCurve(a,b,curve,hit->index,hit->t)) {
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
            dragCurve=curve;dragStart=point;
            return true;
        }
        dragStart=point;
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
    void testing(bool running) {if (view.data()) view->setVisible(!running);endDrag();}
    void refresh() {paint();}
    bool apply() {
        auto editor=layer();
        auto chosen=selection(editor);
        if (!active() || !editor || editor->m_playbackMode!=PlaybackMode::Not || chosen.size()!=actors.size()) {
            status="Vuelve a seleccionar la misma plantilla antes de generar.";return false;
        }
        for (std::size_t i=0;i<chosen.size();++i) {
            auto old=actors[i].lock();
            if (!old.data() || old.data()!=chosen[i] || !equal(poseOf(chosen[i]),originals[i],.04)) {
                status="La plantilla cambio. Vuelve a prepararla para evitar copias incorrectas.";return false;
            }
        }
        Inserted result;
        if (auto dimensions=brush()) result=buildRibbon(chosen.front(),*dimensions);
        else {
            auto path=anchors();
            if (path.size()<2 || path.size()*chosen.size()>1800) {
                status="La curva necesita entre 2 y 1.800 objetos. Reduce calidad o la seleccion.";return false;
            }
            result=copyPattern(editor,path,false);
        }
        if (!result.error.empty()) {status=result.error;return false;}
        status=fmt::format("Curva generada con {} piezas. Ctrl+Z para deshacer.",result.objects);
        clear();return true;
    }
    void clear() {
        if (view.data()) view->removeFromParent();
        view=nullptr;guide=nullptr;ghosts.clear();ghostSources.clear();actors.clear();originals.clear();curve={};grabbed.reset();endpoint=-1;editing=false;
    }
    void onExit() override {clear();CCNode::onExit();}
};
}
