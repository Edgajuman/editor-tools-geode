#pragma once

#include <Geode/Geode.hpp>
#include <Geode/binding/Slider.hpp>
#include <charconv>
#include "EditorLayers.hpp"

namespace picker::studio {
// One opacity bar, anchored right under the editor's native layer selector.
// The layer it controls is read from the selector label, so it always matches
// the layer you are editing.
class OnionOverlay final : public CCNode {
    EditorUI* m_ui=nullptr;
    LayerOpacity* m_controller=nullptr;
    Slider* m_slider=nullptr;
    CCLabelBMFont *m_name=nullptr,*m_value=nullptr;
    bool m_on=false;
    int m_layer=0;

    void changed(CCObject*) {
        if (!m_controller) return;
        auto value=std::clamp(m_slider->getValue(),0.f,1.f);
        m_controller->setOpacity(static_cast<unsigned>(std::max(0,m_layer)),value);
        m_value->setString(fmt::format("{}%",int(std::lround(value*100))).c_str());
    }
    void sync() {
        if (!m_controller || !m_slider) return;
        auto value=m_controller->opacity(static_cast<unsigned>(std::max(0,m_layer)));
        m_slider->setValue(value);
        m_value->setString(fmt::format("{}%",int(std::lround(value*100))).c_str());
        m_name->setString(fmt::format("CAPA {}",m_layer).c_str());
    }
    void tick(float) {
        if (!m_controller) m_controller=LayerOpacity::from(m_ui?m_ui->m_editorLayer:nullptr);
        if (!m_on || !m_controller) {setVisible(false);return;}
        auto menu=m_ui->getChildByIDRecursive("layer-menu");
        auto label=typeinfo_cast<CCLabelBMFont*>(m_ui->getChildByIDRecursive("layer-index-label"));
        if (!menu || !label) {setVisible(false);return;}
        auto text=std::string(label->getString());
        int layer=0;
        auto parsed=std::from_chars(text.data(),text.data()+text.size(),layer);
        if (parsed.ec!=std::errc{} || layer<0 || layer>99) layer=m_layer;
        if (layer!=m_layer) {m_layer=layer;sync();}
        auto box=menu->boundingBox();
        setPosition({box.getMidX(),std::max(12.f,box.getMinY()-17.f)});
        setVisible(true);
    }
    bool init(EditorUI* ui) {
        if (!CCNode::init()) return false;
        m_ui=ui;
        setID("akiomae.color-picker/onion-overlay");
        m_name=CCLabelBMFont::create("CAPA 0","goldFont.fnt");
        m_name->setScale(.34f);m_name->setAnchorPoint({1.f,.5f});m_name->setPosition({-62.f,0.f});
        addChild(m_name,2);
        m_slider=Slider::create(this,menu_selector(OnionOverlay::changed),.42f);
        if (!m_slider) return false;
        m_slider->setPosition({0,0});m_slider->setLiveDragging(true);
        addChild(m_slider,1);
        m_value=CCLabelBMFont::create("100%","bigFont.fnt");
        m_value->setScale(.30f);m_value->setAnchorPoint({0.f,.5f});m_value->setPosition({66.f,0.f});
        addChild(m_value,2);
        setVisible(false);
        schedule(schedule_selector(OnionOverlay::tick),.15f);
        return true;
    }
public:
    static OnionOverlay* install(EditorUI* ui) {
        if (!ui) return nullptr;
        if (auto current=static_cast<OnionOverlay*>(ui->getChildByID("akiomae.color-picker/onion-overlay"))) return current;
        auto node=new OnionOverlay;
        if (!node->init(ui)) {delete node;return nullptr;}
        ui->addChild(node,880);
        node->release();
        return node;
    }
    static OnionOverlay* from(LevelEditorLayer* editor) {
        auto ui=editor?editor->m_editorUI:nullptr;
        return ui?static_cast<OnionOverlay*>(ui->getChildByID("akiomae.color-picker/onion-overlay")):nullptr;
    }
    static void toggle() {
        auto editor=LevelEditorLayer::get();
        if (!editor || !editor->m_editorUI) return;
        auto node=install(editor->m_editorUI);
        if (!node) return;
        if (!node->m_controller) node->m_controller=LayerOpacity::install(editor->m_editorUI);
        node->m_on=!node->m_on;
        if (node->m_controller) node->m_controller->setEnabled(node->m_on);
        if (node->m_on) node->sync(); else node->setVisible(false);
        Notification::create(node->m_on?"Opacidad de la capa activa: usa la barra bajo el selector.":
            "Opacidad de capas restaurada.",NotificationIcon::Info,3.f)->show();
    }
    bool active() const {return m_on;}
    void onExit() override {
        m_on=false;
        CCNode::onExit();
    }
};
}
