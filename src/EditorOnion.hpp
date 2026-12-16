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
    CCLabelBMFont* m_value=nullptr;
    bool m_on=false;
    int m_layer=-2;
    static constexpr float halfWidth=47.f;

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
        m_value->setString(supported?fmt::format("{}%",int(std::lround(value*100))).c_str():"ELIGE CAPA");
        m_value->setPosition({supported?35.f:0.f,0.f});
    }
    void tick(float) {
        if (!m_controller) m_controller=LayerOpacity::from(m_ui?m_ui->m_editorLayer:nullptr);
        if (!m_controller || !m_ui->m_editorLayer) {setVisible(false);return;}
        auto left=m_ui->m_layerPrevBtn;
        auto right=m_ui->m_layerNextBtn;
        if (!left || !right) {setVisible(false);return;}
        for (auto button:{left,right}) for (CCNode* node=button;node && node!=m_ui;node=node->getParent())
            if (!node->isVisible()) {setVisible(false);return;}
        auto layer=static_cast<int>(m_ui->m_editorLayer->m_currentLayer);
        if (layer!=m_layer) {m_layer=layer;sync();}
        auto bottom=[&](CCNode* button) {
            auto size=button->getContentSize();
            return m_ui->convertToNodeSpace(button->convertToWorldSpace({size.width*.5f,0.f}));
        };
        auto a=bottom(left),b=bottom(right);
        auto width=CCDirector::sharedDirector()->getWinSize().width;
        const auto scale=std::clamp((width-12.f)/(halfWidth*2.f),.6f,1.f);
        const auto margin=halfWidth*scale+5.f;
        setScale(scale);
        setPosition({std::clamp((a.x+b.x)*.5f+15.f,margin,std::max(margin,width-margin)),
            std::max(7.f,std::min(a.y,b.y)-8.f)});
        setVisible(true);
    }
    bool init(EditorUI* ui) {
        if (!CCNode::init()) return false;
        m_ui=ui;
        setID("akiomae.editor-tools/onion-overlay");
        auto plate=CCDrawNode::create();
        CCPoint shape[]={{-halfWidth,-5.5f},{halfWidth,-5.5f},{halfWidth,5.5f},{-halfWidth,5.5f}};
        plate->drawPolygon(shape,4,ccc4f(.08f,.09f,.15f,.94f),.45f,ccc4f(.51f,.60f,.76f,.90f));
        addChild(plate);
        m_slider=Slider::create(this,menu_selector(OnionOverlay::changed),.25f);
        if (!m_slider) return false;
        m_slider->setPosition({-11,0});m_slider->setLiveDragging(true);
        addChild(m_slider,1);
        m_value=CCLabelBMFont::create("100%","bigFont.fnt");
        m_value->setScale(.20f);m_value->setPosition({35.f,0.f});
        addChild(m_value,2);
        setVisible(false);
        schedule(schedule_selector(OnionOverlay::tick),.05f);
        m_on=true;
        return true;
    }
public:
    static OnionOverlay* install(EditorUI* ui) {
        if (!ui) return nullptr;
        if (auto current=static_cast<OnionOverlay*>(ui->getChildByID("akiomae.editor-tools/onion-overlay"))) return current;
        auto node=new OnionOverlay;
        if (!node->init(ui)) {delete node;return nullptr;}
        ui->addChild(node,880);
        node->release();
        return node;
    }
    static OnionOverlay* from(LevelEditorLayer* editor) {
        auto ui=editor?editor->m_editorUI:nullptr;
        return ui?static_cast<OnionOverlay*>(ui->getChildByID("akiomae.editor-tools/onion-overlay")):nullptr;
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
