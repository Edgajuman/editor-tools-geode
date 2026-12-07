#pragma once

#include <Geode/Geode.hpp>
#include <Geode/binding/Slider.hpp>
#include "EditorLayers.hpp"

namespace picker::studio {
// Per-layer opacity strip for the editor. One row per native layer, docked to an
// edge of the screen and remembered per level.
class OnionOverlay final : public CCNode {
    static constexpr unsigned Rows=10;
    EditorUI* m_ui=nullptr;
    LayerOpacity* m_controller=nullptr;
    std::array<Slider*,Rows> m_sliders{};
    std::array<CCLabelBMFont*,Rows> m_values{};
    CCLabelBMFont* m_title=nullptr;
    CCMenuItemSpriteExtra* m_flip=nullptr;
    bool m_on=false,m_right=true;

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
    void anchor() {
        auto size=CCDirector::sharedDirector()->getWinSize();
        auto height=Rows*22.f+30.f;
        setPosition({m_right?size.width-176.f:8.f,std::max(60.f,size.height*.5f-height*.5f)});
    }
    void flip(CCObject*) {
        m_right=!m_right;
        Mod::get()->setSavedValue("layer-onion-right",m_right);
        anchor();
    }
    void tick(float) {
        if (!m_controller) m_controller=LayerOpacity::from(m_ui?m_ui->m_editorLayer:nullptr);
        setVisible(m_on && m_controller);
    }
    bool init(EditorUI* ui) {
        if (!CCNode::init()) return false;
        m_ui=ui;
        setID("akiomae.color-picker/onion-overlay");
        m_right=Mod::get()->getSavedValue<bool>("layer-onion-right",true);
        m_title=CCLabelBMFont::create("CAPAS","goldFont.fnt");
        m_title->setScale(.34f);m_title->setAnchorPoint({0.f,.5f});m_title->setPosition({8.f,Rows*22.f+16.f});
        addChild(m_title,2);
        auto menu=CCMenu::create();
        menu->setPosition({0,0});
        addChild(menu,3);
        auto handle=CCDrawNode::create();
        handle->drawDot({0,0},8.f,ccc4f(.16f,.11f,.24f,.95f));
        handle->drawSegment({-3.4f,0},{3.4f,0},1.3f,ccc4f(.75f,.62f,1.f,1.f));
        m_flip=CCMenuItemSpriteExtra::create(handle,this,menu_selector(OnionOverlay::flip));
        m_flip->setPosition({158.f,Rows*22.f+16.f});
        menu->addChild(m_flip);
        for (unsigned i=0;i<Rows;++i) {
            auto y=float(Rows-i-1)*22.f+10.f;
            auto name=CCLabelBMFont::create(fmt::format("L{}",i).c_str(),"bigFont.fnt");
            name->setScale(.28f);name->setAnchorPoint({0.f,.5f});name->setPosition({8.f,y});addChild(name,2);
            auto slider=Slider::create(this,menu_selector(OnionOverlay::changed),.32f);
            if (!slider) return false;
            slider->setPosition({96.f,y});slider->setTag(int(i));slider->setLiveDragging(true);
            addChild(slider,1);
            m_sliders[i]=slider;
            auto value=CCLabelBMFont::create("100%","bigFont.fnt");
            value->setScale(.25f);value->setAnchorPoint({1.f,.5f});value->setPosition({170.f,y});addChild(value,2);
            m_values[i]=value;
        }
        anchor();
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
        Notification::create(node->m_on?"Opacidad por capa: mueve las barras. Se guarda por nivel.":
            "Opacidad de capas restaurada.",NotificationIcon::Info,3.f)->show();
    }
    bool active() const {return m_on;}
    void onExit() override {
        m_on=false;
        CCNode::onExit();
    }
};
}
