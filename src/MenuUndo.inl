namespace {
class EditorMenuUndo final : public CCNode {
    using State=EditorMenuState;
    static constexpr auto id="akiomae.editor-tools/menu-undo";
    FLAlertLayer* owner=nullptr;
    LevelEditorLayer* editor=nullptr;
    picker::menu_history::History<State> history;
    std::function<State()> read;
    std::function<bool(State const&)> restore;
    std::chrono::steady_clock::time_point nextSample{};
    bool applying=false;

    static FLAlertLayer* top(CCNode* root,CCNode* skip,unsigned depth=5) {
        if (!root || root==skip || !depth || !root->isRunning() || !root->isVisible() ||
            typeinfo_cast<CCMenu*>(root)) return nullptr;
        FLAlertLayer* result=nullptr;
        int z=std::numeric_limits<int>::min();
        for (auto child:root->getChildrenExt()) {
            if (child->getZOrder()<z) continue;
            if (auto nested=top(child,skip,depth-1)) {result=nested;z=child->getZOrder();}
        }
        return result?result:typeinfo_cast<FLAlertLayer*>(root);
    }
    bool active() {
        auto l=LevelEditorLayer::get();
        return l && l==editor && editorAlive(l->m_editorUI) && owner->m_mainLayer==getParent() &&
            owner->isRunning() && owner->isVisible() &&
            top(CCDirector::get()->getRunningScene(),l->m_objectLayer)==owner;
    }
    static bool editingText(CCNode* node,unsigned depth=7) {
        if (!node || !depth || !node->isVisible()) return false;
        if (auto input=typeinfo_cast<CCTextInputNode*>(node);input && input->m_selected) return true;
        if (auto slider=typeinfo_cast<Slider*>(node);slider && slider->getThumb() && slider->getThumb()->isSelected()) return true;
        for (auto child:node->getChildrenExt()) if (editingText(child,depth-1)) return true;
        return false;
    }
    void sample(bool group,bool rebase=false) {
        if (applying) return;
        auto value=read();
        if (!value.empty() && std::ranges::all_of(value,[](double v){return std::isfinite(v);})) {
            if (rebase) history.rebase(std::move(value));
            else history.observe(std::move(value),group);
        }
    }
    void visit() override {
        auto now=std::chrono::steady_clock::now();
        if (now>=nextSample) {
            nextSample=now+std::chrono::milliseconds(picker::platform::memoryPressure()?160:65);
            if (active()) sample(picker::platform::held(picker::platform::Key::LeftButton) || editingText(owner->m_mainLayer));
        }
        CCNode::visit();
    }
    void onExit() override {
        history.clear();CCNode::onExit();
    }
    template<class T,class... Fields>
    static State fields(T* target,Fields... f) {
        return target?State{static_cast<double>(target->*f)...}:State{};
    }
    template<class T,class... Fields>
    static bool assign(State const& state,T* target,Fields... f) {
        if (!target || state.size()!=sizeof...(f)) return false;
        std::size_t i=0;
        ((target->*f=static_cast<std::remove_cvref_t<decltype(target->*f)>>(state[i++])),...);
        return true;
    }
    static std::vector<GameObject*> targets(SetGroupIDLayer* group) {
        std::vector<GameObject*> items;
        if (auto list=group->m_targetObjects;list && list->count()) {
            if (list->count()>128) return {};
            items.reserve(list->count());
            for (unsigned i=0;i<list->count();++i) {
                if (auto object=typeinfo_cast<GameObject*>(list->objectAtIndex(i))) items.push_back(object);
                else return {};
            }
        } else if (group->m_targetObject) items.push_back(group->m_targetObject);
        return items;
    }
    static std::vector<int> groups(GameObject* object) {
        std::vector<int> ids;
        if (object->m_groups) {
            auto slots=reinterpret_cast<short const*>(object->m_groups);
            for (int i=0;i<std::clamp<int>(object->m_groupCount,0,picker::studio::groupLimit);++i)
                if (slots[i]>0) ids.push_back(slots[i]);
        }
        return ids;
    }
    static State groupSnapshot(SetGroupIDLayer* group) {
        auto objects=targets(group);if (objects.empty()) return {};
        State state{double(objects.size())};
        for (auto object:objects) {
            auto ids=groups(object);
            state.insert(state.end(),{double(object->m_editorLayer),double(object->m_editorLayer2),
                double(int(object->m_zLayer)),double(object->m_zOrder),double(ids.size())});
            state.insert(state.end(),ids.begin(),ids.end());
        }
        return state;
    }
    bool restoreGroups(SetGroupIDLayer* group,State const& state) {
        auto objects=targets(group);
        if (objects.empty() || state.empty() || double(objects.size())!=state[0]) return false;
        // Validate the shape before restoring any of the selected objects.
        std::size_t j=1;
        for (std::size_t i=0;i<objects.size();++i) {
            if (j+5>state.size()) return false;
            auto n=std::size_t(state[j+4]);j+=5+n;
            if (j>state.size()) return false;
        }
        if (j!=state.size()) return false;
        j=1;
        bool changedGroups=false;
        for (auto object:objects) {
            object->m_editorLayer=static_cast<short>(state[j++]);
            object->m_editorLayer2=static_cast<short>(state[j++]);
            object->m_zLayer=static_cast<ZLayer>(int(state[j++]));
            object->m_zOrder=int(state[j++]);
            auto n=std::size_t(state[j++]);
            std::vector<int> wanted(state.begin()+j,state.begin()+j+n);j+=n;
            auto previous=groups(object);
            for (auto old:previous) if (std::ranges::find(wanted,old)==wanted.end()) {
                object->removeFromGroup(old);changedGroups=true;
            }
            for (auto id:wanted) if (std::ranges::find(previous,id)==previous.end()) {
                object->addToGroup(id);changedGroups=true;
            }
        }
        group->determineStartValues();
        group->updateZLayerButtons();
        group->updateGroupIDButtons();
#if defined(_WIN32)
        group->updateEditorLabel();group->updateEditorLabel2();group->updateZOrderLabel();
#else
        if (group->m_editorLayerInput) group->m_editorLayerInput->setString(std::to_string(group->m_editorLayerValue));
        if (group->m_editorLayer2Input) group->m_editorLayer2Input->setString(std::to_string(group->m_editorLayer2Value));
        if (group->m_zOrderInput) group->m_zOrderInput->setString(std::to_string(group->m_zOrderValue));
#endif
        if (changedGroups) {editor->recreateGroups();editor->dirtifyTriggers();}
        return true;
    }
    static ccHSVValue readHSV(State const& state,std::size_t offset) {
        return cchsv(static_cast<float>(state[offset]),static_cast<float>(state[offset+1]),static_cast<float>(state[offset+2]),
            state[offset+3]!=0.,state[offset+4]!=0.);
    }
    static std::vector<GameObject*> colorTargets(CustomizeObjectLayer* colors) {
        auto list=colors->m_targetObjects;
        if (!list || !list->count())
            return colors->m_targetObject?std::vector<GameObject*>{colors->m_targetObject}:std::vector<GameObject*>{};
        if (list->count()>128) return {};
        std::vector<GameObject*> result;
        result.reserve(list->count());
        for (unsigned i=0;i<list->count();++i) {
            auto obj=typeinfo_cast<GameObject*>(list->objectAtIndex(i));
            if (!obj) return {};
            result.push_back(obj);
        }
        return result;
    }
    static constexpr auto colorParts=std::array{picker::editor::Part::Base,picker::editor::Part::Detail};
    static State objectColorSnapshot(CustomizeObjectLayer* menu) {
        auto targets=colorTargets(menu);
        if (targets.empty()) return {};
        State state;
        state.reserve(12*targets.size());
        for (auto obj:targets) for (auto part:colorParts) {
            if (auto slot=picker::editor::spriteFor(obj,part)) {
                auto h=slot->m_hsv;
                state.insert(state.end(),{double(slot->m_colorID),h.h,h.s,h.v,double(h.absoluteSaturation),double(h.absoluteBrightness)});
            } else state.insert(state.end(),{-65536.,0.,0.,0.,0.,0.});
        }
        return state;
    }
    bool restoreObjectColors(CustomizeObjectLayer* menu,State const& state) {
        auto targets=colorTargets(menu);
        if (targets.empty() || state.size()!=12*targets.size()) return false;
        std::size_t offset=0;
        for (auto obj:targets) for (auto part:colorParts) {
            if (bool(picker::editor::spriteFor(obj,part))!=(state[offset]!=-65536.)) return false;
            offset+=6;
        }
        offset=0;
        for (auto obj:targets) {
            for (auto part:colorParts) {
                if (auto slot=picker::editor::spriteFor(obj,part)) {
                    slot->m_colorID=int(state[offset]);slot->m_hsv=readHSV(state,offset+1);
                }
                offset+=6;
            }
            obj->updateHSVState();obj->saveActiveColors();editor->manualUpdateObjectColors(obj);
        }
        menu->determineStartValues();menu->updateCurrentSelection();menu->updateHSVButtons();menu->updateColorSprite();
        editor->m_editorUI->updateEditColorButton();
        return true;
    }
    static picker::menu_history::ColorSections nativeColorSections(ColorSelectPopup* color) {
        return {color->m_colorPicker!=nullptr,color->m_opacitySlider || color->m_opacityLabel,
            color->m_fadeTimeInput || color->m_fadeTimeSlider,color->m_hsvWidget!=nullptr};
    }
    static State nativeColorSnapshot(ColorSelectPopup* color) {
        auto present=nativeColorSections(color);
        auto c=color->m_currentColor;auto h=color->m_hsv;
        return State{present.rgb?double(c.r):0.,present.rgb?double(c.g):0.,present.rgb?double(c.b):0.,
            present.opacity?color->m_opacity:0.f,present.duration?color->m_fadeTime:0.f,
            present.hsv?h.h:0.f,present.hsv?h.s:1.f,present.hsv?h.v:1.f,
            double(present.hsv && h.absoluteSaturation),double(present.hsv && h.absoluteBrightness),
            color->m_fadeTimeSlider?color->m_fadeTimeSlider->getValue():0.f};
    }
    static bool restoreNativeColor(ColorSelectPopup* color,State const& state) {
        using namespace picker::menu_history;
        if (state.size()!=colorSnapshotSize) return false;
        auto changes=colorChanges(nativeColorSnapshot(color),state,nativeColorSections(color));
        // Restore only changed sections actually present in this popup. The
        // channel picker has no duration input and updateDurLabel dereferences it.
        if (changes.duration) {
            color->m_fadeTime=float(state[4]);
            if (color->m_gameObject || color->m_gameObjects) color->updateDuration();
            if (color->m_fadeTimeInput) color->m_fadeTimeInput->setString(fmt::format("{:.2f}",color->m_fadeTime));
            if (color->m_fadeTimeSlider) color->m_fadeTimeSlider->setValue(float(state[10]));
        }
        if (changes.opacity) {
            color->m_opacity=float(state[3]);
            if (color->m_gameObject || color->m_gameObjects || color->m_colorAction) color->updateOpacity();
            if (color->m_opacityLabel) color->updateOpacityLabel();
            if (color->m_opacitySlider) color->m_opacitySlider->setValue(std::clamp(color->m_opacity,0.f,1.f));
        }
        if (changes.hsv) {
            color->m_hsv=readHSV(state,5);
            color->m_hsvWidget->m_hsv=color->m_hsv;
            color->m_hsvWidget->updateSliders();color->m_hsvWidget->updateLabels();
            color->updateHSVValue();
        }
        if (changes.rgb) {
            auto value=ccc3(GLubyte(state[0]),GLubyte(state[1]),GLubyte(state[2]));
            color->m_colorPicker->setColorValue(value);
            color->colorValueChanged(value);
        }
        return changes.rgb || changes.opacity || changes.duration || changes.hsv;
    }
    bool adapt(FLAlertLayer* panel) {
        if (auto color=typeinfo_cast<ColorSelectPopup*>(panel)) {
            read=[color]{return nativeColorSnapshot(color);};
            restore=[color](State const& state){return restoreNativeColor(color,state);};
        } else if (auto alpha=typeinfo_cast<SetupOpacityPopup*>(panel);alpha && alpha->m_gameObject &&
            (!alpha->m_gameObjects || alpha->m_gameObjects->count()<=1)) {
            read=[alpha]{return State{alpha->m_opacity,alpha->m_fadeTime,
                alpha->m_opacitySlider?alpha->m_opacitySlider->getValue():alpha->m_opacity,
                alpha->m_fadeTimeSlider?alpha->m_fadeTimeSlider->getValue():0.f};};
            restore=[alpha](State const& v) {
                if (v.size()!=4 || !alpha->m_gameObject) return false;
                alpha->m_opacity=float(v[0]);alpha->m_gameObject->m_opacity=alpha->m_opacity;
                alpha->m_fadeTime=float(v[1]);alpha->m_gameObject->m_duration=alpha->m_fadeTime;
                if (alpha->m_opacitySlider) alpha->m_opacitySlider->setValue(float(v[2]));
                if (alpha->m_fadeTimeSlider) alpha->m_fadeTimeSlider->setValue(float(v[3]));
                if (alpha->m_fadeTimeInput) alpha->m_fadeTimeInput->setString(fmt::format("{:.2f}",alpha->m_fadeTime));
                if (alpha->m_opacityLabel) alpha->updateOpacityLabel();
                return true;
            };
        } else if (auto colors=typeinfo_cast<CustomizeObjectLayer*>(panel)) {
            read=[colors]{return objectColorSnapshot(colors);};
            restore=[this,colors](State const& state){return restoreObjectColors(colors,state);};
        } else if (auto pulse=typeinfo_cast<SetupPulsePopup*>(panel)) {
            read=[pulse] {
                auto c=pulse->m_currentColor;auto h=pulse->m_hsv;
                return State{double(c.r),double(c.g),double(c.b),pulse->m_fadeInTime,pulse->m_holdTime,pulse->m_fadeOutTime,
                    h.h,h.s,h.v,double(h.absoluteSaturation),double(h.absoluteBrightness)};
            };
            restore=[pulse](State const& state) {
                if (state.size()!=11) return false;
                auto value=ccc3(GLubyte(state[0]),GLubyte(state[1]),GLubyte(state[2]));
                if (pulse->m_colorPicker) pulse->m_colorPicker->setColorValue(value);
                pulse->colorValueChanged(value);
                pulse->m_fadeInTime=float(state[3]);pulse->m_holdTime=float(state[4]);pulse->m_fadeOutTime=float(state[5]);
                pulse->updateFadeInTime();pulse->updateHoldTime();pulse->updateFadeOutTime();
                auto put=[](CCTextInputNode* field,float seconds) {
                    if (field) field->setString(fmt::format("{:.2f}",seconds));
                };
                put(pulse->m_fadeInInput,pulse->m_fadeInTime);put(pulse->m_holdInput,pulse->m_holdTime);put(pulse->m_fadeOutInput,pulse->m_fadeOutTime);
                pulse->m_hsv=readHSV(state,6);
                if (pulse->m_hsvWidget) {
                    pulse->m_hsvWidget->m_hsv=pulse->m_hsv;
                    pulse->m_hsvWidget->updateSliders();pulse->m_hsvWidget->updateLabels();
                }
                pulse->updateHSVValue();
                return true;
            };
        } else if (auto hsv=typeinfo_cast<HSVWidgetPopup*>(panel);hsv && hsv->m_widget) {
            read=[hsv] {
                auto h=hsv->m_widget->m_hsv;
                return State{h.h,h.s,h.v,double(h.absoluteSaturation),double(h.absoluteBrightness)};
            };
            restore=[hsv](State const& v) {
                if (v.size()!=5 || !hsv->m_widget) return false;
                auto widget=hsv->m_widget;widget->m_hsv=readHSV(v,0);
                widget->updateSliders();widget->updateLabels();
                if (widget->m_delegate) widget->m_delegate->hsvChanged(widget);
                return true;
            };
        } else if (auto group=typeinfo_cast<SetGroupIDLayer*>(panel)) {
            read=[group]{return groupSnapshot(group);};
            restore=[this,group](State const& state){return restoreGroups(group,state);};
#if !defined(_WIN32)
        } else if (auto font=typeinfo_cast<SelectFontLayer*>(panel);font && font->m_editorLayer==editor) {
            read=[font]{return State{double(font->m_font)};};
            restore=[this,font](State const& v) {
                if (v.size()!=1) return false;
                font->m_font=int(v[0]);editor->updateLevelFont(font->m_font);
                return true;
            };
#endif
        } else if (auto lvl=typeinfo_cast<LevelSettingsLayer*>(panel)) {
            using L=LevelSettingsObject;
            auto items=std::tuple{&L::m_startMode,&L::m_startSpeed,&L::m_startMini,&L::m_startDual,
                &L::m_twoPlayerMode,&L::m_platformerMode,&L::m_backgroundIndex,&L::m_groundIndex,
                &L::m_middleGroundIndex,&L::m_groundLineIndex,&L::m_fontIndex};
            read=[lvl,items]{return std::apply([&](auto... f){return fields(lvl->m_settingsObject,f...);},items);};
            restore=[this,lvl,items](State const& v) {
                auto settings=lvl->m_settingsObject;
                if (!settings) return false;
                auto font=settings->m_fontIndex;
                if (!std::apply([&](auto... f){return assign(v,settings,f...);},items)) return false;
                lvl->m_speed=settings->m_startSpeed;
                lvl->updateGameplayModeButtons();lvl->updateColorSprites();
                if (font!=settings->m_fontIndex) editor->updateLevelFont(settings->m_fontIndex);
                editor->updateEditorMode();
                return true;
            };
        } else if (auto trigger=typeinfo_cast<SetupTriggerPopup*>(panel)) {
            read=[trigger]{return TriggerValueTools::undoSnapshot(trigger);};
            restore=[this,trigger](State const& state){return TriggerValueTools::undoRestore(trigger,editor,state);};
        }
        return bool(read) && bool(restore);
    }
public:
    static void attach(FLAlertLayer* popup,LevelEditorLayer* l,std::function<State()> customRead={},
        std::function<bool(State const&)> customRestore={}) {
        if (!popup || !popup->m_mainLayer || popup->m_mainLayer->getChildByID(id) || !l || !editorAlive(l->m_editorUI)) return;
        auto node=new EditorMenuUndo;node->owner=popup;node->editor=l;
        if (!node->init()) {delete node;return;}
        if (customRead && customRestore) {node->read=std::move(customRead);node->restore=std::move(customRestore);}
        else if (!node->adapt(popup)) {delete node;return;}
        node->setID(id);popup->m_mainLayer->addChild(node);node->sample(false);node->release();
    }
    static void install() {
        static auto listener=KeyboardInputEvent().listen([](KeyboardInputData& key) {
            using K=enumKeyCodes;
            if (key.action!=KeyboardInputData::Action::Press || !picker::platform::held(picker::platform::Key::Ctrl) ||
                picker::platform::held(picker::platform::Key::Alt) ||
                (key.key!=K::KEY_Z && key.key!=K::KEY_Y)) return false;
            auto l=LevelEditorLayer::get();
            if (!l || !editorAlive(l->m_editorUI)) return false;
            auto panel=top(CCDirector::get()->getRunningScene(),l->m_objectLayer);
            const bool redo=key.key==K::KEY_Y || picker::platform::held(picker::platform::Key::Shift);
            if (!panel) {
                auto opacity=picker::studio::OnionOverlay::from(l);
                return opacity && opacity->undoHovered(redo);
            }
            auto node=panel && panel->m_mainLayer?typeinfo_cast<EditorMenuUndo*>(panel->m_mainLayer->getChildByID(id)):nullptr;
            if (!node || !node->active() || node->applying) return false;
            Ref<EditorMenuUndo> keep(node);
            Ref<FLAlertLayer> keepPanel(panel);
            node->sample(picker::platform::held(picker::platform::Key::LeftButton) || editingText(panel->m_mainLayer));
            node->applying=true;
            bool changed=node->history.apply(redo,[&](State const& data){return node->restore(data);});
            node->applying=false;
            if (changed) node->sample(false,true);
            return true;
        },-9500);
    }
};
void attachEditorMenuHistory(FLAlertLayer* panel,std::function<EditorMenuState()> read,
    std::function<bool(EditorMenuState const&)> restore) {
    EditorMenuUndo::attach(panel,LevelEditorLayer::get(),std::move(read),std::move(restore));
}
}
