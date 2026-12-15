#pragma once

#include "NativeTimeline.hpp"
#include "CurveCanvas.hpp"
#include "EditorGlyphs.hpp"

namespace picker::studio {
class Recorder final : public CCNode {
    struct Ghost { CCNode* node=nullptr; float sx=1,sy=1; };
    EditorUI* m_ui=nullptr;
    std::vector<WeakRef<GameObject>> m_actors;
    Ref<CCDrawNode> m_path;
    Ref<CCMenu> m_curveMenu;
    CCMenuItemSpriteExtra* m_knotDelete=nullptr;
    std::optional<std::size_t> m_knot;
    std::optional<CurveHit> m_toolbarHandle;
    Ref<CCNode> m_ghostLayer;
    Ref<CCNode> m_poseLayer;
    std::vector<Ghost> m_ghosts;
    std::vector<Frame> m_rendered;
    Track m_physicsPivot;
    std::size_t m_focused=0;
    int m_curve=-1;
    std::optional<CurveHit> m_grab;
    Curve m_dragBefore;
    Vec m_dragStart{};
    double m_playhead=0.;
    bool m_playing=false,m_previewLoop=false;

    void paint() {
        if (!m_path.data()) return;
        positionCurveMenu(0.f);
        m_path->clear();
        auto base=ccc4f(.76f,.60f,1.f,.9f);
        auto end=ccc4f(.50f,1.f,.8f,1.f);
        auto shade=ccc4f(.09f,.07f,.15f,.95f);
        auto zoom=std::max(.08f,std::abs(layer()->m_objectLayer->getScaleX()));
        static Curve const straight;
        for (std::size_t i=1;i<frames.size();++i) {
            auto a=center(frames[i-1].poses),b=center(frames[i].poses);
            auto const& curve=i-1<curves.size()?curves[i-1]:straight;
            bool editable=curveEditing && !physical &&
                (i==m_focused || !curve.knots.empty() || norm(curve.in)+norm(curve.out)>.1);
            drawCurve(m_path.data(),a,b,curve,zoom,base,editable);
        }
        if (loop && frames.size()>1) drawCurve(m_path.data(),center(frames.back().poses),center(frames.front().poses),straight,zoom,base,false);
        for (std::size_t i=0;i<frames.size();++i) {
            auto point=center(frames[i].poses);
            CCPoint p{float(point.x),float(point.y)};
            m_path->drawDot(p,4.95f/zoom,shade);
            m_path->drawDot(p,3.3f/zoom,i==m_focused?end:base);
        }
    }
    bool mount() {
        auto editor=layer();
        if (!editor || !editor->m_objectLayer) return false;
        if (!m_path.data()) {
            m_path=CCDrawNode::create();
            m_path->setID("akiomae.editor-tools/timeline-markers");
            editor->m_objectLayer->addChild(m_path.data(),200);
            m_curveMenu=CCMenu::create();m_curveMenu->setPosition({0,0});
            m_curveMenu->setID("akiomae.editor-tools/keyframe-canvas-controls");
            editor->m_objectLayer->addChild(m_curveMenu.data(),201);
            using G=glyphs::Icon;
            std::array icons{G::Play,G::Bend,G::Optimize,G::Remove,G::Stop};
            for (std::size_t i=0;i<icons.size();++i) {
                auto body=CCNode::create();body->setContentSize({19,19});
                auto art=CCDrawNode::create();body->addChild(art);
                glyphs::rounded(art,{9.5f,9.5f},18,18,4,ccc4f(.14f,.105f,.22f,1),ccc4f(.61f,.5f,.83f,1),.55f);
                glyphs::paint(art,icons[i],{9.5f,9.5f},12.f,ccc4f(.94f,.89f,1,1),ccc4f(.57f,.94f,.82f,1));
                auto item=CCMenuItemSpriteExtra::create(body,this,menu_selector(Recorder::curveCommand));
                item->setTag(int(i));item->m_scaleMultiplier=.94f;item->setPosition({float(i)*21-31.5f,0});
                m_curveMenu->addChild(item);
                if (i==3) m_knotDelete=item;
            }
            m_curveMenu->setVisible(false);
            schedule(schedule_selector(Recorder::positionCurveMenu),1.f/60.f);
        }
        return true;
    }
    void positionCurveMenu(float) {
        if (!m_curveMenu.data()) return;
        auto level=layer();
        auto show=curveEditing && !physical && level && level->m_objectLayer && level->m_playbackMode==PlaybackMode::Not &&
            m_focused>0 && m_focused<frames.size() && m_focused<=curves.size();
        m_curveMenu->setVisible(show);
        if (!show) return;
        auto canvas=level->m_objectLayer;
        auto a=center(frames[m_focused-1].poses),b=center(frames[m_focused].poses);
        auto const& c=curves[m_focused-1];
        auto canRemove=m_knot && *m_knot<c.knots.size();
        auto p=canRemove?knotPoint(a,b,c.knots[*m_knot]):m_toolbarHandle?curveControlPoint(a,b,c,*m_toolbarHandle):b;
        m_knotDelete->setVisible(canRemove);m_knotDelete->setEnabled(canRemove);
        anchorCurveControls(m_curveMenu.data(),canvas,{float(p.x),float(p.y)},m_ui->m_toolbarHeight);
    }
    void curveCommand(CCObject* sender) {
        if (!m_focused || m_focused>=frames.size() || m_focused>curves.size()) return;
        auto tag=static_cast<CCNode*>(sender)->getTag();
        auto& c=curves[m_focused-1];
        if (tag==0) {
            if (!previewAnimation()) Notification::create(status,NotificationIcon::Warning)->show();
            return;
        }
        if (tag==1) {
            c.orient=!c.orient;
            Notification::create(c.orient?"Orientacion a la tangente activada":"Rotacion manual",NotificationIcon::Info,1.4f)->show();
        } else if (tag==2) {
            c.quality=c.quality>=100?25:std::min(100u,c.quality+25);
            Notification::create(fmt::format("Calidad del tramo: {}%",c.quality),NotificationIcon::Info,1.4f)->show();
        } else if (tag==4) {
            curveEditing=false;m_knot.reset();endCurve();
        } else if (m_knot) {
            joinCurve(center(frames[m_focused-1].poses),center(frames[m_focused].poses),c,*m_knot);
            m_knot.reset();m_toolbarHandle.reset();endCurve();
        }
        stopGhosts();paint();onions();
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
        if (m_previewLoop && last>0. && m_playhead>last) m_playhead=std::fmod(m_playhead,last);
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
    struct Recording {
        std::vector<WeakRef<GameObject>> actors;
        std::vector<Frame> frames;
        std::vector<Curve> curves;
        double step=.45;
        int easing=0;
    };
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
        node->setID("akiomae.editor-tools/recorder");
        ui->addChild(node);
        node->release();
        return node;
    }
    LevelEditorLayer* layer() const { return m_ui?m_ui->m_editorLayer:nullptr; }
    static Recorder* from(LevelEditorLayer* layer) {
        auto ui=layer?layer->m_editorUI:nullptr;
        return ui?static_cast<Recorder*>(ui->getChildByID("akiomae.editor-tools/recorder")):nullptr;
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
    void focus(std::size_t at) {m_focused=at;m_knot.reset();m_toolbarHandle.reset();paint();onions();}
    void refreshPath() {paint();onions();}
    std::vector<Frame> resolved(bool close=false) const {return expand(frames,curves,easing==1,close && loop);}
    bool beginCurve(CCPoint world,bool shift,bool ctrl) {
        if (!curveEditing || physical || !mount() || layer()->m_playbackMode!=PlaybackMode::Not || frames.size()<2) return false;
        auto node=layer()->m_objectLayer;
        auto local=node->convertToNodeSpace(world);
        Vec point{local.x,local.y};
        auto radius=10./std::max(.08f,std::abs(node->getScaleX()));
        m_curve=-1;m_grab.reset();
        std::optional<CurveHit> best;
        std::size_t segment=0;
        for (std::size_t i=0;i<curves.size() && i+1<frames.size();++i) {
            auto a=center(frames[i].poses),b=center(frames[i+1].poses);
            auto const& curve=curves[i];
            auto handles=i+1==m_focused || !curve.knots.empty() || norm(curve.in)+norm(curve.out)>.1;
            auto candidate=ctrl?hitCurve(a,b,curve,point,radius,shift,!shift,shift):
                hitCurve(a,b,curve,point,radius,handles,!shift,shift);
            if (candidate && (!best || candidate->distance<best->distance)) {
                best=candidate;segment=i;
            }
        }
        if (!best) return false;
        stopGhosts();
        m_focused=segment+1;
        m_knot.reset();
        m_toolbarHandle.reset();
        if (ctrl) {
            auto a=center(frames[segment].poses),b=center(frames[segment+1].poses);
            auto& curve=curves[segment];
            auto ok=shift?joinCurve(a,b,curve,best->index):splitCurve(a,b,curve,best->index,best->t);
              if (ok) {
                  if (!shift) m_knot=best->index;
                  status=fmt::format("{} subtramos hacia la pose {}.",curve.knots.size()+1,segment+2);
              }
            else {
                status="Elige un lugar separado de los extremos. Maximo: 24 divisiones por tramo.";
                Notification::create(status,NotificationIcon::Info,2.1f)->show();
            }
            paint();onions();
            return true;
        }
        m_curve=int(segment);m_grab=best;
        m_toolbarHandle=best;
        if (best->part==CurvePart::Knot) m_knot=best->index;
        m_dragStart=point;m_dragBefore=curves[segment];
        positionCurveMenu(0.f);
        return true;
    }
    bool dragCurve(CCPoint world) {
        if (!m_grab || m_curve<0 || std::size_t(m_curve)>=curves.size() || !layer()) return false;
        auto xy=layer()->m_objectLayer->convertToNodeSpace(world);
        auto delta=Vec{xy.x,xy.y}-m_dragStart;
        auto& curve=curves[m_curve];
        curve=m_dragBefore;
        dragOnCurve(curve,*m_grab,delta);
        paint();
        return true;
    }
    bool endCurve() {m_grab.reset();if (std::exchange(m_curve,-1)<0) return false;paint();onions();return true;}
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
    std::optional<Recording> recording() const {
        if (physical || frames.size()<2 || locked().empty()) return {};
        return Recording{m_actors,frames,curves,step,easing};
    }
    bool restoreRecording(Recording const& take) {
        auto editor=layer();
        if (!editor || !editor->m_objectLayer || !editor->m_objects || editor->m_playbackMode!=PlaybackMode::Not) return false;
        auto selected=CCArray::create();
        for (auto const& ref:take.actors) {
            auto obj=ref.lock();
            if (!obj || !editor->m_objects->containsObject(obj.data())) return false;
            selected->addObject(obj.data());
        }
        clear();
        if (!selected->count() || take.frames.size()<2 || !mount()) return false;
        m_actors=take.actors;frames=take.frames;curves=take.curves;step=take.step;easing=take.easing;loop=false;
        m_ui->deselectAll();m_ui->selectObjects(selected,true);
        focus(0);
        return true;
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
        if (!rotationSteps(path.keys).empty()) m_physicsPivot=path.keys;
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
            path.touchedRamp?" / rampa":"",path.tipped?" / vuelco":"");
        return true;
    }
    bool previewAnimation() {
        if (m_playing) { stopGhosts(); return true; }
        auto items=locked();
        return previewSequence(items,resolved(true),loop);
    }
    bool previewSequence(std::vector<Ref<GameObject>> const& items,std::vector<Frame> take,bool repeat=false,double startAt=0.) {
        stopGhosts();
        if (take.size()<2 || items.empty() || items.size()!=take.front().poses.size() || !mount()) {
            status="Necesitas objetos disponibles y al menos dos poses.";return false;
        }
        m_rendered=std::move(take);m_previewLoop=repeat;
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
        m_playhead=std::clamp(startAt,0.,m_rendered.back().at);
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
        auto result=bake(layer(),actors,keys,spawn,loop,0,physical && !m_physicsPivot.empty()?&m_physicsPivot:nullptr);
        if (result.error.empty()) clear();
        return result;
    }
    void clear() {
        stopGhosts();
        clearOnions();
        if (m_path.data()) m_path->removeFromParent();
        if (m_curveMenu.data()) m_curveMenu->removeFromParent();
        m_curveMenu=nullptr;m_knotDelete=nullptr;m_knot.reset();
        unschedule(schedule_selector(Recorder::positionCurveMenu));
        m_path=nullptr;
        m_actors.clear(); frames.clear();curves.clear();m_physicsPivot.clear();status.clear();m_curve=-1;m_focused=0;m_grab.reset();m_dragBefore={};
        curveEditing=false;
        physical=false;
    }
    void onExit() override { clear(); CCNode::onExit(); }
};
}
