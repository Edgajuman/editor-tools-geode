#pragma once

namespace picker::studio {
// Register a real Cocos delegate. Do not hook EditorUI's shared touch entrypoints:
// another delegate may enter the same native address with a different this pointer.
class EditorGestures final : public CCNode, public CCTouchDelegate {
    WeakRef<LevelEditorLayer> editor;
    CCTouch* captured=nullptr;
    enum class Mode { Camera, Keyframes, Objects, Stamp } mode=Mode::Camera;

    Ref<LevelEditorLayer> active() {
        auto level=editor.lock();
        return level.data() && level.data()==LevelEditorLayer::get() &&
            level->m_editorUI==getParent() ? level : Ref<LevelEditorLayer>{};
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
        } else if (auto transport=Transport::from(level.data())) transport->endDrag();
    }
    void onEnter() override {
        CCNode::onEnter();
        CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(this,-125,true);
    }
    void onExit() override {
        CCDirector::sharedDirector()->getTouchDispatcher()->removeDelegate(this);
        finish(captured);
        CCNode::onExit();
    }
    bool ccTouchBegan(CCTouch* touch,CCEvent*) override {
        if (!touch || captured || ChildPopup::isOpen() || PickerPanel::isOpen()) return false;
        auto level=active();
        if (!level || !level->m_objectLayer) return false;
        auto p=touch->getLocation();
        bool shift=(GetKeyState(VK_SHIFT)&0x8000)!=0,ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;
        if (auto stamp=CurveStampDraft::from(level.data());stamp && stamp->beginDrag(p,shift,ctrl)) mode=Mode::Stamp;
        else if (auto bend=ObjectCurveDraft::from(level.data());bend && bend->beginDrag(p,shift,ctrl)) mode=Mode::Objects;
        else if (auto recorder=Recorder::from(level.data());recorder && recorder->beginCurve(p,shift,ctrl)) mode=Mode::Keyframes;
        else if (auto transport=Transport::from(level.data());transport && transport->beginDrag(p)) mode=Mode::Camera;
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
        } else if (auto transport=Transport::from(level.data())) transport->moveDrag(p);
    }
    void ccTouchEnded(CCTouch* touch,CCEvent*) override {finish(touch);}
    void ccTouchCancelled(CCTouch* touch,CCEvent*) override {finish(touch);}
public:
    static void install(EditorUI* ui,LevelEditorLayer* layer) {
        auto node=new EditorGestures;
        if (!node->init()) {delete node;return;}
        node->editor=WeakRef<LevelEditorLayer>(layer);
        ui->addChild(node);
        node->release();
    }
};
}
