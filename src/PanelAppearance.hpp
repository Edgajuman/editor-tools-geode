#pragma once
#include <Geode/Geode.hpp>
#include <algorithm>
#include <array>
#include <map>
#include <string_view>

namespace picker::appearance {
inline constexpr auto dockHome="akiomae.editor-tools/open";
inline constexpr auto triggerProbe="akiomae.editor-tools/trigger-test";
inline constexpr auto triggerCopy="akiomae.editor-tools/trigger-value-copy";
inline constexpr auto triggerPaste="akiomae.editor-tools/trigger-value-paste";
inline constexpr auto triggerReset="akiomae.editor-tools/trigger-value-default";
inline constexpr auto frameEye="single-frame-eye";
inline constexpr auto updateButton="release-update";
inline constexpr auto creditsButton="editor-credits";
struct Outline {unsigned color=0xbf9aff;int opacity=100;};
enum class Stroke { Panel, Button, Success, Control };
inline Outline defaultOutline(Stroke scope) {return {scope==Stroke::Panel?0x37304bu:0xbf9affu,100};}
inline auto& outlines() {
    static auto data=[] {
        std::array<Outline,4> out{};
        for (unsigned i=0;i<out.size();++i) {
            auto key=fmt::format("theme-outline/{}",i);auto mod=geode::Mod::get();
            out[i]={mod->getSavedValue<unsigned>(key+"/color",defaultOutline(Stroke(i)).color)&0xffffff,
                std::clamp(mod->getSavedValue<int>(key+"/opacity",100),0,100)};
        } return out;
    }();return data;
}
inline void setOutline(Stroke scope,Outline value) {
    auto i=unsigned(scope);outlines()[i]=value;
    auto key=fmt::format("theme-outline/{}",i);auto mod=geode::Mod::get();
    mod->setSavedValue(key+"/color",value.color);mod->setSavedValue(key+"/opacity",value.opacity);
}
struct DockStyle {
    unsigned background=0x211c36,ink=0xeae3ff;int opacity=100;unsigned border=0xbf9aff;int borderOpacity=100;bool visible=true;
    friend bool operator==(DockStyle const&,DockStyle const&)=default;
};
inline auto& dockStyles() {static std::map<std::string,DockStyle,std::less<>> values;return values;}
inline DockStyle dockStyle(std::string_view id) {
    auto& styles=dockStyles();
    if (auto it=styles.find(id);it!=styles.end()) return it->second;
    auto key=std::string("dock-style/")+std::string(id);
    auto mod=geode::Mod::get();
    auto style=DockStyle{mod->getSavedValue<unsigned>(key+"/background",0x211c36)&0xffffff,
        mod->getSavedValue<unsigned>(key+"/ink",0xeae3ff)&0xffffff,
        std::clamp(mod->getSavedValue<int>(key+"/opacity",100),10,100),
        mod->getSavedValue<unsigned>(key+"/border",0xbf9aff)&0xffffff,
        std::clamp(mod->getSavedValue<int>(key+"/border-opacity",100),0,100),
        mod->getSavedValue<bool>(key+"/visible",true)};
    styles.emplace(std::string(id),style);return style;
}
inline unsigned dockRevision=0;
inline void setDockStyle(std::string_view id,DockStyle style) {
    dockStyles().insert_or_assign(std::string(id),style);++dockRevision;
    auto key=std::string("dock-style/")+std::string(id);
    geode::Mod::get()->setSavedValue(key+"/background",style.background);
    geode::Mod::get()->setSavedValue(key+"/ink",style.ink);
    geode::Mod::get()->setSavedValue(key+"/opacity",style.opacity);
    geode::Mod::get()->setSavedValue(key+"/border",style.border);
    geode::Mod::get()->setSavedValue(key+"/border-opacity",style.borderOpacity);
    geode::Mod::get()->setSavedValue(key+"/visible",style.visible);
}
inline constexpr std::array iconNames{"Clásico","Contorno","Duotono","Sólido","Técnico"};
inline int& iconStyle() {
    static auto style=std::clamp(geode::Mod::get()->getSavedValue<int>("editor-icon-style",0),0,int(iconNames.size())-1);
    return style;
}
inline void setIconStyle(int style) {
    iconStyle()=std::clamp(style,0,int(iconNames.size())-1);++dockRevision;
    geode::Mod::get()->setSavedValue("editor-icon-style",iconStyle());
}
inline bool& framePanelsHidden() {
    static auto hidden=geode::Mod::get()->getSavedValue<bool>("single-frame-panels-hidden",false);
    return hidden;
}
inline void setFramePanelsHidden(bool hidden) {
    framePanelsHidden()=hidden;
    geode::Mod::get()->setSavedValue("single-frame-panels-hidden",hidden);
}
inline bool& checkForUpdates() {
    static auto enabled=geode::Mod::get()->getSavedValue<bool>("check-release-updates",true);
    return enabled;
}
inline bool& updatePopups() {
    static auto enabled=geode::Mod::get()->getSavedValue<bool>("show-release-popups",true);
    return enabled;
}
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
