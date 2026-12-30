#pragma once

namespace picker::studio {
// Register a real Cocos delegate. Do not hook EditorUI's shared touch entrypoints:
// another delegate may enter the same native address with a different this pointer.
class EditorGestures final : public CCNode, public CCTouchDelegate {
    CCTouch* captured=nullptr;
    bool registered=false;
    enum class Mode { Camera, Keyframes, Objects, Stamp, Spectrum } mode=Mode::Camera;

    Ref<LevelEditorLayer> active() {
        auto level=LevelEditorLayer::get();
        if (!level || level!=getParent() || !level->m_editorUI || !isRunning()) return {};
        auto director=CCDirector::get();
        if (director->getNextScene()) return {};
        for (CCNode* node=level;node;node=node->getParent())
            if (node==director->getRunningScene()) return Ref<LevelEditorLayer>(level);
        return {};
    }
    static bool overControl(CCNode* node,CCPoint point,int depth) {
        if (!node || !node->isVisible() || depth<0) return false;
        if (auto item=typeinfo_cast<CCMenuItem*>(node)) {
            auto size=item->getContentSize();
            return item->isEnabled() && CCRectMake(0,0,size.width,size.height).containsPoint(item->convertToNodeSpace(point));
        }
        if (auto slider=typeinfo_cast<Slider*>(node)) {
            auto size=slider->getContentSize();
            return CCRectMake(0,0,size.width,size.height).containsPoint(slider->convertToNodeSpace(point));
        }
        if (typeinfo_cast<FLAlertLayer*>(node)) return true;
        auto children=node->getChildren();
        for (unsigned i=0;children && i<children->count();++i)
            if (overControl(typeinfo_cast<CCNode*>(children->objectAtIndex(i)),point,depth-1)) return true;
        return false;
    }
    void finish(CCTouch* touch) {
        if (!captured || captured!=touch) return;
        captured=nullptr;
        auto level=active();
        if (!level) return;
        if (mode==Mode::Keyframes) {
            if (auto recorder=Recorder::from(level.data())) recorder->endCurve();
        } else if (mode==Mode::Objects) {
            if (auto curve=ObjectCurveDraft::from(level.data())) curve->endDrag();
        } else if (mode==Mode::Stamp) {
            if (auto stamp=CurveStampDraft::from(level.data())) stamp->endDrag();
        } else if (mode==Mode::Spectrum) {
            if (auto spectrum=SpectrumCanvas::from(level.data())) spectrum->end();
        } else if (auto transport=Transport::from(level.data())) transport->endDrag();
    }
    bool needsDelegate() {
        auto level=active();
        if (!level || ChildPopup::isOpen() || PickerPanel::isOpen() || level->m_editorUI->m_isPaused) return false;
        auto transport=Transport::from(level.data());
        auto stamp=CurveStampDraft::from(level.data());
        auto bend=ObjectCurveDraft::from(level.data());
        auto recorder=Recorder::from(level.data());
        auto spectrum=SpectrumCanvas::from(level.data());
        return (transport && transport->wantsCanvasInput()) || (stamp && stamp->isEditing()) ||
            (bend && bend->active()) || (recorder && recorder->curveEditing) || (spectrum && spectrum->active());
    }
    bool exiting=false;
    void refresh(float) {
        if (exiting || captured) return;
        if (needsDelegate()) {
            if (!registered) {
                CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this,-125,true);
                registered=true;
            }
        } else dropDelegate();
    }
    void onEnter() override {
        CCNode::onEnter();exiting=false;
        schedule(schedule_selector(EditorGestures::refresh),.055f);
    }
    void dropDelegate() {
        if (registered) {
            registered=false;
            CCDirector::sharedDirector()->getTouchDispatcher()->removeDelegate(this);
        }
    }
    void onExitTransitionDidStart() override {
        exiting=true;captured=nullptr;dropDelegate();
        CCNode::onExitTransitionDidStart();
    }
    void onExit() override {
        exiting=true;captured=nullptr;dropDelegate();
        unschedule(schedule_selector(EditorGestures::refresh));
        CCNode::onExit();
    }
    bool ccTouchBegan(CCTouch* touch,CCEvent*) override {
        if (!touch || captured || ChildPopup::isOpen() || PickerPanel::isOpen()) return false;
        auto level=active();
        if (!level || !level->m_objectLayer) return false;
        auto p=touch->getLocation();
        auto ui=level->m_editorUI;
        if (ui->m_isPaused || (p.y<ui->m_toolbarHeight && !ui->m_uiHidden)) return false;
        auto transport=Transport::from(level.data());
        auto stamp=CurveStampDraft::from(level.data());
        auto bend=ObjectCurveDraft::from(level.data());
        auto recorder=Recorder::from(level.data());
        auto spectrum=SpectrumCanvas::from(level.data());
        if ((!transport || !transport->wantsCanvasInput()) && (!stamp || !stamp->isEditing()) &&
            (!bend || !bend->active()) && (!recorder || !recorder->curveEditing) && (!spectrum || !spectrum->active())) return false;
        if (overControl(ui,p,7)) return false;
        for (auto id:{"akiomae.editor-tools/stamp-canvas","akiomae.editor-tools/keyframe-canvas-controls",
            "akiomae.editor-tools/local-art","akiomae.editor-tools/spectrum-overlay"})
            if (overControl(level->m_objectLayer->getChildByID(id),p,5)) return false;
        bool shift=platform::held(platform::Key::Shift),ctrl=platform::held(platform::Key::Ctrl);
        if (spectrum && spectrum->begin(p)) mode=Mode::Spectrum;
        else if (stamp && stamp->beginDrag(p,shift,ctrl)) mode=Mode::Stamp;
        else if (bend && bend->beginDrag(p,shift,ctrl)) mode=Mode::Objects;
        else if (recorder && recorder->beginCurve(p,shift,ctrl)) mode=Mode::Keyframes;
        else if (transport && transport->beginDrag(p)) mode=Mode::Camera;
        else return false;
        captured=touch;return true;
    }
    void ccTouchMoved(CCTouch* touch,CCEvent*) override {
        if (!touch || touch!=captured) return;
        auto level=active();
        if (!level || !level->m_objectLayer) return;
        auto p=touch->getLocation();
        if (mode==Mode::Keyframes) {
            if (auto recorder=Recorder::from(level.data())) recorder->dragCurve(p);
        } else if (mode==Mode::Objects) {
            if (auto curve=ObjectCurveDraft::from(level.data())) curve->drag(p);
        } else if (mode==Mode::Stamp) {
            if (auto stamp=CurveStampDraft::from(level.data())) stamp->drag(p);
        } else if (mode==Mode::Spectrum) {
            if (auto spectrum=SpectrumCanvas::from(level.data())) spectrum->drag(p);
        } else if (auto transport=Transport::from(level.data())) transport->moveDrag(p);
    }
    void ccTouchEnded(CCTouch* touch,CCEvent*) override {finish(touch);}
    void ccTouchCancelled(CCTouch* touch,CCEvent*) override {finish(touch);}
public:
    static void install(LevelEditorLayer* layer) {
        if (!layer) return;
        auto node=new EditorGestures;
        if (!node->init()) {delete node;return;}
        // Editor Touch API attaches its forwarder directly to the editor at
        // z=99. Geode 6 compares scene Z before legacy touch priority.
        layer->addChild(node,100);
        node->release();
    }
};
}
