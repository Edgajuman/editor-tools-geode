#pragma once

#include <Geode/Geode.hpp>
#include <Geode/binding/Slider.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include "PlatformInput.hpp"
#include "MotionCraft.hpp"
#include "NativeTimeline.hpp"
#include "EditorGlyphs.hpp"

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
    bool m_mouseWasDown=false;
    int m_axis=-1;
    float m_probe=0.f;
    std::optional<CCRect> m_bounds;
    static constexpr float panelWidth=194.f,panelHeight=50.f;

    LevelEditorLayer* layer() const {return m_ui?m_ui->m_editorLayer:nullptr;}
    static bool sameSet(std::vector<GameObject*> const& a,std::vector<GameObject*> const& b) {
        if (a.size()!=b.size()) return false;
        if (a==b) return true;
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
        m_actors.clear();m_originals.clear();m_committed=false;m_axis=-1;m_probe=0.f;m_bounds.reset();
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
    void measure() {
        auto editor=layer();
        if (!editor || !editor->m_objectLayer || m_actors.empty()) {m_bounds.reset();return;}
        auto canvas=editor->m_objectLayer;
        CCPoint low{1.e9f,1.e9f},high{-1.e9f,-1.e9f};
        for (auto object:m_actors) {
            auto bounds=object->boundingBox();
            auto parent=object->getParent();
            for (auto x:{bounds.getMinX(),bounds.getMaxX()}) for (auto y:{bounds.getMinY(),bounds.getMaxY()}) {
                auto point=parent && parent!=canvas?canvas->convertToNodeSpace(parent->convertToWorldSpace({x,y})):CCPoint{x,y};
                low.x=std::min(low.x,point.x);low.y=std::min(low.y,point.y);
                high.x=std::max(high.x,point.x);high.y=std::max(high.y,point.y);
            }
        }
        m_bounds=CCRect{low.x,low.y,high.x-low.x,high.y-low.y};
    }
    void place() {
        auto editor=layer();
        if (!editor || !editor->m_objectLayer || !m_bounds) {setVisible(false);return;}
        auto canvas=editor->m_objectLayer;
        CCPoint low{1.e9f,1.e9f},high{-1.e9f,-1.e9f};
        for (auto x:{m_bounds->getMinX(),m_bounds->getMaxX()}) for (auto y:{m_bounds->getMinY(),m_bounds->getMaxY()}) {
            auto point=m_ui->convertToNodeSpace(canvas->convertToWorldSpace({x,y}));
            low.x=std::min(low.x,point.x);low.y=std::min(low.y,point.y);
            high.x=std::max(high.x,point.x);high.y=std::max(high.y,point.y);
        }
        auto viewport=CCDirector::sharedDirector()->getWinSize();
        setVisible(high.x>=0 && high.y>=0 && low.x<=viewport.width && low.y<=viewport.height);
        auto scale=std::min(1.f,(viewport.width-12.f)/panelWidth);
        if (scale<=0) {setVisible(false);return;}
        setScale(scale);
        auto halfW=panelWidth*scale*.5f,halfH=panelHeight*scale*.5f;
        auto top=viewport.height-8.f-halfH;
        auto targetY=high.y+8.f+halfH;
        if (targetY>top && low.y>panelHeight*scale+16.f) targetY=low.y-8.f-halfH;
        setPosition({std::clamp((low.x+high.x)*.5f,halfW+6.f,viewport.width-halfW-6.f),
            std::clamp(targetY,halfH+6.f,std::max(halfH+6.f,top))});
    }
    void tick(float dt) {
        auto editor=layer();
        if (!m_on || !editor || editor->m_playbackMode!=PlaybackMode::Not) {
            if (!m_actors.empty()) reset();
            setVisible(false);return;
        }
        if ((m_probe-=dt)<=0.f) {
            auto chosen=picked(editor);
            if (chosen.size()<2) {
                setVisible(false);reset();m_probe=.07f;return;
            }
            if (!sameSet(chosen,m_actors)) {
                reset();m_actors=std::move(chosen);
                for (auto object:m_actors) m_originals.push_back(poseOf(object));
                seed();values();
            }
            measure();
            m_probe=m_actors.size()>320?.23f:.09f;
        }
        auto pressed=platform::held(platform::Key::LeftButton);
        if (!pressed && m_mouseWasDown) {m_committed=false;m_axis=-1;}
        m_mouseWasDown=pressed;
        place();
    }
    void remember() {
        auto array=CCArray::create();
        for (auto actor:m_actors) array->addObject(actor);
        m_ui->deselectAll();m_ui->selectObjects(array,true);
        m_ui->createUndoObject(UndoCommand::Transform,true);
    }
    bool commit(std::span<Pose const> poses) {
        auto editor=layer();
        if (!editor || poses.size()!=m_actors.size()) return false;
        bool changed=false;
        for (std::size_t i=0;i<poses.size();++i)
            if (!valid(poses[i])) return false;
            else if (!equal(poseOf(m_actors[i]),poses[i],.01)) changed=true;
        if (!changed) return true;
        if (!m_committed) {remember();m_committed=true;}
        for (std::size_t i=0;i<m_actors.size();++i) setPose(editor,m_actors[i],poses[i]);
        editor->updateVisibility(0.f);
        measure();
        place();
        return true;
    }
    void adjust(unsigned axis) {
        if (!m_on || !layer() || layer()->m_playbackMode!=PlaybackMode::Not ||
            m_actors.size()<2 || !sameSet(picked(layer()),m_actors)) return;
        if (m_axis!=int(axis)) {
            m_axis=int(axis);m_committed=false;m_originals.clear();
            for (auto actor:m_actors) m_originals.push_back(poseOf(actor));
        }
        auto slider=axis?m_y:m_x;
        commit(distributeAxis(m_originals,axis,gap(slider)));
    }
    void moveX(CCObject*) {adjust(0);m_xField->setString(fmt::format("{:.0f}",gap(m_x)).c_str());}
    void moveY(CCObject*) {adjust(1);m_yField->setString(fmt::format("{:.0f}",gap(m_y)).c_str());}
    void typedAxis(unsigned axis) {
        auto slider=axis?m_y:m_x;
        auto value=typed(axis?m_yField:m_xField,gap(slider));
        if (std::abs(value-gap(slider))<.01) return;
        slider->setValue(float(value/320.));
        adjust(axis);
    }
    void pack(CCObject* sender) {
        auto editor=layer();
        if (!editor || editor->m_playbackMode!=PlaybackMode::Not || !sameSet(picked(editor),m_actors)) return;
        auto axis=static_cast<unsigned>(static_cast<CCNode*>(sender)->getTag());
        std::vector<Pose> poses;
        std::vector<GridFootprint> bounds;
        for (auto object:m_actors) {
            auto pose=poseOf(object);
            auto box=object->getObjectRect();
            if (box.size.width<=0.f || box.size.height<=0.f) box=object->boundingBox();
            poses.push_back(pose);
            bounds.push_back({{box.getMinX(),box.getMinY()},{box.getMaxX(),box.getMaxY()}});
        }
        m_committed=false;m_axis=-1;
        if (!commit(packOnGrid(poses,bounds,axis))) return;
        m_committed=false;m_originals.clear();
        for (auto actor:m_actors) m_originals.push_back(poseOf(actor));
        seed();values();
    }
public:
    void tap(CCObject*) {toggle();}
    static void attachToToolbar(EditorUI* ui) {
        if (!ui) return;
        auto menu=ui->getChildByIDRecursive("toolbar-toggles-menu");
        if (!menu && ui->m_swipeBtn) menu=ui->m_swipeBtn->getParent();
        if (!menu || menu->getChildByID("akiomae.editor-tools/spacing-button")) return;
        auto overlay=install(ui);
        if (!overlay) return;
        auto sprite=ButtonSprite::create(" ",35,true,"bigFont.fnt","GJ_button_01.png",34.f,.4f);
        if (!sprite) return;
        auto icon=CCDrawNode::create();
        auto size=sprite->getContentSize();
        glyphs::paint(icon,glyphs::Icon::PackX,{size.width*.5f,size.height*.5f},23,
            ccc4f(1,1,1,.96f),ccc4f(.72f,1,.85f,1));
        sprite->addChild(icon,1);
        auto item=CCMenuItemSpriteExtra::create(sprite,overlay,menu_selector(SpacingOverlay::tap));
        item->setID("akiomae.editor-tools/spacing-button");
        menu->addChild(item);
        // The native menu uses a RowLayout with growCrossAxis, so it wraps to a
        // new row and grows upward on its own.
        menu->updateLayout();
    }
private:
    bool init(EditorUI* ui) {
        if (!CCNode::init()) return false;
        m_ui=ui;
        setID("akiomae.editor-tools/spacing-overlay");
        auto plate=CCDrawNode::create();
        glyphs::rounded(plate,{0,0},panelWidth,panelHeight,7,ccc4f(.08f,.07f,.14f,.97f),
            ccc4f(.49f,.42f,.66f,.92f),.65f);
        addChild(plate);
        m_x=Slider::create(this,menu_selector(SpacingOverlay::moveX),.37f);
        m_y=Slider::create(this,menu_selector(SpacingOverlay::moveY),.37f);
        if (!m_x || !m_y) return false;
        m_y->setPosition({-25,-12});m_y->setLiveDragging(true);addChild(m_y,1);
        m_x->setPosition({-25,12});m_x->setLiveDragging(true);addChild(m_x,1);
        label(m_yTitle,"bigFont.fnt","Y",-80,-12,.28f);
        label(m_xTitle,"bigFont.fnt","X",-80,12,.28f);
        m_yField=TextInput::create(52.f,"0","bigFont.fnt");
        m_yField->setScale(.65f);m_yField->setPosition({40,-12});m_yField->setFilter("0123456789.");m_yField->setMaxCharCount(5);
        m_yField->setString("0");addChild(m_yField,2);
        m_xField=TextInput::create(52.f,"0","bigFont.fnt");
        m_xField->setScale(.65f);m_xField->setPosition({40,12});m_xField->setFilter("0123456789.");m_xField->setMaxCharCount(5);
        m_xField->setString("0");addChild(m_xField,2);
        m_xField->setCallback([this](std::string const&){typedAxis(0);});
        m_yField->setCallback([this](std::string const&){typedAxis(1);});
        auto menu=CCMenu::create();menu->setPosition({0,0});addChild(menu,3);
        for (int axis=0;axis<2;++axis) {
            auto body=CCNode::create();body->setContentSize({24,20});
            auto art=CCDrawNode::create();body->addChild(art);
            glyphs::rounded(art,{12,10},23,19,5,ccc4f(.16f,.20f,.27f,1),ccc4f(.37f,.69f,.63f,1),.5f);
            glyphs::paint(art,axis?glyphs::Icon::PackY:glyphs::Icon::PackX,{12,10},14,
                ccc4f(.73f,1,.92f,1),ccc4f(.74f,1,.91f,1));
            auto item=CCMenuItemSpriteExtra::create(body,this,menu_selector(SpacingOverlay::pack));
            item->m_animationEnabled=false;
            item->setTag(axis);item->setPosition({74,axis?-12.f:12.f});
            item->setID(axis?"akiomae.editor-tools/pack-column":"akiomae.editor-tools/pack-row");
            menu->addChild(item);
        }
        setVisible(false);
        schedule(schedule_selector(SpacingOverlay::tick),1.f/30.f);
        return true;
    }
public:
    static SpacingOverlay* install(EditorUI* ui) {
        if (!ui) return nullptr;
        if (auto current=static_cast<SpacingOverlay*>(ui->getChildByID("akiomae.editor-tools/spacing-overlay"))) return current;
        auto node=new SpacingOverlay;
        if (!node->init(ui)) {delete node;return nullptr;}
        ui->addChild(node,900);
        node->release();
        return node;
    }
    static SpacingOverlay* from(LevelEditorLayer* editor) {
        auto ui=editor?editor->m_editorUI:nullptr;
        return ui?static_cast<SpacingOverlay*>(ui->getChildByID("akiomae.editor-tools/spacing-overlay")):nullptr;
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
    void reseed() {reset();tick(0);}
    void onExit() override {
        reset();
        CCNode::onExit();
    }
};
}
