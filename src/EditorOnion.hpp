#pragma once

#include <Geode/Geode.hpp>
#include <Geode/binding/Slider.hpp>
#include <Geode/binding/SliderDelegate.hpp>
#include <Geode/utils/cocos.hpp>
#include "EditorLayers.hpp"
#include "PanelAppearance.hpp"
#include "MenuUndoModel.hpp"

namespace picker::studio {
// One opacity bar, anchored right under the editor's native layer selector.
// Use the native editor layer, independently of the selector's displayed text.
class OnionOverlay final : public CCNode, public SliderDelegate {
    struct State {float opacity;bool enabled;friend bool operator==(State const&,State const&)=default;};
    EditorUI* m_ui=nullptr;
    LayerOpacity* m_controller=nullptr;
    Slider* m_slider=nullptr;
    CCLabelBMFont* m_value=nullptr;
    CCDrawNode* m_plate=nullptr;
    int m_alpha=-1;
    unsigned m_color=0;
    bool m_on=false;
    int m_layer=-2;
    bool m_drag=false;
    picker::menu_history::History<State> m_history;

    State snapshot() const {return {m_controller->opacity(m_layer),m_controller->enabled()};}
    void sliderBegan(Slider*) override {m_history.endGroup();m_drag=true;}
    void sliderEnded(Slider*) override {m_history.endGroup();m_drag=false;}

    void changed(CCObject*) {
        if (!m_controller || m_layer<0) return;
        m_history.observe(snapshot(),m_drag);
        auto value=std::clamp(m_slider->getValue(),0.f,1.f);
        m_controller->setOpacity(m_layer,value);
        if (!m_controller->enabled()) m_controller->setEnabled(true);
        m_history.observe(snapshot(),m_drag);
        m_value->setString(fmt::format("{}%",int(std::lround(value*100))).c_str());
    }
    void sync() {
        if (!m_controller || !m_slider) return;
        auto supported=m_layer>=0;
        auto value=supported?m_controller->opacity(m_layer):1.f;
        m_slider->setValue(value);
        m_slider->setVisible(supported && m_alpha!=0);
        m_value->setString(supported?fmt::format("{}%",int(std::lround(value*100))).c_str():"ELIGE CAPA");
        m_value->setPosition({supported?47.f:0.f,0.f});
    }
    void tick(float) {
        auto alpha=picker::appearance::controlOpacity("layer-opacity-bar");
        auto c=picker::appearance::colors()[4];
        if (m_alpha!=alpha || m_color!=c) {
            m_alpha=alpha;m_color=c;
            auto strength=alpha/100.f;
            CCPoint shape[]={{-61,-7},{61,-7},{61,7},{-61,7}};
            m_plate->clear();
            m_plate->drawPolygon(shape,4,ccc4f(((c>>16)&255)/255.f,((c>>8)&255)/255.f,(c&255)/255.f,.94f*strength),
                .55f,ccc4f(.51f,.60f,.76f,.90f*strength));
            m_value->setOpacity(static_cast<GLubyte>(strength*255));
            auto fade=[&](auto&& visit,CCNode* node)->void {
                if (auto sprite=typeinfo_cast<CCSprite*>(node)) sprite->setOpacity(static_cast<GLubyte>(strength*255));
                auto children=node->getChildren();
                for (unsigned i=0;children && i<children->count();++i) visit(visit,static_cast<CCNode*>(children->objectAtIndex(i)));
            };
            fade(fade,m_slider);sync();
        }
        if (!alpha) {m_slider->setVisible(false);setVisible(false);return;}
        if (!m_controller) m_controller=LayerOpacity::from(m_ui?m_ui->m_editorLayer:nullptr);
        if (!m_controller || !m_ui->m_editorLayer) {setVisible(false);return;}
        auto left=m_ui->m_layerPrevBtn;
        auto right=m_ui->m_layerNextBtn;
        if (!left || !right) {setVisible(false);return;}
        for (auto button:{left,right}) for (CCNode* node=button;node && node!=m_ui;node=node->getParent())
            if (!node->isVisible()) {setVisible(false);return;}
        auto layer=static_cast<int>(m_ui->m_editorLayer->m_currentLayer);
        if (layer!=m_layer) {
            m_layer=layer;m_history.clear();m_history.observe(snapshot());sync();
        }
        auto bottom=[&](CCNode* button) {
            auto size=button->getContentSize();
            return m_ui->convertToNodeSpace(button->convertToWorldSpace({size.width*.5f,0.f}));
        };
        auto a=bottom(left),b=bottom(right);
        auto width=CCDirector::sharedDirector()->getWinSize().width;
        setPosition({std::clamp((a.x+b.x)*.5f,62.f,std::max(62.f,width-62.f)),
            std::max(9.f,std::min(a.y,b.y)-10.f)});
        setVisible(true);
    }
    bool init(EditorUI* ui) {
        if (!CCNode::init()) return false;
        m_ui=ui;
        setID("akiomae.editor-tools/onion-overlay");
        m_plate=CCDrawNode::create();
        addChild(m_plate);
        m_slider=Slider::create(this,menu_selector(OnionOverlay::changed),.32f);
        if (!m_slider) return false;
        m_slider->setPosition({-14,0});m_slider->setLiveDragging(true);
        m_slider->m_delegate=this;
        addChild(m_slider,1);
        m_value=CCLabelBMFont::create("100%","bigFont.fnt");
        m_value->setScale(.23f);m_value->setPosition({47.f,0.f});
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
        node->m_history.clear();
        node->m_controller->setEnabled(enable);
        node->m_on=true;
        node->sync();
        Notification::create(enable?"Opacidad de la capa activa: usa la barra bajo el selector.":
            "Opacidad de capas restaurada al 100%.",NotificationIcon::Info,3.f)->show();
    }
    bool active() const {return m_on;}
    bool undoHovered(bool redo) {
        if (!m_controller || !m_ui || !m_ui->m_editorLayer || m_ui->m_isPaused || m_ui->m_uiHidden ||
            m_ui->m_editorLayer->m_playbackMode!=PlaybackMode::Not || m_layer<0 ||
            m_layer!=int(m_ui->m_editorLayer->m_currentLayer) || !isVisible() || !m_slider->isVisible()) return false;
        if (!CCRectMake(-61.f,-10.f,122.f,20.f).containsPoint(convertToNodeSpace(geode::cocos::getMousePos()))) return false;
        // While the pointer is on the bar, don't accidentally undo an object edit instead.
        if (!m_drag) m_history.apply(redo,[&](State const& value) {
            m_controller->setOpacity(m_layer,value.opacity);
            m_controller->setEnabled(value.enabled);sync();return true;
        });
        return true;
    }
    void onExit() override {
        m_on=false;
        CCNode::onExit();
    }
};
}
