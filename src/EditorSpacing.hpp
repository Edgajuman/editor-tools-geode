#pragma once

#include <Geode/Geode.hpp>
#include <Geode/binding/Slider.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include "MotionCraft.hpp"
#include "NativeTimeline.hpp"

namespace picker::studio {
// Floating spacing control. It lives on the editor UI, follows the selection and
// uses the game's own sliders, so it reads like the native Scale X/Y handles
// instead of a separate window.
class SpacingOverlay final : public CCNode {
    EditorUI* m_ui=nullptr;
    Slider *m_x=nullptr,*m_y=nullptr;
    CCLabelBMFont *m_xTitle=nullptr,*m_yTitle=nullptr;
    TextInput *m_xField=nullptr,*m_yField=nullptr;
    std::vector<GameObject*> m_actors;
    std::vector<Pose> m_originals;
    bool m_on=false,m_committed=false;

    LevelEditorLayer* layer() const {return m_ui?m_ui->m_editorLayer:nullptr;}
    static bool sameSet(std::vector<GameObject*> const& a,std::vector<GameObject*> const& b) {
        if (a.size()!=b.size()) return false;
        auto left=a,right=b;
        std::ranges::sort(left);std::ranges::sort(right);
        return left==right;
    }
    static std::vector<GameObject*> picked(LevelEditorLayer* editor) {
        std::vector<GameObject*> items;
        auto array=editor && editor->m_editorUI?editor->m_editorUI->getSelectedObjects():nullptr;
        for (unsigned i=0;array && i<array->count();++i)
            if (auto object=static_cast<GameObject*>(array->objectAtIndex(i))) items.push_back(object);
        return items;
    }
    static double gap(Slider* slider) {return std::max(1.,double(slider?slider->getValue():0.f)*320.);}
    void label(CCLabelBMFont*& field,char const* font,char const* text,float x,float y,float scale) {
        field=CCLabelBMFont::create(text,font);
        field->setScale(scale);
        field->setPosition({x,y});
        addChild(field,2);
    }
    void values() {
        if (m_xField) m_xField->setString(fmt::format("{:.0f}",gap(m_x)).c_str());
        if (m_yField) m_yField->setString(fmt::format("{:.0f}",gap(m_y)).c_str());
    }
    static double typed(TextInput* field,double fallback) {
        if (!field) return fallback;
        auto text=std::string(field->getString());
        if (text.empty()) return fallback;
        double value=0.;
        auto result=std::from_chars(text.data(),text.data()+text.size(),value);
        if (result.ec!=std::errc{} || result.ptr!=text.data()+text.size() || !std::isfinite(value)) return fallback;
        return std::clamp(value,1.,320.);
    }
    void reset() {
        m_actors.clear();m_originals.clear();m_committed=false;
    }
    void seed() {
        std::vector<double> xs,ys;
        for (auto const& pose:m_originals) {xs.push_back(pose.p.x);ys.push_back(pose.p.y);}
        auto average=[](std::vector<double>& list) {
            if (list.size()<2) return 0.;
            std::ranges::sort(list);
            double total=0.;unsigned count=0;
            for (std::size_t i=1;i<list.size();++i) if (list[i]-list[i-1]>1.) {total+=list[i]-list[i-1];++count;}
            return count?total/count:0.;
        };
        auto x=average(xs),y=average(ys);
        if (m_x) m_x->setValue(float(std::clamp(x/320.,0.,1.)));
        if (m_y) m_y->setValue(float(std::clamp(y/320.,0.,1.)));
    }
    void place() {
        auto editor=layer();
        if (!editor || !editor->m_objectLayer || m_actors.empty()) return;
        Vec low{1.e9,1.e9},high{-1.e9,-1.e9};
        for (auto object:m_actors) {
            auto p=object->getPosition();
            auto world=editor->m_objectLayer->convertToWorldSpace({p.x,p.y});
            low.x=std::min(low.x,double(world.x));low.y=std::min(low.y,double(world.y));
            high.x=std::max(high.x,double(world.x));high.y=std::max(high.y,double(world.y));
        }
        auto top=editor->m_objectLayer->convertToWorldSpace({float((low.x+high.x)*.5),float(high.y)});
        auto point=m_ui->convertToNodeSpace(top);
        auto limit=CCDirector::sharedDirector()->getWinSize().height-96.f;
        setPosition({point.x,std::min(point.y+66.f,limit)});
    }
    void tick(float) {
        auto editor=layer();
        bool usable=m_on && editor && editor->m_playbackMode==PlaybackMode::Not;
        auto chosen=usable?picked(editor):std::vector<GameObject*>{};
        if (chosen.size()<2) {
            setVisible(false);reset();return;
        }
        if (!sameSet(chosen,m_actors)) {
            m_actors=chosen;m_originals.clear();m_committed=false;
            for (auto object:chosen) m_originals.push_back(poseOf(object));
            seed();values();
        }
        if (m_xField && m_yField) {
            auto wantX=typed(m_xField,gap(m_x)),wantY=typed(m_yField,gap(m_y));
            if (std::abs(wantX-gap(m_x))>.5 || std::abs(wantY-gap(m_y))>.5) {
                if (std::abs(wantX-gap(m_x))>.5) m_x->setValue(float(std::clamp(wantX/320.,0.,1.)));
                if (std::abs(wantY-gap(m_y))>.5) m_y->setValue(float(std::clamp(wantY/320.,0.,1.)));
                moved(nullptr);
            }
        }
        setVisible(true);
        place();
    }
    void moved(CCObject*) {
        auto editor=layer();
        if (!editor || m_originals.size()<2) return;
        if (!m_committed) {
            auto array=CCArray::create();
            for (auto actor:m_actors) array->addObject(actor);
            m_ui->deselectAll();m_ui->selectObjects(array,true);
            m_ui->createUndoObject(UndoCommand::Transform,true);
            m_committed=true;
        }
        auto poses=distributeAxis(m_originals,0,gap(m_x));
        poses=distributeAxis(poses,1,gap(m_y));
        if (poses.size()!=m_actors.size()) return;
        for (std::size_t i=0;i<m_actors.size();++i) setPose(editor,m_actors[i],poses[i]);
        editor->updateVisibility(0.f);
        values();
    }
public:
    void tap(CCObject*) {toggle();}
    static void attachToToolbar(EditorUI* ui) {
        if (!ui) return;
        auto menu=ui->getChildByIDRecursive("toolbar-toggles-menu");
        if (!menu && ui->m_swipeBtn) menu=ui->m_swipeBtn->getParent();
        if (!menu || menu->getChildByID("akiomae.color-picker/spacing-button")) return;
        auto overlay=install(ui);
        if (!overlay) return;
        auto sprite=ButtonSprite::create(" ",35,true,"bigFont.fnt","GJ_button_01.png",34.f,.4f);
        if (!sprite) return;
        auto icon=CCDrawNode::create();
        auto ink=ccc4f(1.f,1.f,1.f,.96f);
        auto block=[&](float left,float right) {
            CCPoint rect[]={{left,-5},{right,-5},{right,5},{left,5}};
            icon->drawPolygon(rect,4,ink,.45f,ccc4f(.11f,.24f,.04f,.95f));
        };
        block(-13,-6);block(6,13);
        icon->drawSegment({-3,0},{3,0},.7f,ink);
        icon->drawSegment({-4.5f,0},{-2.3f,2.3f},.7f,ink);
        icon->drawSegment({-4.5f,0},{-2.3f,-2.3f},.7f,ink);
        icon->drawSegment({4.5f,0},{2.3f,2.3f},.7f,ink);
        icon->drawSegment({4.5f,0},{2.3f,-2.3f},.7f,ink);
        auto size=sprite->getContentSize();
        icon->setPosition({size.width*.5f,size.height*.5f});
        sprite->addChild(icon,1);
        auto item=CCMenuItemSpriteExtra::create(sprite,overlay,menu_selector(SpacingOverlay::tap));
        item->setID("akiomae.color-picker/spacing-button");
        menu->addChild(item);
        // The native menu uses a RowLayout with growCrossAxis, so it wraps to a
        // new row and grows upward on its own.
        menu->updateLayout();
    }
private:
    bool init(EditorUI* ui) {
        if (!CCNode::init()) return false;
        m_ui=ui;
        setID("akiomae.color-picker/spacing-overlay");
        m_x=Slider::create(this,menu_selector(SpacingOverlay::moved),.58f);
        m_y=Slider::create(this,menu_selector(SpacingOverlay::moved),.58f);
        if (!m_x || !m_y) return false;
        m_y->setPosition({0,30});m_y->setLiveDragging(true);addChild(m_y,1);
        m_x->setPosition({0,2});m_x->setLiveDragging(true);addChild(m_x,1);
        label(m_yTitle,"goldFont.fnt","SEP Y:",-92,44,.42f);
        label(m_xTitle,"goldFont.fnt","SEP X:",-92,16,.42f);
        m_yField=TextInput::create(52.f,"0","bigFont.fnt");
        m_yField->setScale(.52f);m_yField->setPosition({86,44});m_yField->setFilter("0123456789.");m_yField->setMaxCharCount(5);
        m_yField->setString("0");addChild(m_yField,2);
        m_xField=TextInput::create(52.f,"0","bigFont.fnt");
        m_xField->setScale(.52f);m_xField->setPosition({86,16});m_xField->setFilter("0123456789.");m_xField->setMaxCharCount(5);
        m_xField->setString("0");addChild(m_xField,2);
        setVisible(false);
        schedule(schedule_selector(SpacingOverlay::tick),.12f);
        return true;
    }
public:
    static SpacingOverlay* install(EditorUI* ui) {
        if (!ui) return nullptr;
        if (auto current=static_cast<SpacingOverlay*>(ui->getChildByID("akiomae.color-picker/spacing-overlay"))) return current;
        auto node=new SpacingOverlay;
        if (!node->init(ui)) {delete node;return nullptr;}
        ui->addChild(node,900);
        node->release();
        return node;
    }
    static SpacingOverlay* from(LevelEditorLayer* editor) {
        auto ui=editor?editor->m_editorUI:nullptr;
        return ui?static_cast<SpacingOverlay*>(ui->getChildByID("akiomae.color-picker/spacing-overlay")):nullptr;
    }
    static void toggle() {
        auto editor=LevelEditorLayer::get();
        if (!editor || !editor->m_editorUI) return;
        auto node=install(editor->m_editorUI);
        if (!node) return;
        node->m_on=!node->m_on;
        node->reset();
        if (!node->m_on) {
            node->setVisible(false);
            Notification::create("Distribucion desactivada.",NotificationIcon::Info,2.f)->show();
            return;
        }
        Notification::create("Distribuir activo: ajusta SEP X / SEP Y sobre la seleccion.",NotificationIcon::Info,3.f)->show();
    }
    bool active() const {return m_on;}
    void onExit() override {
        reset();
        CCNode::onExit();
    }
};
}
