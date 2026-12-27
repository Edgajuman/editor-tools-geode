#pragma once
#include <Geode/binding/GameLevelManager.hpp>
#include <limits>

namespace picker::studio {
using namespace geode::prelude;

class LayerMemory final : public CCNode {
    std::string key;
    WeakRef<GJGameLevel> owner;
    int last=0;
    bool loaded=false,dirty=false;
    static std::string levelKey(GJGameLevel* level) {
        if (!level) return {};
        auto manager=GameLevelManager::sharedState();
        if (level->m_M_ID>0 && manager && manager->getLocalLevel(level->m_M_ID)==level)
            return fmt::format("last-editor-layer/v1/local/{}",level->m_M_ID);
        if (!level->m_autoBackupID.empty()) return "last-editor-layer/v1/backup/"+level->m_autoBackupID;
        return fmt::format("last-editor-layer/v1/fallback/{}/{}/{}",static_cast<int>(level->m_levelID),
            level->m_levelIndex,level->m_levelName.c_str());
    }
public:
    bool restoringPlaytest=false;
    static LayerMemory* install(EditorUI* ui,GJGameLevel* level) {
        auto safeKey=levelKey(level);
        if (!ui || safeKey.empty()) return nullptr;
        if (auto node=from(ui)) return node;
        auto node=new LayerMemory;
        if (!node->init()) {delete node;return nullptr;}
        node->key=std::move(safeKey);
        node->owner=WeakRef<GJGameLevel>(level);
        node->setID("akiomae.editor-tools/layer-memory");
        ui->addChild(node);node->release();return node;
    }
    static LayerMemory* from(EditorUI* ui) {
        return ui?static_cast<LayerMemory*>(ui->getChildByID("akiomae.editor-tools/layer-memory")):nullptr;
    }
    void restore(LevelEditorLayer* layer) {
        if (!layer || !layer->m_editorUI) return;
        if (!loaded) {
            last=std::clamp(Mod::get()->getSavedValue<int>(key,layer->m_currentLayer),-1,int(std::numeric_limits<short>::max()));
            loaded=true;
        }
        if (layer->m_currentLayer!=last) {
            layer->m_currentLayer=static_cast<short>(last);
            layer->m_editorUI->updateGroupIDLabel();
        }
    }
    void notice(LevelEditorLayer* layer) {
        if (restoringPlaytest || !loaded || !layer || layer->m_playbackMode!=PlaybackMode::Not || layer->m_currentLayer<-1 || last==layer->m_currentLayer) return;
        last=layer->m_currentLayer;dirty=true;
        Mod::get()->setSavedValue(key,last);
    }
    void onExit() override {
        if (loaded) if (auto level=owner.lock()) {
            auto newKey=levelKey(level.data());
            if (!newKey.empty() && newKey!=key) {
                key=std::move(newKey);dirty=true;
                Mod::get()->setSavedValue(key,last);
            }
        }
        if (dirty) {
            dirty=false;
            if (Mod::get()->saveData().isErr()) log::warn("Editor Tools no pudo guardar la última capa.");
        }
        CCNode::onExit();
    }
};
}
