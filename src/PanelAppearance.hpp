#pragma once
#include <Geode/Geode.hpp>
#include <algorithm>

namespace picker::appearance {
enum class Part { Native, Studio, Scrim };
struct Values {int native=100,studio=100,scrim=100;};
inline Values& values() {
    static Values v=[] {
        auto mod=geode::Mod::get();
        return Values{std::clamp(mod->getSavedValue<int>("panel-native-opacity",100),15,100),
            std::clamp(mod->getSavedValue<int>("panel-studio-opacity",100),15,100),
            std::clamp(mod->getSavedValue<int>("panel-scrim-opacity",100),0,100)};
    }();
    return v;
}
inline int get(Part part) {
    auto const& v=values();
    return part==Part::Native?v.native:part==Part::Studio?v.studio:v.scrim;
}
inline GLubyte scale(GLubyte base,Part part) {return GLubyte((int(base)*get(part)+50)/100);}
inline void set(Part part,int value) {
    auto& v=values();
    auto& target=part==Part::Native?v.native:part==Part::Studio?v.studio:v.scrim;
    value=std::clamp(value,part==Part::Scrim?0:15,100);
    target=value;
}
inline void save() {
    auto const& v=values();auto mod=geode::Mod::get();
    mod->setSavedValue("panel-native-opacity",v.native);
    mod->setSavedValue("panel-studio-opacity",v.studio);
    mod->setSavedValue("panel-scrim-opacity",v.scrim);
}
}
