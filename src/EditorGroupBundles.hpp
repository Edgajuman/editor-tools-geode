#pragma once

namespace picker::studio {
inline void editGroupBundle(LevelEditorLayer* layer,bool dissolve) {
    auto notice=[](std::string const& message,NotificationIcon icon=NotificationIcon::Info) {
        Notification::create(message,icon,3.f)->show();
    };
    if (!layer || !layer->m_objects || !layer->m_editorUI || !layer->m_level ||
        layer->m_playbackMode!=PlaybackMode::Not) return;
    auto selected=layer->m_editorUI->getSelectedObjects();
    if (!selected || !selected->count()) {notice("Selecciona objetos de los grupos primero.");return;}
    auto mod=Mod::get();
    auto key="group-bundles-"+picker::props::levelName(layer);
    auto bundles=mod->getSavedValue<std::vector<int>>(key,{});
    std::unordered_set<int> ids;
    std::unordered_set<int> localArtIDs;
    for (auto const& asset:picker::props::Library::get().bindings()) {
        localArtIDs.insert(asset.a);localArtIDs.insert(asset.b);
    }
    auto groups=[](GameObject* object,auto fn) {
        auto values=reinterpret_cast<short const*>(object->m_groups);
        for (int i=0;values && i<std::clamp<int>(object->m_groupCount,0,groupLimit);++i)
            if (values[i]>0) fn(static_cast<int>(values[i]));
    };
    for (unsigned i=0;i<selected->count();++i)
        if (auto object=typeinfo_cast<GameObject*>(selected->objectAtIndex(i)))
            groups(object,[&](int id){if (!localArtIDs.contains(id)) ids.insert(id);});
    int parent=0;
    if (dissolve) {
        for (auto id:bundles) if (ids.contains(id)) {
            if (parent && parent!=id) {notice("Selecciona un solo grupo contenedor para desagruparlo.");return;}
            parent=id;
        }
        if (!parent) {notice("La seleccion no pertenece a un grupo contenedor de Editor Tools.");return;}
    } else {
        if (ids.size()<2) {notice("Selecciona miembros de al menos dos grupos nativos.");return;}
        GroupSlots slots(layer);
        for (auto id:bundles) slots.reserve(id);
        parent=slots.take();
        if (!parent) {notice("No hay IDs de grupo libres.",NotificationIcon::Warning);return;}
    }
    std::vector<GameObject*> members;
    for (unsigned i=0;i<layer->m_objects->count();++i) {
        auto object=typeinfo_cast<GameObject*>(layer->m_objects->objectAtIndex(i));
        if (!object) continue;
        bool chosen=false;
        groups(object,[&](int id){chosen|=dissolve?id==parent:ids.contains(id);});
        if (!chosen) continue;
        if (!dissolve && object->m_groupCount>=groupLimit) {
            notice("Un objeto ya tiene 10 grupos. No se cambio ningun objeto.",NotificationIcon::Warning);return;
        }
        members.push_back(object);
    }
    if (members.empty()) return;
    std::size_t done=0;
    for (auto object:members) {
        if (dissolve) object->removeFromGroup(parent);else object->addToGroup(parent);
        if (member(object,parent)==dissolve) break;
        object->m_isDirty=true;++done;
    }
    if (done!=members.size()) {
        for (std::size_t i=0;i<done;++i) {
            if (dissolve) members[i]->addToGroup(parent);else members[i]->removeFromGroup(parent);
        }
        layer->recreateGroups();
        notice("No se pudo modificar todo el grupo.",NotificationIcon::Warning);return;
    }
    if (dissolve) std::erase(bundles,parent);else bundles.push_back(parent);
    mod->setSavedValue(key,std::move(bundles));
    if (mod->saveData().isErr()) log::warn("Could not save group-bundle metadata");
    layer->recreateGroups();layer->dirtifyTriggers();
    notice(fmt::format("{} #{}: {} objetos. Sus grupos originales se conservan.",
        dissolve?"Contenedor retirado":"Contenedor nativo",parent,members.size()),NotificationIcon::Success);
}
}
