#pragma once

#include <array>
#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace picker::studio {
using namespace geode::prelude;

class LayerOpacity final : public CCNode {
    struct Original {
        WeakRef<GameObject> object;
        GLubyte opacity=255;
    };
    EditorUI* m_ui=nullptr;
    std::array<float,100> m_opacity{};
    std::unordered_map<GameObject*,Original> m_original;
    bool m_enabled=false;

    static std::string key(unsigned index) {return fmt::format("editor-layer-opacity-{}",index);}
    void restore() {
        for (auto const& pair:m_original) {
            auto object=pair.second.object.lock();
            if (object.data()) object->setOpacity(pair.second.opacity);
        }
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
            auto it=m_original.try_emplace(object,Original{WeakRef<GameObject>(object),object->getOpacity()}).first;
            if (!it->second.object.lock()) it->second=Original{WeakRef<GameObject>(object),object->getOpacity()};
            auto layer=static_cast<unsigned>(std::clamp(static_cast<int>(object->m_editorLayer),0,99));
            object->setOpacity(static_cast<GLubyte>(std::lround(it->second.opacity*m_opacity[layer])));
        }
        for (auto it=m_original.begin();it!=m_original.end();) {
            if (present.contains(it->first)) {++it;continue;}
            auto object=it->second.object.lock();
            if (object.data()) object->setOpacity(it->second.opacity);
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
        node->m_enabled=Mod::get()->getSavedValue<bool>("editor-layer-onion-enabled",false);
        for (unsigned i=0;i<node->m_opacity.size();++i) {
            node->m_opacity[i]=float(std::clamp(Mod::get()->getSavedValue<double>(key(i),1.),0.,1.));
        }
        node->setID("akiomae.color-picker/layer-opacity");
        ui->addChild(node);
        node->schedule(schedule_selector(LayerOpacity::tick),.25f);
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
        Mod::get()->setSavedValue("editor-layer-onion-enabled",value);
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
