#pragma once

namespace picker::studio {
inline CCArray* linkedMembers(LevelEditorLayer* layer,int id) {
    return layer && layer->m_linkedGroupDict && id>0?
        typeinfo_cast<CCArray*>(layer->m_linkedGroupDict->objectForKey(id)):nullptr;
}
inline int nextLinkedID(LevelEditorLayer* layer) {
    if (!layer || !layer->m_linkedGroupDict) return 0;
    auto id=std::max(0,layer->m_lastUsedLinkedID);
    for (int i=0;i<5000 && id<999999;++i) {
        ++id;
        if (!layer->m_linkedGroupDict->objectForKey(id)) {
            layer->m_lastUsedLinkedID=id;return id;
        }
    }
    return 0;
}
inline bool relink(LevelEditorLayer* layer,GameObject* object,int id) {
    if (!layer || !layer->m_linkedGroupDict || !object || id<0) return false;
    if (object->m_linkedGroup==id) return true;
    auto slots=layer->m_linkedGroupDict;
    auto old=object->m_linkedGroup;
    auto destination=linkedMembers(layer,id);
    if (id && !destination) {
        if (slots->objectForKey(id)) return false;
        destination=CCArray::create();
        if (!destination) return false;
        slots->setObject(destination,id);
    }
    if (auto source=linkedMembers(layer,old)) {
        source->removeObject(object);
        if (!source->count()) slots->removeObjectForKey(old);
    }
    if (destination && !destination->containsObject(object)) destination->addObject(object);
    object->m_linkedGroup=id;object->m_isDirty=true;return true;
}
inline int linkDecoration(LevelEditorLayer* layer,CCArray* objects) {
    if (!objects || objects->count()<2) return 0;
    std::vector<GameObject*> items;
    for (unsigned i=0;i<objects->count();++i)
        if (auto object=typeinfo_cast<GameObject*>(objects->objectAtIndex(i));object && !object->isTrigger())
            items.push_back(object);
    if (items.size()<2) return 0;
    auto link=nextLinkedID(layer);
    if (!link) return 0;
    for (auto object:items) relink(layer,object,link);
    return link;
}
inline void linkFreshDecoration(LevelEditorLayer* layer,CCArray* objects) {
    if (!objects || objects->count()<2) return;
    auto link=nextLinkedID(layer);
    if (!link) return;
    auto members=CCArray::create();
    if (!members) return;
    layer->m_linkedGroupDict->setObject(members,link);
    for (unsigned i=0;i<objects->count();++i) {
        auto object=typeinfo_cast<GameObject*>(objects->objectAtIndex(i));
        if (!object || object->isTrigger()) continue;
        if (auto old=linkedMembers(layer,object->m_linkedGroup);old && old!=members) {
            old->removeObject(object);
            if (!old->count()) layer->m_linkedGroupDict->removeObjectForKey(object->m_linkedGroup);
        }
        members->addObject(object);
        object->m_linkedGroup=link;object->m_isDirty=true;
    }
    if (!members->count()) layer->m_linkedGroupDict->removeObjectForKey(link);
}
}
