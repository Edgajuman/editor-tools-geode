#pragma once

#include "NativeTimeline.hpp"
#include "ObjectCurve.hpp"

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
    Vec dragOrigin{},initialIn{},initialOut{};
    bool editing=false;
    int handle=-1;

    LevelEditorLayer* layer() const {return ui?ui->m_editorLayer:nullptr;}
    static CCPoint point(Vec p) {return {float(p.x),float(p.y)};}
    Vec local(CCPoint p) const {
        auto value=layer()->m_objectLayer->convertToNodeSpace(p);
        return {value.x,value.y};
    }
    std::array<Vec,2> anchors() const {
        return {lerp(line->a,line->b,1./3.)+curve.out,lerp(line->a,line->b,2./3.)+curve.in};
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
        auto shadow=ccc4f(.08f,.07f,.13f,.9f);
        auto prev=line->a;
        guide->drawSegment(point(line->a),point(line->b),.48f/zoom,ccc4f(.67f,.52f,1.f,.42f));
        for (int i=1;i<=48;++i) {
            auto p=bezier(line->a,line->b,curve,i/48.);
            guide->drawSegment(point(prev),point(p),1.6f/zoom,shadow);
            guide->drawSegment(point(prev),point(p),.75f/zoom,ink);
            prev=p;
        }
        auto ends=std::array{line->a,line->b};
        auto hands=anchors();
        for (int i=0;i<2;++i) {
            guide->drawSegment(point(ends[i]),point(hands[i]),.44f/zoom,ink);
            guide->drawDot(point(ends[i]),3.8f/zoom,shadow);
            guide->drawDot(point(ends[i]),2.5f/zoom,ink);
            guide->drawDot(point(hands[i]),5.f/zoom,shadow);
            guide->drawDot(point(hands[i]),3.3f/zoom,ink);
        }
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
        node->setID("akiomae.color-picker/object-curve");
        editor->addChild(node);
        node->release();
    }
    static ObjectCurveDraft* from(LevelEditorLayer* editor) {
        auto node=editor && editor->m_editorUI?editor->m_editorUI->getChildByID("akiomae.color-picker/object-curve"):nullptr;
        return static_cast<ObjectCurveDraft*>(node);
    }
    bool active() const {return line.has_value();}
    std::size_t count() const {return actors.size();}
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
        note="Arrastra los tiradores o usa Mayus + arrastrar sobre la linea.";
        return true;
    }
    void setEditing(bool value) {editing=value && active();paint();}
    bool beginDrag(CCPoint world,bool shift) {
        auto editor=layer();
        if (!editing || !line || !editor || editor->m_playbackMode!=PlaybackMode::Not || !editor->m_objectLayer) return false;
        auto p=local(world);
        auto radius=9./std::max(.08f,std::abs(editor->m_objectLayer->getScaleX()));
        auto hands=anchors();
        auto a=norm(p-hands[0]),b=norm(p-hands[1]);
        handle=-1;
        if (std::min(a,b)<radius) handle=a<b?1:2;
        else if (shift) {
            auto previous=line->a;
            for (int i=1;i<=24;++i) {
                auto next=bezier(line->a,line->b,curve,i/24.);
                if (distanceToSegment(p,previous,next)<radius) {handle=0;break;}
                previous=next;
            }
        }
        if (handle<0) return false;
        dragOrigin=p;initialIn=curve.in;initialOut=curve.out;
        return true;
    }
    void drag(CCPoint world) {
        if (handle<0 || !line || !layer() || !layer()->m_objectLayer) return;
        auto delta=local(world)-dragOrigin;
        delta={std::clamp(delta.x,-50000.,50000.),std::clamp(delta.y,-50000.,50000.)};
        if (handle!=2) curve.out=initialOut+delta*(handle?1.:4./3.);
        if (handle!=1) curve.in=initialIn+delta*(handle?1.:4./3.);
        paint();
    }
    void endDrag() {handle=-1;}
    void resetCurve() {curve={};paint();}
    void refresh() {paint();}
    void testing(bool active) {
        if (view.data()) view->setVisible(!active);
        handle=-1;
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
        line.reset();curve={};editing=false;handle=-1;
    }
    void onExit() override {clear();CCNode::onExit();}
};
}
