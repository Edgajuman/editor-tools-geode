#pragma once

namespace picker::saveplay {

enum class Target { Play, Editor, Menu };
enum class Phase { Waiting, Requested, Building, Failed, Leaving };

struct Flow {
    static constexpr double fallbackDelay=1.5;
    static constexpr double recoveryDelay=8.;

    Phase phase=Phase::Waiting;
    Target target=Target::Play;
    double since=0.;
    bool controls=false;

    void nativeReady() {
        if (phase==Phase::Waiting) phase=Phase::Requested;
    }

    bool request(Target destination,double now) {
        if (phase==Phase::Building || phase==Phase::Leaving) return false;
        if (phase==Phase::Requested && target==destination) return false;
        target=destination;
        phase=Phase::Requested;
        since=now;
        return true;
    }

    bool poll(double now,bool atLoadingScene,bool sourceReleased) {
        if (!atLoadingScene || phase==Phase::Building || phase==Phase::Leaving) return false;
        if (phase==Phase::Waiting && sourceReleased && now-since>=fallbackDelay) phase=Phase::Requested;
        if (phase==Phase::Failed || now-since>=recoveryDelay) controls=true;
        if (phase!=Phase::Requested || (!sourceReleased && target!=Target::Menu)) return false;
        phase=Phase::Building;
        return true;
    }

    void finish(bool replaced) {
        phase=replaced?Phase::Leaving:Phase::Failed;
        if (!replaced) controls=true;
    }
};

}
