#pragma once
#include <Geode/Geode.hpp>
#include <algorithm>
#include <array>
#include <string_view>

namespace picker::appearance {
inline constexpr std::array<unsigned,7> defaultColors{0x151221,0x302640,0x95EBDD,0x201A30,0x141726,0x000000,0xffffff};
inline constexpr std::array controls{"level-preview-play","level-preview-stop","camera-lock","camera-zoom-out",
    "camera-zoom-in","music-pause","group-bundle","ungroup-bundle","detach-selected-groups","trigger-inspector","capture-pose","layer-opacity-bar"};
inline auto& colors() {
    static auto data=[] {
        auto out=defaultColors;
        for (size_t i=0;i<out.size();++i) out[i]=geode::Mod::get()->getSavedValue<unsigned>("studio-color-"+std::to_string(i),out[i])&0xffffff;
        return out;
    }();
    return data;
}
inline unsigned tint(unsigned original) {
    for (size_t i=0;i<4;++i) if (defaultColors[i]==original) return colors()[i];
    return original;
}
inline void setColor(size_t i,unsigned color) {
    colors()[i]=color;
    geode::Mod::get()->setSavedValue("studio-color-"+std::to_string(i),color);
}
inline auto& canvasOpacity() {
    static auto data=[] {
        std::array<int,controls.size()> out{};
        for (size_t i=0;i<out.size();++i)
            out[i]=std::clamp(geode::Mod::get()->getSavedValue<int>(std::string("canvas-opacity/")+controls[i],100),0,100);
        return out;
    }();
    return data;
}
inline void setCanvasOpacity(size_t i,int opacity) {
    canvasOpacity()[i]=std::clamp(opacity,0,100);
    geode::Mod::get()->setSavedValue(std::string("canvas-opacity/")+controls[i],canvasOpacity()[i]);
}
inline auto& canvasEnabled() {
    static auto data=[] {
        std::array<bool,controls.size()> out{};
        for (size_t i=0;i<out.size();++i)
            out[i]=geode::Mod::get()->getSavedValue<bool>(std::string("canvas-enabled/")+controls[i],canvasOpacity()[i]>0);
        return out;
    }();
    return data;
}
inline void setCanvasEnabled(size_t i,bool enabled) {
    canvasEnabled()[i]=enabled;
    if (enabled && canvasOpacity()[i]==0) setCanvasOpacity(i,100);
    geode::Mod::get()->setSavedValue(std::string("canvas-enabled/")+controls[i],enabled);
}
inline int controlOpacity(std::string_view id) {
    auto it=std::ranges::find_if(controls,[&](auto key){return id==key;});
    if (it==controls.end()) return 100;
    auto i=it-controls.begin();
    return canvasEnabled()[i]?canvasOpacity()[i]:0;
}
inline bool& contextMenu() {
    static auto enabled=geode::Mod::get()->getSavedValue<bool>("selection-context-menu",false);
    return enabled;
}
inline void toggleContextMenu() {
    contextMenu()=!contextMenu();
    geode::Mod::get()->setSavedValue("selection-context-menu",contextMenu());
}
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
