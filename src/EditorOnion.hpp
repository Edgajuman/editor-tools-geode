#pragma once

#include <Geode/Geode.hpp>
#include <Geode/binding/Slider.hpp>
#include "EditorLayers.hpp"

namespace picker::studio {
// Per-layer opacity strip for the editor. It stays out of the tools window: it
// docks on the left edge, one row per native layer, and drives LayerOpacity.
class OnionOverlay final : public CCNode {
    static constexpr unsigned Rows=10;
    EditorUI* m_ui=nullptr;
    LayerOpacity* m_controller=nullptr;
    std::array<Slider*,Rows> m_sliders{};
    std::array<CCLabelBMFont*,Rows> m_values{};
    CCLabelBMFont* m_title=nullptr;
    bool m_on=false;

    void changed(CCObject* sender) {
        auto row=static_cast<unsigned>(static_cast<CCNode*>(sender)->getTag());
        if (row>=Rows || !m_controller) return;
        auto value=std::clamp(m_sliders[row]->getValue(),0.f,1.f);
        m_controller->setOpacity(row,value);
        m_values[row]->setString(fmt::format("{}%",int(std::lround(value*100))).c_str());
    }
    void sync() {
        if (!m_controller) return;
        for (unsigned i=0;i<Rows;++i) {
            auto value=m_controller->opacity(i);
            m_sliders[i]->setValue(value);
            m_values[i]->setString(fmt::format("{}%",int(std::lround(value*100))).c_str());
        }
    }
    void tick(float) {
        if (!m_controller) m_controller=LayerOpacity::from(m_ui?m_ui->m_editorLayer:nullptr);
        setVisible(m_on && m_controller);
    }
    bool init(EditorUI* ui) {
        if (!CCNode::init()) return false;
        m_ui=ui;
        setID("akiomae.color-picker/onion-overlay");
        m_title=CCLabelBMFont::create("CAPAS","goldFont.fnt");
        m_title->setScale(.36f);m_title->setPosition({84,Rows*23.f+8.f});
        addChild(m_title,2);
        for (unsigned i=0;i<Rows;++i) {
            auto y=float(Rows-i-1)*23.f+12.f;
            auto name=CCLabelBMFont::create(fmt::format("L{}",i).c_str(),"bigFont.fnt");
            name->setScale(.30f);name->setPosition({14,y});addChild(name,2);
            auto slider=Slider::create(this,menu_selector(OnionOverlay::changed),.34f);
            if (!slider) return false;
            slider->setPosition({88,y});slider->setTag(int(i));slider->setLiveDragging(true);
            addChild(slider,1);
            m_sliders[i]=slider;
            auto value=CCLabelBMFont::create("100%","bigFont.fnt");
            value->setScale(.26f);value->setPosition({152,y});addChild(value,2);
            m_values[i]=value;
        }
        auto size=CCDirector::sharedDirector()->getWinSize();
        setPosition({10.f,std::max(96.f,size.height*.5f-Rows*11.5f)});
        setVisible(false);
        schedule(schedule_selector(OnionOverlay::tick),.2f);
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
        node->setVisible(node->m_on);
        if (node->m_controller) node->m_controller->setEnabled(node->m_on);
        if (node->m_on) node->sync();
        Notification::create(node->m_on?"Opacidad por capa activa: mueve las barras de la izquierda.":
            "Vista previa de capas restaurada.",NotificationIcon::Info,3.f)->show();
    }
    bool active() const {return m_on;}
    void onExit() override {
        m_on=false;
        CCNode::onExit();
    }
};
}
