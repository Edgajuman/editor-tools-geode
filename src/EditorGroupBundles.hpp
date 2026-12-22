#pragma once

namespace picker::studio {
inline std::optional<std::string> editLinkedBundle(LevelEditorLayer* layer,std::span<GameObject* const> selected,bool dissolve) {
    std::unordered_set<int> links;
    for (auto object:selected) if (object->m_linkedGroup>0) links.insert(object->m_linkedGroup);
    if (links.empty()) return {};
    auto mod=Mod::get();
    auto key=[&](int id) {return fmt::format("selection-bundle/{}/{}",picker::props::levelName(layer),id);};
    struct Change {GameObject* object;int old,marker;};
    std::vector<Change> changes;
    if (dissolve) {
        int bundle=0;
        std::vector<int> markers;
        for (auto id:links) {
            auto pairs=mod->getSavedValue<std::vector<int>>(key(id),{});
            if (pairs.empty() || pairs.size()%2) continue;
            if (bundle) return "Selecciona un solo contenedor de enlaces.";
            bundle=id;markers=std::move(pairs);
        }
        if (!bundle) return {};
        auto members=linkedMembers(layer,bundle);
        if (!members) return "El contenedor ya no existe.";
        for (unsigned i=0;i<members->count();++i) {
            auto object=typeinfo_cast<GameObject*>(members->objectAtIndex(i));
            if (!object || !layer->m_objects->containsObject(object)) continue;
            for (std::size_t j=0;j<markers.size();j+=2) if (member(object,markers[j])) {
                changes.push_back({object,markers[j+1],markers[j]});break;
            }
        }
        if (changes.empty()) return "No quedan objetos con sus enlaces originales registrados.";
        for (auto const& change:changes) {
            if (!relink(layer,change.object,change.old)) return "No se pudo reconstruir un enlace nativo.";
            change.object->removeFromGroup(change.marker);
        }
        mod->setSavedValue(key(bundle),std::vector<int>{});
    } else {
        if (links.size()<2) return {};
        GroupSlots slots(layer);
        std::unordered_map<int,int> markers;
        for (auto link:links) {
            auto marker=slots.takeHigh();
            if (!marker) return "No hay IDs disponibles para recordar los enlaces originales.";
            markers.emplace(link,marker);
        }
        for (unsigned i=0;i<layer->m_objects->count();++i) {
            auto object=typeinfo_cast<GameObject*>(layer->m_objects->objectAtIndex(i));
            if (!object) continue;
            auto it=markers.find(object->m_linkedGroup);
            if (it==markers.end()) continue;
            if (object->m_groupCount>=groupLimit) return "Un objeto ya usa los diez Group IDs. No se cambio la seleccion.";
            changes.push_back({object,object->m_linkedGroup,it->second});
        }
        auto bundle=nextLinkedID(layer);
        if (!bundle || changes.empty()) return "No se pudo preparar el enlace contenedor.";
        std::size_t completed=0;
        for (auto const& change:changes) {
            change.object->addToGroup(change.marker);
            if (!member(change.object,change.marker) || !relink(layer,change.object,bundle)) {
                change.object->removeFromGroup(change.marker);
                for (std::size_t i=0;i<completed;++i) {
                    relink(layer,changes[i].object,changes[i].old);
                    changes[i].object->removeFromGroup(changes[i].marker);
                }
                layer->recreateGroups();
                return "No se pudo agrupar toda la seleccion. Se conservaron los enlaces.";
            }
            ++completed;
        }
        std::vector<int> pairs;
        for (auto const& [id,marker]:markers) {pairs.push_back(marker);pairs.push_back(id);}
        mod->setSavedValue(key(bundle),std::move(pairs));
    }
    if (mod->saveData().isErr()) log::warn("Could not save linked bundles");
    layer->recreateGroups();layer->dirtifyTriggers();
    auto ui=layer->m_editorUI;
    auto list=CCArray::create();
    for (auto const& change:changes) list->addObject(change.object);
    ui->deselectAll();ui->selectObjects(list,true);
    Notification::create(fmt::format("{}: {} objetos.",dissolve?"Enlaces originales restaurados":"Enlaces agrupados",changes.size()),
        NotificationIcon::Success,3.f)->show();
    return std::string{};
}

inline void editGroupBundle(LevelEditorLayer* layer,bool dissolve) {
    auto notice=[](std::string const& message,NotificationIcon icon=NotificationIcon::Info) {
        Notification::create(message,icon,3.f)->show();
    };
    if (!layer || !layer->m_objects || !layer->m_editorUI || !layer->m_level ||
        layer->m_playbackMode!=PlaybackMode::Not) return;
    auto selected=layer->m_editorUI->getSelectedObjects();
    std::vector<GameObject*> objects;
    for (unsigned i=0;selected && i<selected->count();++i)
        if (auto object=typeinfo_cast<GameObject*>(selected->objectAtIndex(i))) objects.push_back(object);
    if (objects.empty() && layer->m_editorUI->m_selectedObject) objects.push_back(layer->m_editorUI->m_selectedObject);
    if (objects.empty()) {notice("Selecciona objetos de los grupos primero.");return;}
    if (auto linked=editLinkedBundle(layer,objects,dissolve);linked) {
        if (!linked->empty()) notice(*linked,NotificationIcon::Warning);
        return;
    }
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
    for (auto object:objects) groups(object,[&](int id){if (!localArtIDs.contains(id)) ids.insert(id);});
    int parent=0;
    if (dissolve) {
        for (auto id:bundles) if (ids.contains(id)) {
            if (parent && parent!=id) {notice("Selecciona un solo grupo contenedor para desagruparlo.");return;}
            parent=id;
        }
        if (!parent) {notice("La seleccion no pertenece a un grupo contenedor de Editor Tools.");return;}
    } else {
        if (ids.size()<2) {notice("Selecciona dos enlaces distintos (cadena nativa) o dos Group IDs.");return;}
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

inline std::vector<int> bundleGroups(LevelEditorLayer* layer) {
    return Mod::get()->getSavedValue<std::vector<int>>("group-bundles-"+picker::props::levelName(layer),{});
}

inline void detachSelectedGroups(LevelEditorLayer* layer) {
    auto notice=[](std::string const& text,NotificationIcon icon=NotificationIcon::Info) {
        Notification::create(text,icon,3.f)->show();
    };
    if (!layer || !layer->m_objects || !layer->m_editorUI || layer->m_playbackMode!=PlaybackMode::Not) return;
    auto selected=layer->m_editorUI->getSelectedObjects();
    if (!selected || !selected->count()) {notice("Selecciona los objetos que quieras sacar de sus grupos.");return;}
    auto mod=Mod::get();
    auto levelName=picker::props::levelName(layer);
    auto bundles=bundleGroups(layer);
    std::unordered_map<int,std::vector<int>> savedLinks;
    struct Snapshot { GameObject* object; std::vector<int> groups; int linked; };
    std::vector<Snapshot> snapshots;
    for (unsigned i=0;i<selected->count();++i) {
        auto object=typeinfo_cast<GameObject*>(selected->objectAtIndex(i));
        if (!object || !layer->m_objects->containsObject(object)) continue;
        Snapshot snapshot{object,{},object->m_linkedGroup};
        for (auto id:bundles) if (member(object,id)) snapshot.groups.push_back(id);
        if (snapshot.linked>0) {
            auto [it,fresh]=savedLinks.try_emplace(snapshot.linked);
            if (fresh) it->second=mod->getSavedValue<std::vector<int>>(fmt::format("selection-bundle/{}/{}",levelName,snapshot.linked),{});
            auto const& pairs=it->second;
            for (std::size_t p=0;p+1<pairs.size();p+=2)
                if (member(object,pairs[p]) && std::ranges::find(snapshot.groups,pairs[p])==snapshot.groups.end())
                    snapshot.groups.push_back(pairs[p]);
        }
        if (!snapshot.groups.empty() || snapshot.linked>0) snapshots.push_back(std::move(snapshot));
    }
    if (snapshots.empty()) {notice("Los objetos seleccionados no pertenecen a grupos editables.");return;}
    layer->m_editorUI->createUndoObject(UndoCommand::Transform,true);
    bool ok=true;
    for (auto const& snapshot:snapshots) {
        for (auto id:snapshot.groups) {
            snapshot.object->removeFromGroup(id);
            if (member(snapshot.object,id)) {ok=false;break;}
        }
        if (ok && snapshot.linked>0) ok=relink(layer,snapshot.object,0);
        if (!ok) break;
        snapshot.object->m_isDirty=true;
    }
    if (!ok) {
        for (auto const& snapshot:snapshots) {
            relink(layer,snapshot.object,snapshot.linked);
            for (auto id:snapshot.groups) if (!member(snapshot.object,id)) snapshot.object->addToGroup(id);
        }
        layer->recreateGroups();layer->dirtifyTriggers();
        notice("No se pudieron retirar todos los grupos; se restauró el estado anterior.",NotificationIcon::Warning);
        return;
    }
    layer->recreateGroups();layer->dirtifyTriggers();
    notice(fmt::format("{} objetos retirados de sus grupos. El resto del grupo se conserva; Ctrl+Z para deshacer.",snapshots.size()),NotificationIcon::Success);
}
}
