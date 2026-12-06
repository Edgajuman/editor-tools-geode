#pragma once

#include "TitleBeat.hpp"
#include <Geode/binding/MenuLayer.hpp>
#include <windows.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <memory>

namespace picker::audio {
using namespace geode::prelude;

struct ReleaseCom {
    template<class T> void operator()(T* value) const {if (value) value->Release();}
};
template<class T> using ComPtr=std::unique_ptr<T,ReleaseCom>;
class SessionMeter {
    std::vector<ComPtr<IAudioMeterInformation>> meters;
    bool initialized=false,uninitialize=false;
    static void collect(IMMDevice* device,std::vector<ComPtr<IAudioMeterInformation>>& found) {
        IAudioSessionManager2* raw=nullptr;
        if (FAILED(device->Activate(__uuidof(IAudioSessionManager2),CLSCTX_INPROC_SERVER,nullptr,
            reinterpret_cast<void**>(&raw))) || !raw) return;
        ComPtr<IAudioSessionManager2> manager(raw);
        IAudioSessionEnumerator* all=nullptr;
        if (FAILED(manager->GetSessionEnumerator(&all)) || !all) return;
        ComPtr<IAudioSessionEnumerator> sessions(all);
        int count=0;
        if (FAILED(sessions->GetCount(&count))) return;
        auto pid=GetCurrentProcessId();
        for (int i=0;i<std::min(count,384) && found.size()<16;++i) {
            IAudioSessionControl* cursor=nullptr;
            if (FAILED(sessions->GetSession(i,&cursor)) || !cursor) continue;
            ComPtr<IAudioSessionControl> control(cursor);
            AudioSessionState state{};
            if (FAILED(control->GetState(&state)) || state==AudioSessionStateExpired) continue;
            IAudioSessionControl2* unique=nullptr;
            if (FAILED(control->QueryInterface(__uuidof(IAudioSessionControl2),reinterpret_cast<void**>(&unique))) || !unique) continue;
            ComPtr<IAudioSessionControl2> info(unique);
            DWORD owner=0;
            if (info->GetProcessId(&owner)!=S_OK || owner!=pid) continue;
            IAudioMeterInformation* meter=nullptr;
            if (SUCCEEDED(control->QueryInterface(__uuidof(IAudioMeterInformation),reinterpret_cast<void**>(&meter))) && meter)
                found.emplace_back(meter);
        }
    }
public:
    void refresh() {
        if (!initialized) {
            auto result=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
            if (FAILED(result) && result!=RPC_E_CHANGED_MODE) return;
            initialized=true;uninitialize=SUCCEEDED(result);
        }
        IMMDeviceEnumerator* raw=nullptr;
        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,
            __uuidof(IMMDeviceEnumerator),reinterpret_cast<void**>(&raw))) || !raw) return;
        ComPtr<IMMDeviceEnumerator> devices(raw);
        IMMDeviceCollection* list=nullptr;
        if (FAILED(devices->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE,&list)) || !list) return;
        ComPtr<IMMDeviceCollection> endpoints(list);
        UINT count=0;
        if (FAILED(endpoints->GetCount(&count))) return;
        std::vector<ComPtr<IAudioMeterInformation>> found;
        for (UINT i=0;i<std::min(count,12u);++i) {
            IMMDevice* entry=nullptr;
            if (SUCCEEDED(endpoints->Item(i,&entry)) && entry) {
                ComPtr<IMMDevice> device(entry);collect(device.get(),found);
            }
        }
        if (!found.empty()) meters=std::move(found);
    }
    float peak() {
        float value=0.f;
        std::erase_if(meters,[&](auto const& meter) {
            float sample=0.f;
            if (FAILED(meter->GetPeakValue(&sample))) return true;
            if (std::isfinite(sample)) value=std::max(value,sample);
            return false;
        });
        return std::clamp(value,0.f,1.f);
    }
    bool empty() const {return meters.empty();}
    void reset() {
        meters.clear();
        if (std::exchange(uninitialize,false)) CoUninitialize();
        initialized=false;
    }
    ~SessionMeter() {reset();}
};

