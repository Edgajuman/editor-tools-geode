#pragma once

#include "NativeTimeline.hpp"
#include "MotionCraft.hpp"

namespace picker::studio {
class Recorder final : public CCNode {
    struct Ghost { CCNode* node=nullptr; float sx=1,sy=1; };
    EditorUI* m_ui=nullptr;
    std::vector<WeakRef<GameObject>> m_actors;
    Ref<CCDrawNode> m_path;
    Ref<CCNode> m_ghostLayer;
    Ref<CCNode> m_poseLayer;
    std::vector<Ghost> m_ghosts;
    std::vector<Frame> m_rendered;
    std::size_t m_focused=0;
    int m_curve=-1,m_handle=0;
    Vec m_dragStart{},m_dragIn{},m_dragOut{};
    double m_playhead=0.;
    bool m_playing=false;

    void paint() {
        if (!m_path.data()) return;
        m_path->clear();
        auto base=ccc4f(.76f,.60f,1.f,.9f);
        auto end=ccc4f(.50f,1.f,.8f,1.f);
        auto shade=ccc4f(.09f,.07f,.15f,.95f);
        auto resolved=expand(frames,curves,easing==1,loop);
        for (std::size_t i=1;i<resolved.size();++i) {
            auto a=center(resolved[i-1].poses),b=center(resolved[i].poses);
            m_path->drawSegment({float(a.x),float(a.y)},{float(b.x),float(b.y)},1.55f,shade);
            m_path->drawSegment({float(a.x),float(a.y)},{float(b.x),float(b.y)},.78f,base);
        }
        for (std::size_t i=0;i<frames.size();++i) {
            auto point=center(frames[i].poses);
            CCPoint p{float(point.x),float(point.y)};
            m_path->drawDot(p,5.8f,shade);
            m_path->drawDot(p,4.f,i==m_focused?end:base);
        }
        if (curveEditing && !physical) for (std::size_t i=0;i<curves.size() && i+1<frames.size();++i) {
            if (i+1!=m_focused && norm(curves[i].in)+norm(curves[i].out)<.1) continue;
            auto a=center(frames[i].poses),b=center(frames[i+1].poses);
            auto handles=std::array{lerp(a,b,1./3.)+curves[i].out,lerp(a,b,2./3.)+curves[i].in};
            std::array<Vec,2> edges{a,b};
            for (int j=0;j<2;++j) {
                CCPoint p{float(handles[j].x),float(handles[j].y)};
                m_path->drawSegment(p,{float(edges[j].x),float(edges[j].y)},.48f,end);
                m_path->drawDot(p,2.5f,end);
            }
        }
    }
    bool mount() {
        auto editor=layer();
        if (!editor || !editor->m_objectLayer) return false;
        if (!m_path.data()) {
            m_path=CCDrawNode::create();
            m_path->setID("akiomae.color-picker/timeline-markers");
            editor->m_objectLayer->addChild(m_path.data(),200);
        }
        return true;
    }
    void stopGhosts() {
        m_playing=false;
        m_ghosts.clear();
        if (m_ghostLayer.data()) m_ghostLayer->removeFromParent();
        m_ghostLayer=nullptr;
        m_rendered.clear();
        unschedule(schedule_selector(Recorder::tick));
    }
    void tick(float dt) {
        if (!m_playing || !layer() || layer()->m_playbackMode==PlaybackMode::Playing || m_rendered.size()<2) { stopGhosts(); return; }
        m_playhead+=std::clamp<double>(dt,0.,.15);
        auto last=m_rendered.back().at;
        if (loop && m_playhead>last) m_playhead=std::fmod(m_playhead,last);
        auto it=std::upper_bound(m_rendered.begin(),m_rendered.end(),m_playhead,[](double t,Frame const& f){return t<f.at;});
        auto const& a=it==m_rendered.begin()?m_rendered.front():*(it-1);
        auto const& b=it==m_rendered.end()?m_rendered.back():*it;
        auto blend=b.at>a.at?std::clamp((m_playhead-a.at)/(b.at-a.at),0.,1.):0.;
        for (std::size_t i=0;i<m_ghosts.size();++i) {
            auto const& ghost=m_ghosts[i];
            if (!ghost.node) continue;
            auto pose=continuousMix(a.poses[i],b.poses[i],blend);
            ghost.node->setPosition({float(pose.p.x),float(pose.p.y)});
            ghost.node->setRotation(float(pose.angle));
            ghost.node->setScaleX(ghost.sx*float(pose.sx));
            ghost.node->setScaleY(ghost.sy*float(pose.sy));
        }
        if (m_playhead>last+.7) stopGhosts();
    }
    static void tint(CCNode* node,ccColor3B color) {
        if (auto sprite=typeinfo_cast<CCSprite*>(node)) {
            sprite->setColor(color);
            sprite->setOpacity(static_cast<GLubyte>(std::min<int>(sprite->getOpacity(),100)));
        }
        auto children=node->getChildren();
        for (unsigned i=0;children && i<children->count();++i) tint(static_cast<CCNode*>(children->objectAtIndex(i)),color);
    }
    void clearOnions() {
        if (m_poseLayer.data()) m_poseLayer->removeFromParent();
        m_poseLayer=nullptr;
    }
    void onions() {
        clearOnions();
        if (!ghostPoses() || frames.size()<2 || !mount() || layer()->m_playbackMode!=PlaybackMode::Not) return;
        auto items=locked();
        if (items.empty()) return;
        m_poseLayer=CCNode::create();
        layer()->m_objectLayer->addChild(m_poseLayer.data(),190);
        auto at=std::min(m_focused,frames.size()-1);
        for (int side:{-1,1}) {
            auto index=static_cast<int>(at)+side;
            if (index<0 || static_cast<std::size_t>(index)>=frames.size()) continue;
            for (std::size_t i=0;i<std::min<std::size_t>(items.size(),64);++i) {
                auto obj=items[i].data();
                auto node=preview::clone({obj,{},{}},layer()->m_effectManager);
                if (!node) continue;
                auto from=poseOf(obj),to=frames[static_cast<std::size_t>(index)].poses[i];
                if (!valid(from)) continue;
                node->setPosition({float(to.p.x),float(to.p.y)});
                node->setRotation(float(to.angle));
                node->setScaleX(node->getScaleX()*float(to.sx/from.sx));
                node->setScaleY(node->getScaleY()*float(to.sy/from.sy));
                tint(node,side<0?ccc3(106,234,211):ccc3(236,151,249));
                m_poseLayer->addChild(node,int(i));
            }
        }
    }
public:
    static constexpr unsigned frameLimit=150,actorLimit=350;
    std::vector<Frame> frames;
    std::vector<Curve> curves;
    std::string status;
    double step=.45;
    bool loop=false,physical=false,curveEditing=false;
    int easing=0;
    static Recorder* install(EditorUI* ui) {
        auto node=new Recorder;
        if (!node->init()) {delete node;return nullptr;}
        node->m_ui=ui;
        node->setID("akiomae.color-picker/recorder");
        ui->addChild(node);
        node->release();
        return node;
    }
    LevelEditorLayer* layer() const { return m_ui?m_ui->m_editorLayer:nullptr; }
    static Recorder* from(LevelEditorLayer* layer) {
        auto ui=layer?layer->m_editorUI:nullptr;
        return ui?static_cast<Recorder*>(ui->getChildByID("akiomae.color-picker/recorder")):nullptr;
    }
    static Recorder* current() {return from(LevelEditorLayer::get());}
    bool active() const { return !frames.empty(); }
    bool playing() const { return m_playing; }
    bool ghostPoses() const {return Mod::get()->getSavedValue<bool>("ghost-poses",false);}
    void toggleOnions() {Mod::get()->setSavedValue("ghost-poses",!ghostPoses());onions();}
    void setTesting(bool testing) {
        if (m_path.data()) m_path->setVisible(!testing);
        if (testing) {stopGhosts();clearOnions();}
        else onions();
    }
    void focus(std::size_t at) {m_focused=at;paint();onions();}
    void refreshPath() {paint();onions();}
    std::vector<Frame> resolved(bool close=false) const {return expand(frames,curves,easing==1,close && loop);}
    bool beginCurve(CCPoint world) {
        if (!curveEditing || physical || !mount() || layer()->m_playbackMode!=PlaybackMode::Not || frames.size()<2) return false;
        auto node=layer()->m_objectLayer;
        auto local=node->convertToNodeSpace(world);
        Vec point{local.x,local.y};
        auto radius=10./std::max(.08f,std::abs(node->getScaleX()));
        m_curve=-1;m_handle=0;
        double best=radius;
        for (std::size_t i=0;i<curves.size();++i) {
            auto a=center(frames[i].poses),b=center(frames[i+1].poses);
            auto const& curve=curves[i];
            if (i+1==m_focused || norm(curve.in)+norm(curve.out)>.1) {
                auto h1=norm(point-(lerp(a,b,1./3.)+curve.out));
                auto h2=norm(point-(lerp(a,b,2./3.)+curve.in));
                if (std::min(h1,h2)<best) {best=std::min(h1,h2);m_curve=int(i);m_handle=h1<h2?1:2;}
            }
            if (m_handle) continue;
            auto last=a;
            for (int j=1;j<=24;++j) {
                auto next=bezier(a,b,curve,j/24.);
                auto distance=distanceToSegment(point,last,next);
                if (distance<best) {best=distance;m_curve=int(i);}
                last=next;
            }
        }
        if (m_curve<0) return false;
        stopGhosts();
        m_focused=std::size_t(m_curve)+1;
        m_dragStart=point;m_dragIn=curves[m_curve].in;m_dragOut=curves[m_curve].out;
        return true;
    }
    bool dragCurve(CCPoint world) {
        if (m_curve<0 || std::size_t(m_curve)>=curves.size() || !layer()) return false;
        auto xy=layer()->m_objectLayer->convertToNodeSpace(world);
        auto delta=Vec{xy.x,xy.y}-m_dragStart;
        auto& curve=curves[m_curve];
        if (m_handle!=2) curve.out=m_dragOut+delta*(m_handle?1.:4./3.);
        if (m_handle!=1) curve.in=m_dragIn+delta*(m_handle?1.:4./3.);
        paint();
        return true;
    }
    bool endCurve() {if (std::exchange(m_curve,-1)<0) return false;paint();onions();return true;}
    unsigned objects() const { return static_cast<unsigned>(m_actors.size()); }
    std::vector<Ref<GameObject>> locked() const {
        std::vector<Ref<GameObject>> out;
        auto editor=layer();
        if (!editor || !editor->m_objects) return out;
        for (auto const& ref:m_actors) {
            auto obj=ref.lock();
            if (!obj.data() || !editor->m_objects->containsObject(obj.data())) return {};
            out.push_back(std::move(obj));
        }
        return out;
    }
    bool begin(bool physics=false) {
        auto editor=layer();
        auto chosen=selection(editor);
        if (!editor || editor->m_playbackMode==PlaybackMode::Playing || chosen.empty() || chosen.size()>actorLimit) {
            status="Selecciona entre 1 y 350 objetos comunes en el editor.";
            return false;
        }
        Frame first;
        for (auto obj:chosen) {
            auto pose=poseOf(obj);
            if (!valid(pose)) {status="La seleccion contiene una escala no compatible.";return false;}
            first.poses.push_back(pose);
        }
        clear();
        if (!mount()) {status="La escena del editor no esta lista.";return false;}
        physical=physics;
        for (auto obj:chosen) m_actors.emplace_back(obj);
        frames.push_back(std::move(first));
        focus(0);
        status="Pose inicial guardada. Mueve, rota o escala; luego captura otra.";
        return true;
    }
    bool capture() {
        if (!active()) return begin();
        if (physical) {status="Esta ruta viene del simulador. Usa Animar para grabar otra.";return false;}
        if (frames.size()>=frameLimit) {status="La secuencia ya tiene 150 poses.";return false;}
        auto items=locked();
        if (items.empty() || !layer() || layer()->m_playbackMode==PlaybackMode::Playing) {
            status="Los objetos ya no estan disponibles para capturar."; return false;
        }
        stopGhosts();
        Frame f;
        f.at=frames.back().at+step;
        if (Mod::get()->getSavedValue<bool>("rhythm-snap",false)) {
            auto bpm=Mod::get()->getSavedValue<double>("rhythm-bpm",120.);
            auto division=Mod::get()->getSavedValue<int>("rhythm-division",1);
            auto offset=Mod::get()->getSavedValue<double>("rhythm-offset",0.);
            auto snapped=snapBeat(f.at,bpm,std::max(1,division),offset);
            f.at=std::max(frames.back().at+.025,snapped);
        }
        for (auto const& obj:items) {
            auto pose=poseOf(obj.data());
            if (!valid(pose)) {status="Escala fuera del rango nativo.";return false;}
            auto prior=frames.back().poses[f.poses.size()].angle;
            pose.angle=prior+shortest(pose.angle-prior);
            f.poses.push_back(pose);
        }
        frames.push_back(std::move(f));
        curves.resize(frames.size()-1);
        focus(frames.size()-1);
        status=fmt::format("Pose {} registrada",frames.size());
        return true;
    }
    bool simulateNow(Physics physics,bool floor,bool solids,bool ramps) {
        if (!begin(true)) return false;
        auto const start=frames.front().poses;
        auto items=locked();
        std::vector<GameObject*> actors;
        for (auto const& ref:items) actors.push_back(ref.data());
        bool fixed=physics.rotateOnContact && !std::ranges::all_of(actors,freelyRotates);
        std::string error;
        auto path=buildPhysics(layer(),actors,physics,floor,solids,ramps,error);
        if (!error.empty() || !moving(path.keys) || path.keys.size()>360) {
            clear();
            if (!error.empty()) status=std::move(error);
            else if (path.keys.size()>360) status="La trayectoria necesita demasiadas poses. Reduce la duracion.";
            else status="La seleccion no se mueve. Revisa la gravedad o la velocidad inicial.";
            return false;
        }
        auto origin=path.keys.front().pose.p;
        for (std::size_t i=1;i<path.keys.size();++i) {
            auto const& key=path.keys[i];
            Frame f{start,key.at};
            for (auto& pose:f.poses) {
                pose.p=key.pose.p+rotate(pose.p-origin,key.pose.angle);
                pose.angle+=key.pose.angle;
            }
            frames.push_back(std::move(f));
        }
        easing=0;
        loop=false;
        focus(0);
        status=fmt::format("{} poses / {} impactos{}{}",frames.size(),path.contacts,
            path.touchedRamp?" / contacto con rampa":"",fixed?" / giro no admitido por la seleccion":"");
        return true;
    }
    bool previewAnimation() {
        if (m_playing) { stopGhosts(); return true; }
        auto items=locked();
        if (frames.size()<2 || items.empty() || !mount()) {status="Necesitas una seleccion con al menos dos poses.";return false;}
        m_rendered=resolved(true);
        if (m_rendered.empty()) {status="La toma necesita demasiados puntos. Reduce las vueltas o segmentos.";return false;}
        m_ghostLayer=CCNode::create();
        layer()->m_objectLayer->addChild(m_ghostLayer.data(),201);
        auto cap=std::min<std::size_t>(items.size(),180);
        for (std::size_t i=0;i<cap;++i) {
            auto obj=items[i].data();
            auto node=preview::clone({obj,{},{}},layer()->m_effectManager);
            auto p=poseOf(obj);
            if (!node || !valid(p)) {m_ghosts.push_back({});continue;}
            m_ghosts.push_back({node,node->getScaleX()/float(p.sx),node->getScaleY()/float(p.sy)});
            m_ghostLayer->addChild(node,int(i));
        }
        m_playhead=0;
        m_playing=true;
        tick(0);
        schedule(schedule_selector(Recorder::tick),1.f/45.f);
        return true;
    }
    void removeLast() {
        if (frames.size()>1 && !physical) {
            stopGhosts(); frames.pop_back();curves.resize(frames.size()-1);focus(frames.size()-1);status="Ultima pose retirada.";
        }
    }
    void replaceLength(std::size_t index,double seconds) {
        if (!index || index>=frames.size() || physical) return;
        seconds=std::clamp(seconds,.025,20.);
        double change=seconds-(frames[index].at-frames[index-1].at);
        for (std::size_t i=index;i<frames.size();++i) frames[i].at+=change;
        stopGhosts();paint();
    }
    Inserted publish(double offset) {
        stopGhosts();
        auto items=locked();
        if (items.empty() || frames.empty()) return {0,0,"Los objetos de la toma ya no existen."};
        std::vector<GameObject*> actors;
        for (auto const& item:items) actors.push_back(item.data());
        auto spawn=center(frames.front().poses);
        spawn.x=std::max(15.,spawn.x+offset);
        spawn.y=std::min(1990000.,spawn.y+60.);
        auto keys=resolved(true);
        if (keys.empty()) return {0,0,"La ruta excede el maximo de keyframes; reduce curvas o vueltas."};
        auto result=bake(layer(),actors,keys,spawn,loop,0);
        if (result.error.empty()) clear();
        return result;
    }
    void clear() {
        stopGhosts();
        clearOnions();
        if (m_path.data()) m_path->removeFromParent();
        m_path=nullptr;
        m_actors.clear(); frames.clear();curves.clear(); status.clear();m_curve=-1;m_focused=0;
        curveEditing=false;
        physical=false;
    }
    void onExit() override { clear(); CCNode::onExit(); }
};
}
