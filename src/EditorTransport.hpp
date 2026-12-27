#pragma once

#include "EditorRecorder.hpp"
#include "PreviewClock.hpp"
#include <Geode/binding/DrawGridLayer.hpp>
#include <Geode/binding/CameraTriggerGameObject.hpp>
#include <Geode/binding/CheckpointGameObject.hpp>
#include <Geode/binding/EndTriggerGameObject.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/LevelSettingsObject.hpp>
#include <Geode/binding/StartPosObject.hpp>
#include <Geode/binding/Slider.hpp>
#include <Geode/binding/SliderThumb.hpp>
#include <Geode/fmod/fmod.hpp>
#include "PlatformInput.hpp"
#if defined(_WIN32)
#include <windowsx.h>
#include <commctrl.h>
#endif
#include <chrono>
#include <deque>
#include "EditorAudio.hpp"

namespace picker::studio {
class Transport final : public CCNode {
public:
    struct Trigger {double at;int id,unique,group;CCPoint point;};
private:
    EditorUI* m_ui=nullptr;
    bool m_locked=false,m_musicPaused=false,m_dragging=false;
#if defined(_WIN32)
    HWND m_wheelWindow=nullptr;
#endif
    CCPoint m_drag {0,0},m_position {0,0};
    float m_zoom=1.f,m_musicTime=0,m_playbackTime=0;
    FMOD::Channel* m_channel=nullptr;
    FMOD::Sound* m_sound=nullptr;
    FMOD::ChannelGroup* m_group=nullptr;
    bool m_wasPaused=false;
    struct View { CCPoint position; float sx,sy,rx,ry; };
    std::array<CCLayer*,3> m_layers {};
    std::array<View,3> m_before {};
    bool m_hasOriginal=false;
    struct PreviewState {
        View view;
        bool mode,shaders,particles,animations,hideGrid;
        std::optional<View> background;
    };
    std::optional<PreviewState> m_previewState;
    CCDrawNode* m_previewLine=nullptr;
    bool m_preview=false;
    struct Probe {
        WeakRef<EffectGameObject> target;
        CCPoint position;
        double duration,started=-1.;
        int objectID;
        bool camera,dispatch=false,loop=false,failed=false;
    };
    std::optional<Probe> m_probe;
    CCNode* m_probeHud=nullptr;
    CCLabelBMFont *m_probeTime=nullptr,*m_probePause=nullptr;
    bool m_probeWasPlaying=false;
    WeakRef<StartPosObject> m_startMarker;
    CCPoint m_routeOffset{},m_routePoint{};
    bool m_hasRoutePoint=false;
    float m_previewEnd=0.f,m_previewTail=0.f;
    double m_clockStart=0.,m_songStart=0.,m_duration=0.;
    PreviewClock m_clock;
    FMOD::Sound* m_clockSound=nullptr;
    std::deque<Trigger> m_trace;
    std::optional<double> m_seek,m_pending;
    bool m_seekPaused=false,m_seekDone=false,m_viewSlider=false,m_showViewSlider=false;
    double m_lastSeekTime=0.;
    unsigned m_stalled=0;
    std::array<FMOD::ChannelGroup*,3> m_muted{};
    Slider* m_seekBar=nullptr;
    CCLabelBMFont* m_timeLabel=nullptr;
    CCDrawNode* m_beats=nullptr;
    Ref<CCDrawNode> m_wave;
    std::weak_ptr<audio::Analysis const> m_waveDrawnTrack;
    std::optional<std::array<double,8>> m_waveStamp;
    std::optional<std::array<double,8>> m_beatStamp;
    std::string m_audioSource;
    std::string m_autoWave;
    int m_audioSong=-1,m_audioTrack=-1;
    bool m_leftDrag=false,m_pivotPicking=false;
    std::optional<Vec> m_pivot;
    float m_beatRefresh=0.f;
    int m_lastTenth=-1;
#if defined(_WIN32)
    static constexpr UINT_PTR wheelId=0xA710C011;

    static LRESULT CALLBACK wheelInput(HWND hwnd,UINT message,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR ref) {
        auto& self=*reinterpret_cast<Transport*>(ref);
        if (message==WM_MOUSEWHEEL && self.wheel(-float(GET_WHEEL_DELTA_WPARAM(w))/WHEEL_DELTA)) return 0;
        if (message==WM_KEYDOWN && (GetKeyState(VK_CONTROL)&0x8000)) {
            if ((w==VK_ADD || w==VK_OEM_PLUS) && self.zoomCenter(true)) return 0;
            if ((w==VK_SUBTRACT || w==VK_OEM_MINUS) && self.zoomCenter(false)) return 0;
        }
        if (message==WM_NCDESTROY) {
            RemoveWindowSubclass(hwnd,wheelInput,id);
            self.m_wheelWindow=nullptr;
        }
        return DefSubclassProc(hwnd,message,w,l);
    }
    void unbindWheel() {
        if (m_wheelWindow) RemoveWindowSubclass(m_wheelWindow,wheelInput,wheelId);
        m_wheelWindow=nullptr;
    }
    void bindWheel() {
        auto window=GetForegroundWindow();
        if (window && GetWindowThreadProcessId(window,nullptr)==GetCurrentThreadId() &&
            SetWindowSubclass(window,wheelInput,wheelId,reinterpret_cast<DWORD_PTR>(this))) m_wheelWindow=window;
    }