class MenuTitlePulse final : public CCNode {
    static inline MenuTitlePulse* instance=nullptr;
    std::optional<WeakRef<CCSprite>> sprite;
    SessionMeter meter;
    TitleBeat beat;
    float elapsed=3.f,query=1.f,signal=0.f,lastX=0.f,lastY=0.f,baseX=1.f,baseY=1.f;
    float strength=1.f,sensitivity=.65f,quiet=0.f;
    bool enabled=false,controlled=false;

    static bool same(float lhs,float rhs) {return std::abs(lhs-rhs)<.002f;}
    CCSprite* title() {
        auto menu=getParent();
        if (!menu) return nullptr;
        if (auto identified=typeinfo_cast<CCSprite*>(menu->getChildByID("main-title"))) return identified;
        auto frame=CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName("GJ_logo_001.png");
        auto nodes=menu->getChildren();
        for (unsigned i=0;frame && nodes && i<nodes->count();++i) {
            auto image=typeinfo_cast<CCSprite*>(nodes->objectAtIndex(i));
            if (image && image->getTexture()==frame->getTexture() &&
                image->getTextureRect().equals(frame->getRect())) return image;
        }
        return nullptr;
    }
    void restore() {
        if (auto image=sprite?sprite->lock():Ref<CCSprite>{};controlled && image.data()) {
            if (same(image->getScaleX(),lastX)) image->setScaleX(baseX);
            if (same(image->getScaleY(),lastY)) image->setScaleY(baseY);
        }
        controlled=false;
    }
    void step(float dt) {
        if (!enabled || !std::isfinite(dt) || dt<=0.f) return;
        elapsed+=dt;
        auto image=sprite?sprite->lock():Ref<CCSprite>{};
        if (!image.data() || image->getParent()!=getParent()) {
            restore();
            if (elapsed<.55f) return;
            auto found=title();
            if (!found) {elapsed=0.f;return;}
            sprite.emplace(found);image=sprite->lock();
        }
        query+=dt;
        if (query>=.025f) {query=std::fmod(query,.025f);signal=meter.peak();}
        quiet=signal>.0005f?0.f:quiet+dt;
        if (elapsed>=(meter.empty() || quiet>.80f?1.1f:5.f)) {meter.refresh();elapsed=0.f;}
        auto scale=beat.advance(signal,dt,strength,sensitivity);
        auto x=image->getScaleX(),y=image->getScaleY();
        if (!controlled || !same(x,lastX)) baseX=x;
        if (!controlled || !same(y,lastY)) baseY=y;
        if (!controlled && scale<=1.0005f) return;
        lastX=baseX*scale;lastY=baseY*scale;controlled=true;
        image->setScaleX(lastX);image->setScaleY(lastY);
    }
    void applyTuning() {
        auto mod=Mod::get();
        strength=std::clamp<float>(float(mod->getSettingValue<int64_t>("title-pulse-strength"))*.01f,0.f,2.f);
        sensitivity=std::clamp<float>(float(mod->getSettingValue<int64_t>("title-pulse-sensitivity"))*.01f,.1f,1.f);
    }
    void applySetting(bool active) {
        if (std::exchange(enabled,active)==active) return;
        if (active) {
            elapsed=5.f;query=1.f;quiet=0.f;applyTuning();
            schedule(schedule_selector(MenuTitlePulse::step),0.f);
        } else {
            unschedule(schedule_selector(MenuTitlePulse::step));
            restore();beat.reset();meter.reset();signal=0.f;
        }
    }
public:
    static void install(MenuLayer* parent) {
        auto node=new MenuTitlePulse;
        if (!node->init()) {delete node;return;}
        node->setID("akiomae.color-picker/menu-title-pulse");
        parent->addChild(node);
        instance=node;
        node->applySetting(Mod::get()->getSettingValue<bool>("title-pulse"));
        node->release();
    }
    static void updateOption(bool value) {if (instance) instance->applySetting(value);}
    static void updateTuning() {if (instance) instance->applyTuning();}
    void onExit() override {
        if (instance==this) instance=nullptr;
        applySetting(false);
        CCNode::onExit();
    }
};
}
