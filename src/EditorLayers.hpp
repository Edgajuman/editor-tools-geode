#pragma once

#include <array>
#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace picker::studio {
using namespace geode::prelude;

// Non-destructive opacity per native editor layer.
// The opacity is written to the object and to every sprite child (colour
// sprites are separate nodes, which is why setting only the object looked like
// nothing happened), and the values are stored per level.
class LayerOpacity final : public CCNode {
    struct Entry {
        WeakRef<CCSprite> node;
        GLubyte opacity=255;
    };
    EditorUI* m_ui=nullptr;
    std::array<float,100> m_opacity{};
    std::unordered_map<GameObject*,std::vector<Entry>> m_original;
    bool m_enabled=false;
    std::string m_level;

    static std::string levelKey(LevelEditorLayer* editor) {
        auto level=editor?editor->m_level:nullptr;
        if (!level) return "none";
        auto name=std::string(level->m_levelName.c_str()).substr(0,24);
        return fmt::format("{}-{}",static_cast<int>(level->m_levelID),name);
    }
    std::string key(unsigned index) const {return fmt::format("layer-opacity/{}/{}",m_level,index);}
    static void collect(CCNode* node,std::vector<Entry>& out) {
        if (auto sprite=typeinfo_cast<CCSprite*>(node)) out.push_back({WeakRef<CCSprite>(sprite),sprite->getOpacity()});
        if (auto children=node->getChildren()) for (unsigned i=0;i<children->count();++i)
            collect(static_cast<CCNode*>(children->objectAtIndex(i)),out);
    }
    void restore() {
        for (auto const& pair:m_original)
            for (auto const& entry:pair.second) if (auto sprite=entry.node.lock()) sprite->setOpacity(entry.opacity);
        m_original.clear();
    }
    void apply() {
        auto editor=m_ui?m_ui->m_editorLayer:nullptr;
        if (!editor || !editor->m_objects || !m_enabled || editor->m_playbackMode!=PlaybackMode::Not) {
            restore();
            return;
        }
        std::unordered_set<GameObject*> present;
        present.reserve(editor->m_objects->count());
        for (unsigned i=0;i<editor->m_objects->count();++i) {
            auto object=static_cast<GameObject*>(editor->m_objects->objectAtIndex(i));
            if (!object) continue;
            present.insert(object);
            auto found=m_original.find(object);
            if (found==m_original.end()) {
                std::vector<Entry> entries;
                collect(object,entries);
                found=m_original.emplace(object,std::move(entries)).first;
            }
            auto layer=static_cast<unsigned>(std::clamp(static_cast<int>(object->m_editorLayer),0,99));
            auto factor=m_opacity[layer];
            for (auto const& entry:found->second) if (auto sprite=entry.node.lock())
                sprite->setOpacity(static_cast<GLubyte>(std::lround(entry.opacity*factor)));
        }
        for (auto it=m_original.begin();it!=m_original.end();) {
            if (present.contains(it->first)) {++it;continue;}
            for (auto const& entry:it->second) if (auto sprite=entry.node.lock()) sprite->setOpacity(entry.opacity);
            it=m_original.erase(it);
        }
    }
    void tick(float) {if (m_enabled) apply();}
public:
    static LayerOpacity* install(EditorUI* ui) {
        if (!ui) return nullptr;
        if (auto current=static_cast<LayerOpacity*>(ui->getChildByID("akiomae.color-picker/layer-opacity"))) return current;
        auto node=new LayerOpacity;
        if (!node->init()) {delete node;return nullptr;}
        node->m_ui=ui;
        node->m_level=levelKey(ui->m_editorLayer);
        node->m_enabled=Mod::get()->getSavedValue<bool>(fmt::format("layer-onion/{}",node->m_level),false);
        for (unsigned i=0;i<node->m_opacity.size();++i)
            node->m_opacity[i]=float(std::clamp(Mod::get()->getSavedValue<double>(node->key(i),1.),0.,1.));
        node->setID("akiomae.color-picker/layer-opacity");
        ui->addChild(node);
        node->schedule(schedule_selector(LayerOpacity::tick),.2f);
        node->release();
        return node;
    }
    static LayerOpacity* from(LevelEditorLayer* layer) {
        auto ui=layer?layer->m_editorUI:nullptr;
        return ui?static_cast<LayerOpacity*>(ui->getChildByID("akiomae.color-picker/layer-opacity")):nullptr;
    }
    bool enabled() const {return m_enabled;}
    float opacity(unsigned index) const {return index<m_opacity.size()?m_opacity[index]:1.f;}
    void setEnabled(bool value) {
        m_enabled=value;
        Mod::get()->setSavedValue<bool>(fmt::format("layer-onion/{}",m_level),value);
        if (!value) restore(); else apply();
    }
    void setOpacity(unsigned index,float value) {
        if (index>=m_opacity.size()) return;
        value=std::clamp(value,0.f,1.f);
        m_opacity[index]=value;
        Mod::get()->setSavedValue<double>(key(index),value);
        if (m_enabled) apply();
    }
    void onExit() override {
        restore();
        CCNode::onExit();
    }
};
}
