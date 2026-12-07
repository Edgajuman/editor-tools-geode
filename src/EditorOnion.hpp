#pragma once

#include <Geode/Geode.hpp>
#include <Geode/binding/Slider.hpp>
#include "EditorLayers.hpp"

namespace picker::studio {
// One opacity bar, anchored right under the editor's native layer selector.
// Use the native editor layer, independently of the selector's displayed text.
class OnionOverlay final : public CCNode {
    EditorUI* m_ui=nullptr;
    LayerOpacity* m_controller=nullptr;
    Slider* m_slider=nullptr;
    CCLabelBMFont *m_name=nullptr,*m_value=nullptr;
    bool m_on=false;
    int m_layer=-2;

    void changed(CCObject*) {
        if (!m_controller || m_layer<0 || m_layer>=100) return;
        auto value=std::clamp(m_slider->getValue(),0.f,1.f);
        m_controller->setOpacity(static_cast<unsigned>(m_layer),value);
        if (!m_controller->enabled()) m_controller->setEnabled(true);
        m_value->setString(fmt::format("{}%",int(std::lround(value*100))).c_str());
    }
    void sync() {
        if (!m_controller || !m_slider) return;
        auto supported=m_layer>=0 && m_layer<100;
        auto value=supported?m_controller->opacity(static_cast<unsigned>(m_layer)):1.f;
        m_slider->setValue(value);
        m_slider->setVisible(supported);
        m_value->setString(supported?fmt::format("{}%",int(std::lround(value*100))).c_str():"");
        m_name->setString(m_layer>=0?fmt::format("CAPA {}",m_layer).c_str():"ELIGE UNA CAPA");
        m_name->setAnchorPoint(supported?CCPoint{1.f,.5f}:CCPoint{.5f,.5f});
        m_name->setPosition({supported?-62.f:0.f,0.f});
    }
    void tick(float) {
        if (!m_controller) m_controller=LayerOpacity::from(m_ui?m_ui->m_editorLayer:nullptr);
        if (!m_controller || !m_ui->m_editorLayer) {setVisible(false);return;}
        auto menu=m_ui->getChildByIDRecursive("layer-menu");
#if GEODE_COMP_GD_VERSION == 22081
        if (!menu && m_ui->m_layerNextBtn) menu=m_ui->m_layerNextBtn->getParent();
#else
        if (!menu && m_ui->m_layerPlusBtn) menu=m_ui->m_layerPlusBtn->getParent();
#endif
        auto label=m_ui->getChildByIDRecursive("layer-index-label");
        if (!label) label=m_ui->m_currentLayerLabel;
        auto anchor=label?label:menu;
        if (!menu || !anchor) {setVisible(false);return;}
        for (auto node=anchor;node && node!=m_ui;node=node->getParent())
            if (!node->isVisible()) {setVisible(false);return;}
        if (!menu->isVisible()) {setVisible(false);return;}
        auto layer=static_cast<int>(m_ui->m_editorLayer->m_currentLayer);
        if (layer!=m_layer) {m_layer=layer;sync();}
        auto size=anchor->getContentSize();
        auto point=m_ui->convertToNodeSpace(anchor->convertToWorldSpace({size.width*.5f,0.f}));
        setPosition({point.x,std::max(12.f,point.y-17.f)});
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
        m_on=true;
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
        if (!node->m_controller) return;
        auto enable=!node->m_controller->enabled();
        node->m_controller->setEnabled(enable);
        node->m_on=true;
        node->sync();
        Notification::create(enable?"Opacidad de la capa activa: usa la barra bajo el selector.":
            "Opacidad de capas restaurada al 100%.",NotificationIcon::Info,3.f)->show();
    }
    bool active() const {return m_on;}
    void onExit() override {
        m_on=false;
        CCNode::onExit();
    }
};
}
