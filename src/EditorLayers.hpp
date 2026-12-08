#pragma once

#include <array>
#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_set>

namespace picker::studio {
using namespace geode::prelude;

class LayerOpacity final : public CCNode {
    struct Entry {
        Ref<CCSprite> node;
        GLubyte opacity=255;
        float factor=1.f;
    };
    EditorUI* m_ui=nullptr;
    std::array<float,100> m_opacity{};
    std::vector<Entry> m_draw;
    std::unordered_set<CCSprite*> m_seen;
    bool m_enabled=false;
    bool m_dimmed=false;
    bool m_drawing=false;
    std::string m_level;

    static std::string levelKey(LevelEditorLayer* editor) {
        auto level=editor?editor->m_level:nullptr;
        if (!level) return "none";
        auto name=std::string(level->m_levelName.c_str()).substr(0,24);
        return fmt::format("{}-{}",static_cast<int>(level->m_levelID),name);
    }
    std::string key(unsigned index) const {return fmt::format("layer-opacity/{}/{}",m_level,index);}
    void collect(CCNode* node,float amount) {
        if (!node || !node->isVisible()) return;
        if (auto sprite=typeinfo_cast<CCSprite*>(node);sprite && sprite->getOpacity() && m_seen.insert(sprite).second)
            m_draw.push_back({Ref<CCSprite>(sprite),sprite->getOpacity(),amount});
        if (auto children=node->getChildren()) for (unsigned i=0;i<children->count();++i)
            collect(static_cast<CCNode*>(children->objectAtIndex(i)),amount);
    }
    void refreshDimmed() {m_dimmed=std::ranges::any_of(m_opacity,[](float v){return v<.999f;});}
public:
    static LayerOpacity* install(EditorUI* ui) {
        if (!ui) return nullptr;
        if (auto current=static_cast<LayerOpacity*>(ui->getChildByID("akiomae.editor-tools/layer-opacity"))) return current;
        auto node=new LayerOpacity;
        if (!node->init()) {delete node;return nullptr;}
        node->m_ui=ui;
        node->m_level=levelKey(ui->m_editorLayer);
        node->m_enabled=Mod::get()->getSavedValue<bool>(fmt::format("layer-onion/{}",node->m_level),false);
        for (unsigned i=0;i<node->m_opacity.size();++i)
            node->m_opacity[i]=float(std::clamp(Mod::get()->getSavedValue<double>(node->key(i),1.),0.,1.));
        node->refreshDimmed();
        node->setID("akiomae.editor-tools/layer-opacity");
        ui->addChild(node);
        node->release();
        return node;
    }
    static LayerOpacity* from(LevelEditorLayer* layer) {
        auto ui=layer?layer->m_editorUI:nullptr;
        return ui?static_cast<LayerOpacity*>(ui->getChildByID("akiomae.editor-tools/layer-opacity")):nullptr;
    }
    bool enabled() const {return m_enabled;}
    float opacity(unsigned index) const {return index<m_opacity.size()?m_opacity[index]:1.f;}
    float factor(GameObject* object) const {
        if (!object || !m_enabled || !m_dimmed || !m_ui->m_editorLayer ||
            m_ui->m_editorLayer->m_playbackMode!=PlaybackMode::Not) return 1.f;
        auto value=opacity(static_cast<unsigned>(object->m_editorLayer));
        if (object->m_editorLayer2>0) value=std::min(value,opacity(static_cast<unsigned>(object->m_editorLayer2)));
        return value;
    }
    template<class Draw>
    void render(LevelEditorLayer* editor,Draw draw) {
        if (m_drawing || !m_enabled || !m_dimmed || editor->m_playbackMode!=PlaybackMode::Not) {draw();return;}
        m_drawing=true;
        m_draw.clear();m_seen.clear();
        auto count=std::min(std::size_t(std::max(0,editor->m_activeObjectsCount)),std::size_t(editor->m_activeObjects.size()));
        for (std::size_t i=0;i<count;++i) {
            auto object=editor->m_activeObjects[i];
            auto amount=factor(object);
            if (amount>=.999f) continue;
            collect(object,amount);
            collect(object->m_colorSprite,amount);
            collect(object->m_glowSprite,amount);
        }
        // Bypass GameObject::setOpacity (it honours the gameplay flags and can
        // skip writing to the sprite quad) and restore engine alpha after drawing.
        for (auto const& entry:m_draw)
            entry.node->CCSprite::setOpacity(static_cast<GLubyte>(std::lround(entry.opacity*entry.factor)));
        draw();
        for (auto const& entry:m_draw) entry.node->CCSprite::setOpacity(entry.opacity);
        m_draw.clear();m_seen.clear();m_drawing=false;
    }
    void setEnabled(bool value) {
        m_enabled=value;
        Mod::get()->setSavedValue<bool>(fmt::format("layer-onion/{}",m_level),value);
    }
    void setOpacity(unsigned index,float value) {
        if (index>=m_opacity.size()) return;
        value=std::clamp(value,0.f,1.f);
        m_opacity[index]=value;
        refreshDimmed();
        Mod::get()->setSavedValue<double>(key(index),value);
    }
};
}
