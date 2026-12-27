#pragma once
#include <Geode/Geode.hpp>
#include <GLES2/gl2.h>
#include "ColorMath.hpp"

namespace picker::win {
using namespace geode::prelude;
enum class State { Unavailable, Selecting, Selected, Cancelled };
struct Result {State state=State::Unavailable;RGB color{};};
inline bool gameWindow() {return CCDirector::get()->getRunningScene()!=nullptr;}

class GamePick final : public CCTouchDelegate {
    WeakRef<CCScene> scene;
    std::optional<CCPoint> pending;
    CCTouch* touch=nullptr;
    Result result{};
    bool registered=false;
    bool ccTouchBegan(CCTouch* input,CCEvent*) override {
        if (!input || touch || pending || result.state!=State::Selecting) return false;
        touch=input;return true;
    }
    void ccTouchEnded(CCTouch* input,CCEvent*) override {
        if (input==touch) {pending=input->getLocation();touch=nullptr;}
    }
    void ccTouchCancelled(CCTouch* input,CCEvent*) override {if (input==touch) touch=nullptr;}
public:
    bool begin(bool available,bool) {
        reset();
        auto current=CCDirector::get()->getRunningScene();
        if (!available || !current) return false;
        scene=WeakRef<CCScene>(current);result.state=State::Selecting;
        CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this,-1500,true);
        registered=true;return true;
    }
    Result poll() const {return result;}
    void reset() {
        if (std::exchange(registered,false)) CCDirector::get()->getTouchDispatcher()->removeDelegate(this);
        pending.reset();touch=nullptr;scene={};result={};
    }
    void frame() {
        if (result.state!=State::Selecting) return;
        auto director=CCDirector::get();
        if (scene.lock().data()!=director->getRunningScene()) {result.state=State::Cancelled;return;}
        if (!pending) return;
        auto point=*std::exchange(pending,std::nullopt);
        auto view=director->getWinSize();
        GLint viewport[4]{},alignment=4;
        glGetIntegerv(GL_VIEWPORT,viewport);
        if (view.width<=0 || view.height<=0 || viewport[2]<=0 || viewport[3]<=0) {
            result.state=State::Unavailable;return;
        }
        auto x=viewport[0]+std::clamp(int(point.x/view.width*viewport[2]),0,viewport[2]-1);
        auto y=viewport[1]+std::clamp(int(point.y/view.height*viewport[3]),0,viewport[3]-1);
        std::array<GLubyte,4> rgba{};
        glGetIntegerv(GL_PACK_ALIGNMENT,&alignment);
        glPixelStorei(GL_PACK_ALIGNMENT,1);
        glReadPixels(x,y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
        glPixelStorei(GL_PACK_ALIGNMENT,alignment);
        result={State::Selected,RGB{rgba[0],rgba[1],rgba[2]}};
    }
};

struct DesktopPick {
    bool begin(bool,bool) {return false;}
    Result poll() const {return {};}
    void stop() {}
};
}
