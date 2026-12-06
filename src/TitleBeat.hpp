#pragma once

#include <algorithm>
#include <cmath>

namespace picker::audio {
class TitleBeat {
    float envelope=0.f,flux=0.f,pulse=0.f,visible=0.f;
    float quiet=1.f,audible=0.f,sinceBeat=10.f,sinceOnset=10.f,period=.50f;
    bool active=false;
    static float approach(float a,float b,float dt,float speed) {
        return std::lerp(a,b,1.f-std::exp(-dt*speed));
    }
public:
    void reset() {*this=TitleBeat{};}
    float advance(float peak,float dt,float strength=1.f,float sensitivity=.65f) {
        strength=std::isfinite(strength)?std::clamp(strength,0.f,2.f):1.f;
        sensitivity=std::isfinite(sensitivity)?std::clamp(sensitivity,.1f,1.f):.65f;
        if (!std::isfinite(dt) || dt<=0.f) return 1.f+visible*.155f*strength;
        dt=std::min(dt,.1f);
        peak=std::isfinite(peak)?std::clamp(peak,0.f,1.f):0.f;
        auto level=std::sqrt(peak);
        auto previous=envelope;
        envelope=approach(envelope,level,dt,level>envelope?25.f:15.f);
        auto edge=std::max(0.f,envelope-previous)/dt;
        auto threshold=std::max(std::lerp(.91f,.26f,sensitivity),flux*std::lerp(3.1f,1.85f,sensitivity));
        flux=approach(flux,edge,dt,2.9f);
        sinceBeat+=dt;sinceOnset+=dt;
        pulse*=std::exp(-dt*5.9f);
        auto detected=peak>=std::lerp(.004f,.00074f,sensitivity);
        if (detected) {
            audible=std::min(.25f,audible+dt);quiet=0.f;
        } else {
            quiet+=dt;
            if (quiet>.23f) {active=false;audible=0.f;}
        }
        if (!active && audible>=.075f && detected) {
            active=true;
            sinceBeat=0.f;
            pulse=std::max(pulse,.66f);
        }
        if (active && detected && edge>threshold && sinceOnset>.245f) {
            if (sinceOnset<1.55f) {
                auto interval=sinceOnset;
                if (interval>period*1.66f) interval*=.5f;
                if (interval>=.28f && interval<=.85f) period=std::lerp(period,interval,.27f);
            }
            sinceOnset=0.f;
            if (sinceBeat>.20f) {
                sinceBeat=0.f;
                pulse=std::max(pulse,std::clamp(.64f+edge*.16f,.68f,1.f));
            }
        }
        if (active && detected && sinceBeat>=period+(.04f*(sinceOnset<1.25f))) {
            sinceBeat=0.f;
            pulse=std::max(pulse,std::clamp(.58f+envelope*.42f,.62f,.91f));
        }
        if (!active && quiet>1.75f) {
            period=.5f;sinceOnset=10.f;
        }
        auto target=active?pulse:0.f;
        visible=approach(visible,target,dt,target>visible?43.f:14.f);
        if (!active && visible<.0001f) visible=0.f;
        return 1.f+visible*.155f*strength;
    }
};
}
