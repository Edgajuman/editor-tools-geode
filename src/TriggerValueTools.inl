namespace {
class TriggerValueTools final : public CCNode {
    using Store=picker::trigger_values::Clipboard;
    using Values=picker::trigger_values::Values;
    static inline Store clipboard;
    static constexpr auto id="akiomae.editor-tools/trigger-values";
    static constexpr auto eye="akiomae.editor-tools/trigger-test";
    static constexpr float size=20.f,gap=23.f;
    WeakRef<SetupTriggerPopup> owner;
    std::array<Ref<CCMenuItemSpriteExtra>,3> buttons{};
    CCSize previousSize{};
    int previousPage=-100;
    struct Selection {
        int type=0;
        std::vector<EffectGameObject*> objects;
    };
    struct Schema {std::set<int> tags,references;};

    static unsigned nativeActions(CCNode* node,int depth=6) {
        if (!node || depth<0) return 0;
        char const* title=nullptr;
        if (auto label=typeinfo_cast<CCLabelBMFont*>(node)) title=label->getString();
        if (!title) if (auto label=typeinfo_cast<CCLabelTTF*>(node)) title=label->getString();
        if (title) {
            std::string_view s(title);
            if (s=="Copy" || s=="COPY") return 1;
            if (s=="Paste" || s=="PASTE") return 2;
            if (s=="Default" || s=="DEFAULT") return 4;
        }
        unsigned result=0;
        for (auto child:node->getChildrenExt()) result|=nativeActions(child,depth-1);
        return result;
    }
    static Selection selection(SetupTriggerPopup* panel) {
        Selection out;
        if (!panel) return out;
        auto accept=[&](CCObject* o) {
            auto trigger=typeinfo_cast<EffectGameObject*>(o);
            if (!trigger || !trigger->isTrigger() || trigger->isColorTrigger() || trigger->m_objectID==1006 ||
                trigger->m_objectID==31) return false;
            if (!out.type) out.type=trigger->m_objectID;
            if (out.type!=trigger->m_objectID) return false;
            out.objects.push_back(trigger);return true;
        };
        if (auto list=panel->m_gameObjects;list && list->count()) {
            for (unsigned i=0;i<list->count();++i) if (!accept(list->objectAtIndex(i))) return {};
        } else if (!accept(panel->m_gameObject)) return {};
        return out;
    }

    static void keys(std::set<int>& result,CCDictionary* dict) {
        auto array=dict?dict->allKeys():nullptr;
        for (unsigned i=0;array && i<array->count();++i) {
            auto key=array->objectAtIndex(i);
            if (auto n=typeinfo_cast<CCInteger*>(key)) result.insert(n->getValue());
            else if (auto s=typeinfo_cast<CCString*>(key)) result.insert(s->intValue());
        }
    }
    static Schema schema(SetupTriggerPopup* panel,int id) {
        Schema out;
        for (auto dict:{panel->m_triggerValues,panel->m_inputNodes,panel->m_valueToggles,
                panel->m_valueControls,panel->m_customEasingLabels,panel->m_customEasingButtons})
            keys(out.tags,dict);
        keys(out.references,panel->m_idNameInputs);
        if (panel->m_easingLabel) {out.tags.insert(30);out.tags.insert(85);}
        // Alpha predates the generic input registry. Move/Rotate/Toggle use
        // the native dispatcher, including when a different page is visible.
        if (id==1007) out.tags.insert({10,35});
        if (id==901) out.tags.insert({10,28,29,30,85});
        if (id==1049) out.tags.insert(56);
        if (id==1346) out.tags.insert({10,30,68,69,85});
        return out;
    }
    static Values snapshot(SetupTriggerPopup* panel,EffectGameObject* obj,Schema const& fields) {
        Values data;
        for (auto tag:fields.tags) {
            if (!picker::trigger_values::editable(tag,fields.references)) continue;
            auto value=obj->m_objectID==1007 && tag==35?obj->m_opacity:
                obj->m_objectID==1007 && tag==10?obj->m_duration:panel->getTriggerValue(tag,obj);
            if (std::isfinite(value)) data.emplace(tag,value);
        }
        return data;
    }
    static void toast(std::string const& message,bool ok=false) {
        Notification::create(message,ok?NotificationIcon::Success:NotificationIcon::Info,2.5f)->show();
    }
    void interact(CCObject* sender) {
        auto panel=owner.lock();
        auto level=LevelEditorLayer::get();
        if (!panel || !level || !editorAlive(level->m_editorUI) || level->m_playbackMode!=PlaybackMode::Not) return;
        auto sel=selection(panel.data());
        if (!sel.type) return;
        auto action=static_cast<CCNode*>(sender)->getTag();
        auto fields=schema(panel.data(),sel.type);
        if (action==0) {
            auto values=snapshot(panel.data(),sel.objects.front(),fields);
            if (values.empty()) {toast("Este panel no expone valores compatibles para copiar.");return;}
            clipboard={sel.type,std::move(values)};
            toast(sel.objects.size()==1?"Valores del trigger copiados.":"Valores del primer trigger copiados.",true);
            return;
        }
        Values values;
        if (action==1) {
            if (!clipboard.matches(sel.type)) {toast("Primero copia valores de un trigger del mismo tipo.");return;}
            values=picker::trigger_values::select(clipboard.values,fields.tags,fields.references);
        } else {
            auto stock=typeinfo_cast<EffectGameObject*>(GameObject::createWithKey(sel.type));
            if (!stock || stock->m_objectID!=sel.type) {toast("El juego no pudo obtener los valores predeterminados.");return;}
            values=snapshot(panel.data(),stock,fields);
        }
        if (values.empty()) {toast("No hay valores compatibles para aplicar.");return;}
        panel->closeInputNodes();
        if (auto alpha=typeinfo_cast<SetupOpacityPopup*>(panel.data());alpha && sel.type==1007) {
            for (auto obj:sel.objects) {
                if (auto i=values.find(10);i!=values.end()) obj->m_duration=i->second;
                if (auto i=values.find(35);i!=values.end()) obj->m_opacity=i->second;
            }
            alpha->determineStartValues();
        } else {
            std::vector<std::pair<int,int>> wiring;wiring.reserve(sel.objects.size());
            for (auto obj:sel.objects) wiring.emplace_back(obj->m_targetGroupID,obj->m_centerGroupID);
            for (auto [tag,value]:values) panel->valueChanged(tag,value);
            for (std::size_t i=0;i<sel.objects.size();++i) {
                sel.objects[i]->m_targetGroupID=wiring[i].first;
                sel.objects[i]->m_centerGroupID=wiring[i].second;
            }
            if (panel->m_easingLabel) {
                if (auto i=values.find(30);i!=values.end()) panel->m_easingType=static_cast<EasingType>(int(i->second));
                if (auto i=values.find(85);i!=values.end()) panel->m_easingRate=i->second;
                panel->updateEaseLabel();
                if (panel->m_easingRateLabel) panel->updateEaseRateLabel();
                if (panel->m_easingRateButton) panel->toggleEaseRateVisibility();
            }
        }
        level->dirtifyTriggers();
        auto count=sel.objects.size();
        toast(action==1 ? fmt::format("Valores pegados en {} trigger(s).",count)
                        : fmt::format("Valores restaurados en {} trigger(s).",count),true);
    }
    static void glyph(CCDrawNode* d,int kind) {
        auto ink=ccc4f(1,1,.91f,1);
        auto line=[&](float x,float y,float u,float v){d->drawSegment({x,y},{u,v},.56f,ink);};
        auto rect=[&](float x,float y,float w,float h){
            line(x,y,x+w,y);line(x+w,y,x+w,y+h);line(x+w,y+h,x,y+h);line(x,y+h,x,y);
        };
        if (kind==0) {
            line(5,8,5,15);line(5,15,12,15);
            rect(8,5,7,8);line(10,9,13,9);
        } else if (kind==1) {
            rect(6,4,8,11);rect(8,13,4,3);line(8,8,12,8);line(8,6,12,6);
        } else {
            auto p=[](float a){return CCPoint{10.f+4.6f*std::cos(a),10.f+4.6f*std::sin(a)};};
            for (unsigned i=0;i<16;++i) d->drawSegment(p(.55f+i*.31f),p(.55f+(i+1)*.31f),.57f,ink);
            line(14.2f,12.7f,14.6f,15.8f);line(14.2f,12.7f,11.4f,13.2f);
        }
    }
    void adjust(float) {
        auto panel=owner.lock();
        if (!panel || !panel->m_buttonMenu) return;
        auto menu=panel->m_buttonMenu;
        auto window=CCDirector::get()->getWinSize();
        if (previousSize==window && previousPage==panel->m_page) return;
        previousSize=window;previousPage=panel->m_page;
        // Native popups center the button menu in window coordinates.
        auto halfW=std::min(panel->m_width*.5f,window.width*.5f);
        auto halfH=std::min(panel->m_height*.5f,window.height*.5f);
        CCPoint center{window.width*.5f,window.height*.5f};
        std::vector<CCRect> occupied;
        for (auto item:menu->getChildrenExt()) {
            if (!item->isVisible() || item->getID().starts_with("akiomae.editor-tools/trigger-value-")) continue;
            auto r=item->boundingBox();
            auto a=menu->convertToWorldSpace(r.origin);
            auto b=menu->convertToWorldSpace(r.origin+CCPoint{r.size.width,r.size.height});
            if (r.size.width>1 && r.size.height>1)
                occupied.emplace_back(std::min(a.x,b.x)-2,std::min(a.y,b.y)-2,std::abs(b.x-a.x)+4,std::abs(b.y-a.y)+4);
        }
        auto free=[&](CCPoint p) {
            if (p.x<11 || p.y<11 || p.x>window.width-11 || p.y>window.height-11) return false;
            auto r=CCRectMake(p.x-10,p.y-10,20,20);
            return std::ranges::none_of(occupied,[&](CCRect const& o){return r.intersectsRect(o);});
        };
        std::optional<std::array<CCPoint,3>> placement;
        auto tryRow=[&](CCPoint p,CCPoint step) {
            if (placement) return;
            auto q=p+step,r=q+step;
            if (free(p) && free(q) && free(r)) placement=std::array{p,q,r};
        };
        auto top=std::min(window.height-13,center.y+halfH-15);
        if (auto probe=menu->getChildByID(eye)) {
            auto point=menu->convertToWorldSpace(probe->getPosition());
            if (point.x>center.x+halfW) tryRow({point.x,point.y-gap},{0,-gap});
        }
        for (float dy:{0.f,24.f,48.f,72.f}) {
            tryRow({center.x+halfW+13,top-dy},{0,-gap});
            tryRow({center.x-halfW-13,top-dy},{0,-gap});
        }
        tryRow({center.x-gap,center.y+halfH+13},{gap,0});
        tryRow({center.x-gap,center.y-halfH-13},{gap,0});
        // If a large popup nearly fills the window, find a clear strip inside
        // its border instead of covering the native OK or page buttons.
        for (float dy:{12.f,35.f,58.f}) for (float dx:{14.f,37.f,60.f,83.f}) {
            tryRow({center.x+halfW-dx,top-dy},{-gap,0});
        }
        for (unsigned i=0;i<buttons.size();++i) {
            buttons[i]->setVisible(placement.has_value());buttons[i]->setEnabled(placement.has_value());
            if (placement) buttons[i]->setPosition(menu->convertToNodeSpace((*placement)[i]));
        }
    }
    bool init(SetupTriggerPopup* panel) {
        if (!CCNode::init()) return false;
        owner=WeakRef<SetupTriggerPopup>(panel);
        constexpr std::array ids{"akiomae.editor-tools/trigger-value-copy","akiomae.editor-tools/trigger-value-paste",
            "akiomae.editor-tools/trigger-value-default"};
        for (unsigned i=0;i<buttons.size();++i) {
            auto body=CCNode::create();body->setContentSize({size,size});
            auto art=CCDrawNode::create();body->addChild(art,1);
            auto icon=CCDrawNode::create();
            icon->setScale(.8f);icon->setPosition({size*.1f,size*.1f});body->addChild(icon,2);
            if (auto base=ButtonSprite::create(" ",20,true,"bigFont.fnt","GJ_button_01.png",20.f,.35f)) {
                auto dimensions=base->getContentSize();
                base->setScaleX(size/std::max(1.f,dimensions.width));
                base->setScaleY(size/std::max(1.f,dimensions.height));
                base->setPosition({size*.5f,size*.5f});body->addChild(base);
            } else skin::round(art,0,0,size,size,4,0x716d7b,0xffffff,.6f);
            glyph(icon,int(i));
            auto button=CCMenuItemSpriteExtra::create(body,this,menu_selector(TriggerValueTools::interact));
            if (!button) return false;
            button->setTag(int(i));button->setID(ids[i]);button->m_scaleMultiplier=.93f;
            button->setVisible(false);button->setEnabled(false);buttons[i]=Ref<CCMenuItemSpriteExtra>(button);
        }
        for (auto const& button:buttons) panel->m_buttonMenu->addChild(button.data(),110);
        schedule(schedule_selector(TriggerValueTools::adjust),.25f);adjust(0);
        return true;
    }
public:
    static void install(SetupTriggerPopup* panel) {
        if (!panel || !panel->m_mainLayer || !panel->m_buttonMenu || panel->m_mainLayer->getChildByID(id) ||
            !selection(panel).type || nativeActions(panel->m_buttonMenu)==7) return;
        auto node=new TriggerValueTools;
        if (!node->init(panel)) {delete node;return;}
        node->setID(id);panel->m_mainLayer->addChild(node);node->release();
    }
};
}