    static bool foreground() {
        DWORD pid=0;
        if (auto front=GetForegroundWindow()) GetWindowThreadProcessId(front,&pid);
        return pid==GetCurrentProcessId();
    }
#else
    void unbindWheel() {}
    void bindWheel() {}
    static bool foreground() {return true;}
#endif
    bool sameSound() const {
        FMOD::Sound* playing=nullptr;
        return m_channel && m_sound && m_channel->getCurrentSound(&playing)==FMOD_OK && playing==m_sound;
    }
    static bool contains(CCNode* node,CCPoint world) {
        auto p=node->convertToNodeSpace(world);
        auto s=node->getContentSize();
        return p.x>=0 && p.x<=s.width && p.y>=0 && p.y<=s.height;
    }
    bool covered(CCNode* node,CCPoint world,int depth) const {
        if (!node->isVisible() || depth<=0) return false;
        if (typeinfo_cast<CCMenuItem*>(node) || typeinfo_cast<Slider*>(node)) return contains(node,world);
        auto children=node->getChildren();
        for (unsigned i=0;children && i<children->count();++i)
            if (covered(static_cast<CCNode*>(children->objectAtIndex(i)),world,depth-1)) return true;
        return false;
    }
    CCPoint pointerPosition(CCPoint world) const {
        auto parent=layer()->m_objectLayer->getParent();
        return parent?parent->convertToNodeSpace(world):world;
    }
    void muteSeek(bool mute) {
        if (!mute) {
            for (auto& group:m_muted) if (auto value=std::exchange(group,nullptr)) value->setMute(false);
            return;
        }
        if (auto audio=FMODAudioEngine::sharedEngine()) {
            std::array groups{audio->m_backgroundMusicChannel,audio->m_globalChannel,audio->m_reverbChannel};
            for (std::size_t i=0;i<groups.size();++i) if (auto group=groups[i]) {
                bool prior=false;
                if (group->getMute(&prior)==FMOD_OK && !prior && group->setMute(true)==FMOD_OK) m_muted[i]=group;
            }
        }
    }
    void chooseTime(CCObject* sender) {
        if (!m_preview || m_seek || !m_seekBar) return;
        auto thumb=static_cast<SliderThumb*>(sender);
        m_pending=std::clamp<double>(thumb->getValue(),0.,1.)*m_duration;
        m_lastTenth=-1;
    }
    void createSeekBar() {
        if (layer()->m_isPlatformer || m_duration<.4) return;
        m_seekBar=Slider::create(this,menu_selector(Transport::chooseTime),.58f);
        m_timeLabel=CCLabelBMFont::create("PREVIEW  0:00.0","bigFont.fnt");
        if (!m_seekBar || !m_timeLabel) {m_seekBar=nullptr;m_timeLabel=nullptr;return;}
        m_seekBar->setID("akiomae.editor-tools/preview-seek");
        m_timeLabel->setScale(.23f);
        m_timeLabel->setColor(ccc3(255,195,122));
        addChild(m_seekBar,5);addChild(m_timeLabel,5);
        m_lastTenth=-1;
        positionSeekBar();
    }
    void positionSeekBar() {
        if (!m_seekBar) return;
        auto area=CCDirector::sharedDirector()->getWinSize();
        float y=area.height-40.f;
        if (auto slider=m_ui->m_positionSlider;slider && slider->getParent() && slider->isVisible()) {
            auto p=convertToNodeSpace(slider->getParent()->convertToWorldSpace(slider->getPosition()));
            if (p.y>area.height-85.f) y=std::min(y,p.y-20.f);
        }
        m_seekBar->setPosition({area.width*.5f,y});
        m_timeLabel->setPosition({area.width*.5f,y-11.f});
    }
    void showSlider() {
        auto slider=m_ui->m_positionSlider;
        if (!slider) return;
        if (!m_viewSlider) {m_showViewSlider=slider->isVisible();m_viewSlider=true;}
        slider->setVisible(true);
    }
    CCPoint coordinate(double time) const {
        auto editor=layer();
        auto channel=editor->m_gameState.m_rotateChannel;
        auto point=editor->posForTime(float(std::max(0.,time)));
        editor->m_gameState.m_rotateChannel=channel;
        return point;
    }
    double timeAt(CCPoint p,int channel=0,int order=0) const {
        auto editor=layer();
        auto prior=editor->m_gameState.m_rotateChannel;
        auto t=editor->timeForPos(p,order,channel,false,0);
        editor->m_gameState.m_rotateChannel=prior;
        return std::isfinite(t)?std::clamp(t,0.f,86400.f):0.f;
    }
    static CCMenuItemSpriteExtra* probeButton(CCNode* owner,char const* title,float width,SEL_MenuHandler action,
        CCLabelBMFont** label=nullptr) {
        auto body=CCNode::create();
        body->setContentSize({width,19.f});
        auto bg=CCDrawNode::create();
        CCPoint edge[]={{0,3},{3,0},{width-3,0},{width,3},{width,16},{width-3,19},{3,19},{0,16}};
        bg->drawPolygon(edge,8,ccc4f(.18f,.12f,.27f,1),.55f,ccc4f(.69f,.53f,.92f,1));
        body->addChild(bg);
        auto text=CCLabelBMFont::create(title,"bigFont.fnt");
        text->setScale(.29f);text->setPosition({width*.5f,9.5f});body->addChild(text);
        if (label) *label=text;
        return CCMenuItemSpriteExtra::create(body,owner,action);
    }
    void probePause(CCObject*) {if (isolated()) togglePreview();}
    void probeStop(CCObject*) {if (isolated()) stopPreview();}
    void showProbe() {
        auto bar=CCNode::create();
        auto bg=CCDrawNode::create();
        CCPoint edge[]={{-119,-16},{119,-16},{123,-12},{123,12},{119,16},{-119,16},{-123,12},{-123,-12}};
        bg->drawPolygon(edge,8,ccc4f(.075f,.06f,.12f,.96f),.7f,ccc4f(.62f,.48f,.85f,1));
        bar->addChild(bg);
        auto menu=CCMenu::create();menu->setPosition({0,0});bar->addChild(menu,2);
        auto pause=probeButton(this,"Pausa",67,menu_selector(Transport::probePause),&m_probePause);
        auto stop=probeButton(this,"Detener",66,menu_selector(Transport::probeStop));
        menu->addChild(pause);menu->addChild(stop);
        pause->setPosition({13,0});stop->setPosition({83,0});
        auto tag=CCLabelBMFont::create(fmt::format("TRIGGER #{}",m_probe->objectID).c_str(),"bigFont.fnt");
        tag->setScale(.29f);tag->setColor(ccc3(255,191,120));tag->setPosition({-70,5});
        bar->addChild(tag);
        m_probeTime=CCLabelBMFont::create("PREPARANDO","bigFont.fnt");
        m_probeTime->setScale(.22f);m_probeTime->setPosition({-70,-6});bar->addChild(m_probeTime);
        bar->setID("akiomae.editor-tools/isolated-trigger");
        addChild(bar,4);
        m_probeHud=bar;m_lastTenth=-1;m_probeWasPlaying=true;
        placeProbeHud();
    }
    void placeProbeHud() {
        auto view=CCDirector::sharedDirector()->getWinSize();
        m_probeHud->setPosition({view.width*.5f,view.height-58.f});
    }
    void dispatchProbe() {
        auto editor=layer();
        if (!m_probe || !editor || m_probe->started>=0. || m_probe->failed || !editor->m_started || editor->m_resumeTimer>0) return;
        auto target=m_probe->target.lock();
        if (!target.data() || !editor->m_objects || !editor->m_objects->containsObject(target.data())) {
            m_probe->failed=true;return;
        }
        m_probe->started=elapsed();
        m_probe->dispatch=true;
        target->triggerObject(editor,0,nullptr);
        if (m_probe) m_probe->dispatch=false;
    }
    void finishSeek() {
        auto editor=layer();
        auto time=elapsed();
        auto failed=std::abs(time-*m_seek)>.14;
        bool remainPaused=m_seekPaused;
        m_seek.reset();m_seekDone=false;m_clock.reset();m_clockSound=nullptr;
        editor->processActivatedAudioTriggers(float(m_clockStart+time));
        muteSeek(false);
        if (remainPaused && editor->m_playbackMode==PlaybackMode::Playing) m_ui->onPlaytest(nullptr);
        else editor->resumeAudio();
        if (failed) Notification::create("No se pudo reconstruir todo el recorrido hasta ese punto.",NotificationIcon::Warning)->show();
    }
    bool zoomAt(float ticks,CCPoint screenPoint) {
        if (!m_locked || !testing() || !layer()->m_objectLayer || !std::isfinite(ticks) || ticks==0.f) return false;
        auto parent=layer()->m_objectLayer->getParent();
        auto anchor=parent?parent->convertToNodeSpace(screenPoint):screenPoint;
        auto next=std::clamp(m_zoom*std::exp(std::clamp(ticks*.15f,-.6f,.6f)),.08f,6.f);
        auto ratio=next/m_zoom;
        m_position=CCPoint{anchor.x+(m_position.x-anchor.x)*ratio,anchor.y+(m_position.y-anchor.y)*ratio};
        m_zoom=next;
        paintCamera();refreshPausedView();
        return true;
    }
    void refreshPausedView() {
        if (auto editor=layer();editor && editor->m_playbackMode==PlaybackMode::Paused) editor->updateVisibility(0.f);
    }
    bool captureCameraTransform() {
        auto editor=layer();
        auto node=editor?editor->m_objectLayer:nullptr;
        if (!node) return false;
        auto size=CCDirector::sharedDirector()->getWinSize();
        auto canvas=CCPoint{size.width*.5f,size.height*.5f};
        auto center=node->convertToNodeSpace(canvas);
        if (node->getParent()) canvas=node->getParent()->convertToNodeSpace(canvas);
        m_zoom=std::clamp(std::abs(node->getScaleX()),.08f,6.f);
        m_position=CCPoint{canvas.x-center.x*m_zoom,canvas.y-center.y*m_zoom};
        return true;
    }
    static View viewOf(CCNode* node) {return {node->getPosition(),node->getScaleX(),node->getScaleY(),node->getRotationX(),node->getRotationY()};}
    static void applyView(CCNode* node,View const& view) {
        node->setPosition(view.position);node->setScaleX(view.sx);node->setScaleY(view.sy);
        node->setRotationX(view.rx);node->setRotationY(view.ry);
    }
    void hidePreviewPlayers() {
        if (!m_preview || !layer()) return;
        for (auto p:{layer()->m_player1,layer()->m_player2}) if (p && (p->isVisible() || !p->m_isHidden)) {
            p->toggleVisibility(false);
            p->setVisible(false);
        }
    }
public:
    static Transport* install(EditorUI* ui) {
        auto node=new Transport;
        if (!node->init()) {delete node;return nullptr;}
        node->m_ui=ui;
        node->setID("akiomae.editor-tools/transport");
        ui->addChild(node,14);
        node->release();
        return node;
    }
    static Transport* from(LevelEditorLayer* layer) {
        auto ui=layer?layer->m_editorUI:nullptr;
        return ui?static_cast<Transport*>(ui->getChildByID("akiomae.editor-tools/transport")):nullptr;
    }
    LevelEditorLayer* layer() const {return m_ui?m_ui->m_editorLayer:nullptr;}
    bool locked() const {return m_locked;}
    bool wantsCanvasInput() const {return m_locked || m_pivotPicking;}
    bool testing() const {return layer() && layer()->m_playbackMode!=PlaybackMode::Not;}
    bool musicPaused() const {return m_musicPaused;}
    bool previewing() const {return m_preview;}
    bool isolated() const {return m_probe.has_value();}
    bool probeHasStarted() const {return m_probe && m_probe->started>=0.;}
    bool permitTrigger(EffectGameObject* object) const {
        if (!m_probe) return true;
        return m_probe->dispatch && m_probe->target.lock().data()==object;
    }
    bool probe(EffectGameObject* object) {
        auto editor=layer();
        if (!editor || testing() || !editor->m_objects || !object || !object->isTrigger() ||
            !editor->m_objects->containsObject(object)) return false;
        if (object->m_objectID==31 || object->m_objectID==3032 ||
            typeinfo_cast<CheckpointGameObject*>(object) || typeinfo_cast<EndTriggerGameObject*>(object)) return false;
        auto durationOf=[](double time) {return std::isfinite(time)?std::clamp(time,0.,600.):0.;};
        auto duration=durationOf(object->m_duration);
        bool loop=false;
        if (object->m_objectID==1006) duration=std::max(duration,durationOf(object->m_fadeInDuration)+
            durationOf(object->m_holdDuration)+durationOf(object->m_fadeOutDuration));
        if (object->m_objectID==3033) {
            double keys=0.;
            for (unsigned i=0;i<editor->m_objects->count();++i) {
                if (auto key=typeinfo_cast<KeyframeGameObject*>(editor->m_objects->objectAtIndex(i));
                    key && key->m_keyframeGroup==object->m_animationID) {
                    keys+=durationOf(key->m_spawnDelay);loop=loop || key->m_closeLoop;
                }
            }
            duration=std::max(duration,keys);
        }
        m_probe=Probe{WeakRef<EffectGameObject>(object),object->getPosition(),
            std::clamp(duration+.7,2.1,600.),-1.,object->m_objectID,
            typeinfo_cast<CameraTriggerGameObject*>(object)!=nullptr,false,loop,false};
        if (!togglePreview() || !m_probe) {m_probe.reset();return false;}
        if (m_probe->camera) unlock();
        else if (object->m_targetGroupID>0) {
            CCPoint target{};
            unsigned count=0;
            for (unsigned i=0;i<editor->m_objects->count();++i) {
                auto candidate=static_cast<GameObject*>(editor->m_objects->objectAtIndex(i));
                if (!candidate || candidate->isTrigger() || !member(candidate,object->m_targetGroupID)) continue;
                auto pos=candidate->getPosition();target.x+=pos.x;target.y+=pos.y;++count;
            }
            if (count) {
                target.x/=float(count);target.y/=float(count);
                auto p=editor->m_objectLayer->convertToWorldSpace(target);
                auto view=CCDirector::sharedDirector()->getWinSize();
                if (p.x<35 || p.y<38 || p.x>view.width-35 || p.y>view.height-38) inspectAt(target);
            }
        }
        showProbe();
        return true;
    }
    bool seeking() const {return m_seek.has_value();}
    bool canvas(CCPoint p) const {
        auto size=CCDirector::sharedDirector()->getWinSize();
        return p.y>=31.f && p.y<=size.height-20.f && !covered(m_ui,p,8);
    }
    bool beginDrag(CCPoint p) {
        if (!layer() || !layer()->m_objectLayer || !canvas(p)) return false;
        if (m_pivotPicking && !testing()) {
            auto pos=layer()->m_objectLayer->convertToNodeSpace(p);
            m_pivot=Vec{pos.x,pos.y};m_pivotPicking=false;
            Notification::create("Centro guardado. Vuelve al Generador de patrones.",NotificationIcon::Success)->show();
            return true;
        }
        if (!m_locked || !testing()) return false;
        m_drag=pointerPosition(p);m_leftDrag=true;return true;
    }
    bool moveDrag(CCPoint p) {
        if (!m_leftDrag || !m_locked || !testing()) return false;
        auto next=pointerPosition(p);
        m_position=CCPoint{m_position.x+next.x-m_drag.x,m_position.y+next.y-m_drag.y};
        m_drag=next;paintCamera();refreshPausedView();
        return true;
    }
    bool endDrag() {return std::exchange(m_leftDrag,false);}
    bool pickingPivot() const {return m_pivotPicking;}
    void pickPivot() {m_pivotPicking=!testing();}
    std::optional<Vec> pivot() const {return m_pivot;}
    void resetPivot() {m_pivot.reset();m_pivotPicking=false;}
    double elapsed() const {
        return layer()?std::max(0.,layer()->m_gameState.m_levelTime-m_clockStart):0.;
    }
    void remember(EffectGameObject* object) {
        if (!m_preview || !object || !object->isTrigger()) return;
        auto entry=Trigger{elapsed(),object->m_objectID,object->m_uniqueID,object->m_targetGroupID,object->getPosition()};
        if (!m_trace.empty() && m_trace.back().unique==entry.unique && std::abs(m_trace.back().at-entry.at)<.004) return;
        if (m_trace.size()==512) m_trace.pop_front();
        m_trace.push_back(entry);
    }
    auto const& trace() const {return m_trace;}
    void clearTrace() {m_trace.clear();}
    void inspectAt(CCPoint p) {
        auto editor=layer();
        if (!editor || !editor->m_objectLayer) return;
        auto parent=editor->m_objectLayer->getParent();
        auto size=CCDirector::sharedDirector()->getWinSize();
        auto focus=CCPoint{size.width*.5f,size.height*.56f};
        if (parent) focus=parent->convertToNodeSpace(focus);
        auto zoom=m_locked?m_zoom:editor->m_objectLayer->getScaleX();
        auto position=CCPoint{focus.x-p.x*zoom,focus.y-p.y*zoom};
        if (m_locked) {m_position=position;paintCamera();refreshPausedView();}
        else if (!testing()) {
            editor->m_objectLayer->setPosition(position);
            editor->updateVisibility(0.f);
        }
    }
    void sliderMoved() {
        if (!m_locked || !testing()) return;
        m_position.x=layer()->m_objectLayer->getPositionX();
        paintCamera();refreshPausedView();
    }
    void showEditorSlider() {if (m_locked) showSlider();}
    std::string const& audioPath(bool refresh=false) {
        auto editor=layer();
        if (!editor || !editor->m_level) {m_audioSource.clear();return m_audioSource;}
        auto level=editor->m_level;
        if (refresh || m_audioSong!=level->m_songID || m_audioTrack!=level->m_audioTrack) {
            m_audioSource=audio::source(editor);m_audioSong=level->m_songID;m_audioTrack=level->m_audioTrack;
        }
        return m_audioSource;
    }
    double chartTime(CCPoint p) const {return timeAt(p);}
    CCPoint chartPosition(double t) const {return coordinate(t);}
    void rhythm(float dt) {
        if ((m_beatRefresh-=dt)>0.f) return;
        m_beatRefresh=.10f;
        auto editor=layer();
        auto mod=Mod::get();
        bool marks=mod->getSavedValue<bool>("rhythm-visible",false);
        bool waveform=mod->getSavedValue<bool>("rhythm-waveform",false);
        if (!editor || !editor->m_objectLayer || !editor->m_drawGridLayer || editor->m_isPlatformer ||
            (!marks && !waveform) || (testing() && !m_locked)) {
            if (m_beats) m_beats->setVisible(false);
            if (m_wave) m_wave->setVisible(false);
            return;
        }
        auto size=CCDirector::sharedDirector()->getWinSize();
        auto node=editor->m_objectLayer;
        auto a=node->convertToNodeSpace({0,size.height*.5f});
        auto b=node->convertToNodeSpace({size.width,size.height*.5f});
        auto first=timeAt({a.x,0}),last=timeAt({b.x,0});
        if (first>last) std::swap(first,last);
        auto path=waveform?audioPath():std::string{};
        if (!path.empty() && path!=m_autoWave && audio::Service::get().start(path)) m_autoWave=path;
        auto track=waveform?audio::Service::get().state(path).data:nullptr;
        if (m_wave) m_wave->setVisible(track!=nullptr);
        if (track) {
            if (!m_wave) {
                m_wave=CCDrawNode::create();
                auto parent=m_ui->getParent();
                if (parent) parent->addChild(m_wave.data(),m_ui->getZOrder()-1);
                else addChild(m_wave.data(),-2);
            }
            auto alpha=std::clamp(mod->getSavedValue<double>("rhythm-wave-opacity",.60),.05,1.);
            auto y=std::clamp(m_ui->m_toolbarHeight+21.f,29.f,size.height*.39f+29.f);
            auto phase=audio::offset(editor);
            auto snapped=[](double x){return std::round(x*1000.)*.001;};
            std::array<double,8> stamp{snapped(first),snapped(last),size.width,size.height,y,alpha,phase,node->getScaleX()};
            if (m_waveStamp!=stamp || m_waveDrawnTrack.lock()!=track) {
                m_waveStamp=stamp;m_waveDrawnTrack=track;
                m_wave->clear();
                auto stride=std::max(track->step,(last-first)/180.);
                auto pos=[&](float x,float h){return m_wave->convertToNodeSpace({x,h});};
                CCPoint frame[]{pos(0,y-16),pos(size.width,y-16),pos(size.width,y+16),pos(0,y+16)};
                m_wave->drawPolygon(frame,4,ccc4f(.03f,.052f,.101f,float(alpha*.85)),.42f,ccc4f(.29f,.48f,.66f,float(alpha*.7)));
                m_wave->drawSegment(pos(0,y),pos(size.width,y),.3f,ccc4f(.61f,.78f,.89f,float(alpha*.45)));
                for (unsigned i=0;i<184;++i) {
                    auto t=first+stride*i;
                    if (t>last) break;
                    auto sample=track->at(t+phase);
                    if (!sample) continue;
                    auto p=node->convertToWorldSpace(coordinate(t));
                    if (p.x<0 || p.x>size.width) continue;
                    auto lo=std::sqrt(std::abs(sample->low)),hi=std::sqrt(std::abs(sample->high));
                    auto bass=std::max(sample->bands[0],sample->bands[1]);
                    auto mids=std::max({sample->bands[2],sample->bands[3],sample->bands[4]});
                    auto highs=std::max({sample->bands[5],sample->bands[6],sample->bands[7]});
                    m_wave->drawSegment(pos(p.x,y-14.f*lo),pos(p.x,y+14.f*hi),.53f,
                        ccc4f(.22f+.7f*bass,.39f+.53f*mids,.68f+.3f*highs,float(alpha)));
                    if (bass>.09f) m_wave->drawSegment(pos(p.x,y),pos(p.x,y-13.f*bass),.77f,ccc4f(.97f,.48f,.22f,float(alpha)));
                    if (highs>.16f) m_wave->drawDot(pos(p.x,y+12.f*highs),.62f,ccc4f(.52f,.86f,1.f,float(alpha)));
                }
            }
        }
        if (m_beats) m_beats->setVisible(marks);
        if (!marks) return;
        if (!m_beats) {m_beats=CCDrawNode::create();addChild(m_beats,-1);}
        auto count=std::clamp(mod->getSavedValue<int>("rhythm-division",1),1,8);
        auto bpm=Mod::get()->getSavedValue<double>("rhythm-bpm",120.);
        auto offset=Mod::get()->getSavedValue<double>("rhythm-offset",0.);
        if (!std::isfinite(bpm) || !std::isfinite(offset)) return;
        std::array<double,8> stamp{first,last,size.width,size.height,double(count),bpm,offset,node->getScaleX()};
        if (m_beatStamp==stamp) return;
        m_beatStamp=stamp;m_beats->clear();
        auto period=60./(std::clamp(bpm,20.,400.)*count);
        auto start=static_cast<int>(std::floor(std::clamp((first-offset)/period,-500000.,500000.)));
        auto stride=std::max(1,int(std::ceil((last-first)/period/110.)));
        if (stride>1) {stride=std::max(count,((stride+count-1)/count)*count);start=start/count*count;}
        for (int i=0;i<120;++i) {
            auto beat=start+i*stride;
            auto t=offset+beat*period;
            if (t<0.) continue;
            if (t>last+period) break;
            auto p=convertToNodeSpace(node->convertToWorldSpace(coordinate(t)));
            if (p.x<0 || p.x>size.width) continue;
            bool major=beat%(count*4)==0,whole=beat%count==0;
            auto color=major?ccc4f(.41f,1.f,.83f,.78f):ccc4f(.65f,.51f,1.f,whole?.43f:.21f);
            auto y=size.height*.30f;
            m_beats->drawSegment({p.x,y},{p.x,y+(major?22.f:whole?14.f:7.f)},major?1.f:.58f,color);
        }
    }
    bool previewPlayer(PlayerObject* player) const {
        return m_preview && layer() && player && (player==layer()->m_player1 || player==layer()->m_player2);
    }
    void constrainPreview(PlayerObject* player) {
        if (!previewPlayer(player)) return;
        if (m_probe) player->setPosition(m_probe->position);
        else if (!layer()->m_isPlatformer && m_hasRoutePoint) player->setPosition(m_routePoint);
        if (m_probe || !layer()->m_isPlatformer) player->m_yVelocity=0;
        player->m_isOutOfBounds=false;
        hidePreviewPlayers();
    }
    void stepActor() {
        auto editor=layer();
        if (m_probe && editor && editor->m_player1) {constrainPreview(editor->m_player1);return;}
        if (!m_preview || !editor || editor->m_isPlatformer || !editor->m_player1 || !editor->m_started ||
            editor->m_playbackMode!=PlaybackMode::Playing) return;
        auto point=coordinate(m_songStart+elapsed())+m_routeOffset;
        if (std::isfinite(point.x+point.y) && std::abs(point.x)<2000000.f && std::abs(point.y)<2000000.f) {
            m_routePoint=point;m_hasRoutePoint=true;
            constrainPreview(editor->m_player1);
        }
    }
    template<class Update>
    void advance(float dt,Update update) {
        auto editor=layer();
        if (m_probe) {
            update(dt);
            if (editor && editor->m_playbackMode==PlaybackMode::Playing) dispatchProbe();
            return;
        }
        if (!m_preview || !editor || editor->m_playbackMode!=PlaybackMode::Playing || editor->m_isPlatformer) {update(dt);return;}
        if (m_seek) {
            if (m_seekDone) return;
            auto start=std::chrono::steady_clock::now();
            for (int i=0;i<24 && m_preview && m_seek && elapsed()+.006<*m_seek;++i) {
                update(float(std::clamp(*m_seek-elapsed(),1./120.,1./30.)));
                if (std::chrono::steady_clock::now()-start>std::chrono::milliseconds(6)) break;
            }
            if (!m_seek || !m_preview) return;
            auto done=elapsed()+.006>=*m_seek;
            auto stalled=elapsed()<=m_lastSeekTime+1.e-7 && ++m_stalled>=10;
            if (elapsed()>m_lastSeekTime+1.e-7) m_stalled=0;
            m_lastSeekTime=elapsed();
            m_seekDone=done || stalled;
            return;
        }
        std::optional<double> sample;
        if (!editor->m_audioPaused) if (auto audio=FMODAudioEngine::sharedEngine();audio && audio->isMusicPlaying(0)) {
            if (auto channel=audio->getActiveMusicChannel(0)) {
                FMOD::Sound* sound=nullptr;
                unsigned ms=0;
                if (channel->getCurrentSound(&sound)==FMOD_OK && sound && channel->getPosition(&ms,FMOD_TIMEUNIT_MS)==FMOD_OK) {
                    if (sound!=m_clockSound) {m_clockSound=sound;m_clock.reset();}
                    sample=ms*.001;
                }
            }
        }
        update(m_clock.tick(dt,elapsed(),sample));
    }
    bool togglePreview(StartPosObject* start=nullptr) {
        auto editor=layer();
        if (!editor || !editor->m_objectLayer) return false;
        if (m_preview) {
            if (seeking()) return false;
            m_clock.reset();m_clockSound=nullptr;
            m_ui->onPlaytest(nullptr);
            hidePreviewPlayers();
            return true;
        }
        if (testing() || !captureCameraTransform()) return false;
        if (start && (!editor->m_objects || !editor->m_objects->containsObject(start) || !start->m_startSettings)) return false;
        auto node=editor->m_objectLayer;
        m_previewState=PreviewState{viewOf(node),editor->m_previewMode,editor->m_previewShaders,editor->m_previewParticles,
            editor->m_previewAnimations,editor->m_hideGridOnPlay,
            editor->m_background?std::optional(viewOf(editor->m_background)):std::nullopt};
        resetMusic(true);
        m_preview=true;m_hasRoutePoint=false;m_previewTail=0.f;m_clock.reset();m_clockSound=nullptr;
        m_startMarker=start?WeakRef<StartPosObject>(start):WeakRef<StartPosObject>{};
        m_trace.clear();
        m_previewEnd=225.f;
        struct StartFlags {
            std::vector<std::pair<Ref<LevelSettingsObject>,bool>> items;
            ~StartFlags(){for(auto& [settings,old]:items) settings->m_disableStartPos=old;}
        } starts;
        for (unsigned i=0;editor->m_objects && i<editor->m_objects->count();++i) {
            auto obj=static_cast<GameObject*>(editor->m_objects->objectAtIndex(i));
            if (!obj) continue;
            if (obj->m_objectID==31) {
                auto marker=typeinfo_cast<StartPosObject*>(obj);
                auto settings=marker?marker->m_startSettings:nullptr;
                if (settings && settings->m_disableStartPos!=(marker!=start)) {
                    starts.items.emplace_back(Ref<LevelSettingsObject>(settings),settings->m_disableStartPos);
                    settings->m_disableStartPos=marker!=start;
                }
                continue;
            }
            auto x=obj->getPositionX();
            if (std::isfinite(x)) m_previewEnd=std::max(m_previewEnd,x+180.f);
        }
        editor->m_previewMode=true;editor->m_previewShaders=true;editor->m_previewParticles=true;editor->m_previewAnimations=true;
        editor->m_hideGridOnPlay=false;
        m_ui->onPlaytest(nullptr);
        if (!testing() || !editor->m_player1) {beforeStop();afterStop();return false;}
        if (start && editor->m_startPosObject!=start) {
            stopPreview();return false;
        }
        m_clockStart=editor->m_gameState.m_levelTime;
        auto initial=editor->m_player1->getPosition();
        m_songStart=timeAt(initial,start?start->m_startSettings->m_targetChannel:0,start?start->m_startSettings->m_targetOrder:0);
        m_routeOffset=start?initial-coordinate(m_songStart):CCPoint{};
        m_duration=std::clamp(timeAt({m_previewEnd,0.f})-m_songStart,0.,3600.);
        if (editor->m_isPlatformer && !m_probe) editor->m_player1->pushButton(PlayerButton::Right);
        if (editor->m_background && m_previewState->background) applyView(editor->m_background,*m_previewState->background);
        m_previewLine=m_probe?nullptr:CCDrawNode::create();
        if (m_previewLine) {m_previewLine->setID("akiomae.editor-tools/preview-playhead");addChild(m_previewLine);}
        m_locked=true;showSlider();bindWheel();paintCamera();hidePreviewPlayers();
        if (!m_probe) createSeekBar();
        return true;
    }
    void seekTo(double at) {
        if (!m_preview || m_probe || !layer() || layer()->m_isPlatformer || !std::isfinite(at) || m_duration<=0.) return;
        auto pause=m_seek?m_seekPaused:layer()->m_playbackMode==PlaybackMode::Paused;
        auto view=m_position;
        auto zoom=m_zoom;
        auto target=std::clamp(at,0.,m_duration);
        if (std::abs(elapsed()-target)<.025 && !m_seek) return;
        auto start=m_startMarker.lock();
        bool keepCamera=m_locked;
        stopPreview();
        if (!togglePreview(start.data())) return;
        if (keepCamera) {m_position=view;m_zoom=zoom;paintCamera();}
        else unlock();
        m_seek=target;m_seekPaused=pause;m_stalled=0;m_lastSeekTime=0.;
        muteSeek(true);
    }
    void stepPreview(float dt) {
        rhythm(dt);
        if (!m_preview) return;
        auto editor=layer();
        if (!testing() || !editor || !editor->m_player1) {beforeStop();afterStop();return;}
        hidePreviewPlayers();
        if (m_probe) {
            if (m_probe->failed) {
                stopPreview();
                Notification::create("El trigger ya no existe.",NotificationIcon::Warning)->show();
                return;
            }
            if (!m_probeHud) return;
            placeProbeHud();
            auto playing=editor->m_playbackMode==PlaybackMode::Playing;
            if (std::exchange(m_probeWasPlaying,playing)!=playing) m_probePause->setString(playing?"Pausa":"Reanudar");
            if (m_probe->started<0.) {
                if (playing && (m_previewTail+=std::clamp(dt,0.f,.1f))>5.f) {
                    stopPreview();
                    Notification::create("El editor no pudo arrancar la prueba.",NotificationIcon::Warning)->show();
                }
                return;
            }
            auto time=std::max(0.,elapsed()-m_probe->started);
            auto tenth=int(std::min(time,3600.)*10.);
            if (std::exchange(m_lastTenth,tenth)!=tenth) {
                m_probeTime->setString(fmt::format("{:.1f} s{}",time,m_probe->loop?" / BUCLE":"").c_str());
            }
            if (playing && !m_probe->loop && time>=m_probe->duration) stopPreview();
            return;
        }
        if (m_seekDone && m_seek) finishSeek();
        if (m_pending && !platform::held(platform::Key::LeftButton)) {
            auto target=*m_pending;m_pending.reset();
            seekTo(target);
            return;
        }
        auto time=elapsed();
        if (m_seekBar) {
            positionSeekBar();
            if (!m_pending) m_seekBar->setValue(float(std::clamp(time/m_duration,0.,1.)));
            auto show=m_pending.value_or(time);
            auto tenth=static_cast<int>(show*10.);
            if (std::exchange(m_lastTenth,tenth)!=tenth) {
                m_timeLabel->setString(fmt::format("{}  {}:{:02}.{}",m_seek?"BUSCANDO":"PREVIEW",tenth/600,(tenth/10)%60,tenth%10).c_str());
            }
        }
        auto player=editor->m_player1;
        if (m_previewLine) {
            m_previewLine->clear();
            auto size=CCDirector::sharedDirector()->getWinSize();
            auto xy=m_hasRoutePoint?m_routePoint:player->getPosition();
            auto pos=convertToNodeSpace(editor->m_objectLayer->convertToWorldSpace(xy));
            if (pos.x>=0 && pos.x<=size.width) {
                auto y=size.height*.26f;
                m_previewLine->drawSegment({pos.x,y},{pos.x,size.height-18},1.25f,ccc4f(1.f,.67f,.29f,.9f));
                m_previewLine->drawDot({pos.x,size.height-18},3.f,ccc4f(1.f,.78f,.49f,1.f));
            }
        }
        if (m_seek) return;
        if (editor->m_playbackMode==PlaybackMode::Playing &&
            (player->getPositionX()>=m_previewEnd || time>=3600.)) {
            m_previewTail+=std::clamp(dt,0.f,.10f);
            if (m_previewTail>1.5f) stopPreview();
        } else if (player->getPositionX()<m_previewEnd) m_previewTail=0.f;
    }
    void stopPreview() {if (m_preview && testing()) m_ui->onStopPlaytest(nullptr);}
    void beforeStop() {
        muteSeek(false);m_seek.reset();m_pending.reset();m_seekDone=false;
        if (m_probeHud) m_probeHud->removeFromParent();
        m_probeHud=nullptr;m_probePause=nullptr;m_probeTime=nullptr;
        if (m_preview) {
            auto editor=layer();
            if (editor && editor->m_player1 && editor->m_isPlatformer) editor->m_player1->releaseButton(PlayerButton::Right);
            if (m_previewLine) m_previewLine->removeFromParent();
            m_previewLine=nullptr;
            if (m_seekBar) m_seekBar->removeFromParent();
            if (m_timeLabel) m_timeLabel->removeFromParent();
            m_seekBar=nullptr;m_timeLabel=nullptr;
            if (editor && m_previewState) {
                editor->m_previewMode=m_previewState->mode;editor->m_previewShaders=m_previewState->shaders;
                editor->m_previewParticles=m_previewState->particles;editor->m_previewAnimations=m_previewState->animations;
                editor->m_hideGridOnPlay=m_previewState->hideGrid;
            }
            m_preview=false;m_hasRoutePoint=false;m_startMarker={};
        }
        unlock();
    }
    void afterStop() {
        m_probe.reset();
        if (!m_previewState) return;
        if (auto editor=layer();editor && editor->m_objectLayer) {
            auto node=editor->m_objectLayer;
            auto view=m_previewState->view;
            node->setPosition(view.position);node->setScaleX(view.sx);node->setScaleY(view.sy);
            node->setRotationX(view.rx);node->setRotationY(view.ry);
            editor->updateVisibility(0.f);
            if (editor->m_background && m_previewState->background) applyView(editor->m_background,*m_previewState->background);
        }
        m_previewState.reset();
    }
    template<class Update>
    void visibilityFromCamera(Update update,bool uncull=true) {
        auto editor=layer();
        if (!m_locked || !editor || !editor->m_objectLayer || !testing()) {update();return;}
        paintCamera();
        auto& state=editor->m_gameState;
#if GEODE_COMP_GD_VERSION == 22081
        auto& last=state.m_cameraPosition2;
#else
        auto& last=state.m_cameraLastPosition;
#endif
        struct Restore {
            LevelEditorLayer* editor;
            CCPoint& last;
            bool started,shake;
            float zoom,angle;
            CCPoint camera,savedLast;
            ~Restore() {
                auto& s=editor->m_gameState;
                editor->m_started=started;
                s.m_cameraShakeEnabled=shake;s.m_cameraZoom=zoom;s.m_cameraAngle=angle;
                s.m_cameraPosition=camera;last=savedLast;
            }
        } restore{editor,last,editor->m_started,state.m_cameraShakeEnabled,state.m_cameraZoom,state.m_cameraAngle,state.m_cameraPosition,last};
        auto origin=editor->m_objectLayer->convertToNodeSpace({0,0});
        if (!std::isfinite(origin.x) || !std::isfinite(origin.y)) {update();return;}
        // The visibility pass uses the object-layer viewport in editor mode before playback starts.
        // Switch only for that pass; camera triggers and the simulation retain their own state.
        if (uncull) editor->m_started=false;
        state.m_cameraShakeEnabled=false;state.m_cameraZoom=m_zoom;state.m_cameraAngle=0.f;
        state.m_cameraPosition=origin;last=origin;
        update();
    }
    void forgetOffsets() {
        if (m_hasOriginal) {
            for (std::size_t i=0;i<m_layers.size();++i) if (auto node=m_layers[i]) {
                auto const& state=m_before[i];
                node->setPosition(state.position);
                node->setScaleX(state.sx);node->setScaleY(state.sy);
                node->setRotationX(state.rx);node->setRotationY(state.ry);
            }
        }
        m_hasOriginal=false;
    }
    void paintCamera() {
        auto editor=layer();
        if (!m_locked || !editor || !editor->m_objectLayer || !testing()) return;
        if (!m_hasOriginal) {
            m_layers={editor->m_objectLayer,editor->m_inShaderObjectLayer,editor->m_aboveShaderObjectLayer};
            for (std::size_t i=0;i<m_layers.size();++i) if (auto node=m_layers[i])
                m_before[i]={node->getPosition(),node->getScaleX(),node->getScaleY(),node->getRotationX(),node->getRotationY()};
            m_hasOriginal=true;
        }
        for (auto node:m_layers) if (node && node->getParent()==editor->m_objectLayer->getParent()) {
            node->setPosition(m_position);
            node->setScale(m_zoom);
            node->setRotation(0.f);
        }
    }
    void unlock() {
        if (m_viewSlider && m_ui->m_positionSlider) m_ui->m_positionSlider->setVisible(m_showViewSlider);
        m_viewSlider=false;
        unbindWheel();forgetOffsets();m_locked=false;m_dragging=false;m_leftDrag=false;
    }
    bool toggleCamera() {
        if (m_locked) {unlock();refreshPausedView();return false;}
        if (!testing() || !captureCameraTransform()) return false;
        m_locked=true;showSlider();bindWheel();paintCamera();refreshPausedView();
        return true;
    }
    void pointer(float delta) {
        if (!testing()) { if (m_locked) unlock(); return; }
        if (!m_locked || !layer()->m_objectLayer || !foreground()) {m_dragging=false;m_leftDrag=false;return;}
        if (m_leftDrag) return;
        auto before=m_position;
        auto parent=layer()->m_objectLayer->getParent();
        auto mouse=geode::cocos::getMousePos();
        if (parent) mouse=parent->convertToNodeSpace(mouse);
        bool down=platform::held(platform::Key::MiddleButton);
        if (down && m_dragging) m_position=CCPoint{m_position.x+mouse.x-m_drag.x,m_position.y+mouse.y-m_drag.y};
        auto step=std::clamp(delta,0.f,.1f)*330.f;
        // Use Ctrl+arrows as an alternative to middle-drag.
        if (platform::held(platform::Key::Ctrl)) {
            if (platform::held(platform::Key::Left)) m_position.x+=step;
            if (platform::held(platform::Key::Right)) m_position.x-=step;
            if (platform::held(platform::Key::Down)) m_position.y+=step;
            if (platform::held(platform::Key::Up)) m_position.y-=step;
        }
        m_drag=mouse;
        m_dragging=down;
        if (before.x!=m_position.x || before.y!=m_position.y) {paintCamera();refreshPausedView();}
    }
    bool wheel(float y) {
        if (!std::isfinite(y) || y==0.f) return false;
        auto steps=std::clamp(std::abs(y)/120.f,1.f,4.f);
        return zoomAt(std::copysign(steps,-y),geode::cocos::getMousePos());
    }
    bool zoomCenter(bool closer) {
        auto size=CCDirector::sharedDirector()->getWinSize();
        return zoomAt(closer?1.f:-1.f,{size.width*.5f,size.height*.5f});
    }
    void resetMusic(bool resume) {
        if (m_musicPaused && resume && !m_wasPaused) {
            if (sameSound()) m_channel->setPaused(false);
            if (m_group) m_group->setPaused(false);
        }
        m_musicPaused=false;
        m_channel=nullptr;m_sound=nullptr;m_group=nullptr;
    }
    bool toggleMusic() {
        if (m_musicPaused) {resetMusic(true);return true;}
        auto editor=layer();
        if (!editor || !m_ui->m_isPlayingMusic || testing() || !editor->m_drawGridLayer) return false;
        auto audio=FMODAudioEngine::sharedEngine();
        if (!audio) return false;
        bool prior=false;
        if (auto channel=audio->getActiveMusicChannel(0)) {
            FMOD::Sound* song=nullptr;
            if (channel->getCurrentSound(&song)!=FMOD_OK || !song || channel->getPaused(&prior)!=FMOD_OK ||
                channel->setPaused(true)!=FMOD_OK) return false;
            m_sound=song; m_channel=channel;
        } else {
            auto group=audio->m_backgroundMusicChannel;
            if (!group || group->getPaused(&prior)!=FMOD_OK || group->setPaused(true)!=FMOD_OK) return false;
            m_group=group;
        }
        m_wasPaused=prior;
        m_musicTime=editor->m_drawGridLayer->m_musicTime;
        m_playbackTime=editor->m_drawGridLayer->m_playbackTime;
        m_musicPaused=true;
        return true;
    }
    bool freeze(DrawGridLayer* grid) {
        if (!m_musicPaused || !layer() || layer()->m_drawGridLayer!=grid) return false;
        if (!m_ui->m_isPlayingMusic || testing()) {resetMusic(true);return false;}
        grid->m_musicTime=m_musicTime;
        grid->m_playbackTime=m_playbackTime;
        return true;
    }
    void onExit() override {
        // Parent game layers can already be tearing down here.
        m_hasOriginal=false;
        m_locked=false;
        m_preview=false;m_previewState.reset();m_previewLine=nullptr;
        m_probe.reset();
        muteSeek(false);
        unbindWheel();
        resetMusic(true);
        CCNode::onExit();
    }
};
}
