#pragma once

#include "NativeTimeline.hpp"
#include "ObjectCurve.hpp"
#include "CurveCanvas.hpp"

namespace picker::studio {
class ObjectCurveDraft final : public CCNode {
    EditorUI* ui=nullptr;
    std::vector<WeakRef<GameObject>> actors;
    std::vector<Pose> original;
    std::optional<ObjectLine> line;
    Curve curve;
    Ref<CCNode> view;
    CCDrawNode* guide=nullptr;
    std::vector<CCNode*> art;
    Vec dragOrigin{};
    Curve originalCurve;
    std::optional<CurveHit> grabbed;
    bool editing=false;

    LevelEditorLayer* layer() const {return ui?ui->m_editorLayer:nullptr;}
    static CCPoint point(Vec p) {return {float(p.x),float(p.y)};}
    Vec local(CCPoint p) const {
        auto value=layer()->m_objectLayer->convertToNodeSpace(p);
        return {value.x,value.y};
    }
    void ensureArt() {
        if (view.data() || !layer() || !layer()->m_objectLayer || !line) return;
        view=CCNode::create();
        layer()->m_objectLayer->addChild(view.data(),202);
        guide=CCDrawNode::create();
        view->addChild(guide,300);
        art.clear();
        auto max=std::min<std::size_t>(actors.size(),160);
        for (std::size_t i=0;i<max;++i) {
            auto actor=actors[i].lock();
            auto image=actor.data()?preview::clone({actor.data(),{},{}},layer()->m_effectManager):nullptr;
            if (image) view->addChild(image,int(i));
            art.push_back(image);
        }
    }
    void paint() {
        ensureArt();
        if (!guide || !line) return;
        guide->clear();
        auto zoom=std::max(.08f,std::abs(layer()->m_objectLayer->getScaleX()));
        auto ink=ccc4f(.40f,1.f,.82f,.95f);
        guide->drawSegment(point(line->a),point(line->b),.48f/zoom,ccc4f(.67f,.52f,1.f,.42f));
        drawCurve(guide,line->a,line->b,curve,zoom,ink,editing);
        for (auto p:{line->a,line->b}) guide->drawDot(point(p),3.2f/zoom,ink);
        auto poses=bendObjects(original,*line,curve,orient,even);
        for (std::size_t i=0;i<art.size() && i<poses.size();++i) if (auto image=art[i]) {
            image->setPosition(point(poses[i].p));
            image->setRotation(float(poses[i].angle));
        }
        for (std::size_t i=art.size();i<poses.size();++i) guide->drawDot(point(poses[i].p),1.6f/zoom,ink);
    }
public:
    bool orient=false,even=true;
    std::string note;
    static void install(EditorUI* editor) {
        auto node=new ObjectCurveDraft;
        if (!node->init()) {delete node;return;}
        node->ui=editor;
        node->setID("akiomae.editor-tools/object-curve");
        editor->addChild(node);
        node->release();
    }
    static ObjectCurveDraft* from(LevelEditorLayer* editor) {
        auto node=editor && editor->m_editorUI?editor->m_editorUI->getChildByID("akiomae.editor-tools/object-curve"):nullptr;
        return static_cast<ObjectCurveDraft*>(node);
    }
    bool active() const {return line.has_value();}
    std::size_t count() const {return actors.size();}
    std::size_t segments() const {return curve.knots.size()+1;}
    bool begin() {
        auto editor=layer();
        if (!editor || editor->m_playbackMode!=PlaybackMode::Not) {note="Deten la prueba antes de curvar los objetos.";return false;}
        auto selected=selection(editor);
        if (selected.size()<2 || selected.size()>1200) {
            note="Selecciona entre 2 y 1.200 bloques, pinchos o piezas de decoracion.";return false;
        }
        std::vector<Pose> source;
        for (auto obj:selected) source.push_back(poseOf(obj));
        auto baseline=fitObjectLine(source);
        if (!baseline) {note="Para dibujar la guia, separa al menos dos objetos de la seleccion.";return false;}
        clear();
        original=std::move(source);
        for (auto obj:selected) actors.emplace_back(obj);
        line=baseline;editing=true;
        paint();
        note="Ctrl + clic divide la linea. Arrastra un punto dorado o un tirador verde.";
        return true;
    }
    void setEditing(bool value) {editing=value && active();paint();}
    bool beginDrag(CCPoint world,bool shift,bool ctrl) {
        auto editor=layer();
        if (!editing || !line || !editor || editor->m_playbackMode!=PlaybackMode::Not || !editor->m_objectLayer) return false;
        auto p=local(world);
        auto radius=9./std::max(.08f,std::abs(editor->m_objectLayer->getScaleX()));
        grabbed.reset();
        if (ctrl) {
            auto at=hitCurve(line->a,line->b,curve,p,radius,shift,!shift,shift);
            if (!at) return false;
            auto ok=shift?joinCurve(line->a,line->b,curve,at->index):splitCurve(line->a,line->b,curve,at->index,at->t);
            if (ok) {
                note=fmt::format("{} tramos. Los puntos dorados separan la curva.",segments());
                paint();
            } else {
                note="Elige un lugar separado de los extremos. Maximo: 24 divisiones.";
                Notification::create(note,NotificationIcon::Info,2.1f)->show();
            }
            return true;
        }
        grabbed=hitCurve(line->a,line->b,curve,p,radius,true,!shift,shift);
        if (!grabbed) return false;
        dragOrigin=p;originalCurve=curve;
        return true;
    }
    void drag(CCPoint world) {
        if (!grabbed || !line || !layer() || !layer()->m_objectLayer) return;
        curve=originalCurve;
        dragOnCurve(curve,*grabbed,local(world)-dragOrigin);
        paint();
    }
    void endDrag() {grabbed.reset();}
    void resetCurve() {grabbed.reset();curve={};note="Linea recta restaurada.";paint();}
    void refresh() {paint();}
    void testing(bool active) {
        if (view.data()) view->setVisible(!active);
        grabbed.reset();
    }
    bool apply() {
        auto editor=layer();
        if (!line || !editor || !editor->m_objects || editor->m_playbackMode!=PlaybackMode::Not) {
            note="Prepara una seleccion antes de aplicar la curva.";return false;
        }
        auto poses=bendObjects(original,*line,curve,orient,even);
        if (poses.size()!=actors.size() || std::ranges::any_of(poses,[](auto const& pose){return !valid(pose);})) {
            note="La curva deja piezas fuera de la zona del editor.";return false;
        }
        std::vector<Ref<GameObject>> refs;
        auto objects=CCArray::create();
        bool changed=false;
        for (std::size_t i=0;i<actors.size();++i) {
            auto obj=actors[i].lock();
            if (!obj.data() || !editor->m_objects->containsObject(obj.data()) || !equal(poseOf(obj.data()),original[i],.04)) {
                note="La seleccion original cambio. Vuelve a preparar la linea.";return false;
            }
            changed|=!equal(poses[i],original[i],.04);
            objects->addObject(obj.data());
            refs.push_back(std::move(obj));
        }
        if (!changed) {note="Arrastra un tirador para cambiar la linea antes de aplicar.";return false;}
        ui->deselectAll();
        ui->selectObjects(objects,true);
        ui->createUndoObject(UndoCommand::Transform,true);
        for (std::size_t i=0;i<refs.size();++i) {
            auto obj=refs[i].data();
            editor->removeObjectFromSection(obj);
            obj->setPosition(point(poses[i].p));
            if (orient) {
                auto skew=obj->getRotationY()-obj->getRotationX();
                obj->setRotation(float(poses[i].angle));
                if (std::abs(skew)>.001f) obj->setRotationY(float(poses[i].angle)+skew);
            }
            obj->m_isDirty=true;obj->setObjectRectDirty(true);
            editor->addToSection(obj);
        }
        auto count=refs.size();
        clear();
        editor->updateVisibility(0.f);
        note=fmt::format("Curva aplicada a {} objetos. Ctrl+Z para deshacer.",count);
        return true;
    }
    void clear() {
        if (view.data()) view->removeFromParent();
        view=nullptr;guide=nullptr;art.clear();actors.clear();original.clear();
        line.reset();curve={};originalCurve={};editing=false;grabbed.reset();
    }
    void onExit() override {clear();CCNode::onExit();}
};
}
