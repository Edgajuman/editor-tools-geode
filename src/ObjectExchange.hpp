#pragma once
#include "ObjectExchangeModel.hpp"
#include <Geode/binding/GameManager.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>

namespace picker::studio::exchange {
using namespace geode::prelude;
namespace fs=std::filesystem;
inline bool active(LevelEditorLayer* layer) {
    return layer && layer==LevelEditorLayer::get() && layer->getParent() && layer->m_editorUI &&
        layer->m_playbackMode==PlaybackMode::Not;
}
inline std::string paletteKey(int id,std::string_view native) {
    return fmt::format("gdobj/v1/{}/{:016x}/{}",id,identity(native),native.size());
}
inline fs::path storage() {return fs::path(Mod::get()->getSaveDir().native())/"shared-objects";}
inline std::optional<std::string> read(fs::path const& path) {
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    auto size=in.tellg();
    if (!in || size<=0 || std::uintmax_t(std::streamoff(size))>std::string{}.max_size()) return {};
    try {
        std::string raw(static_cast<std::size_t>(size),'\0');in.seekg(0);
        if (!in.read(raw.data(),std::streamsize(size))) return {};
        return raw;
    } catch (std::bad_alloc const&) {return {};}
}
inline std::set<int> nativeIds(GameManager* manager) {
    std::set<int> ids;
    auto keys=manager && manager->m_customObjectDict?manager->m_customObjectDict->allKeys():nullptr;
    for (unsigned i=0;keys && i<keys->count();++i)
        if (auto key=typeinfo_cast<CCString*>(keys->objectAtIndex(i))) ids.insert(key->intValue());
    return ids;
}
inline void notice(std::string const& text,bool success=false) {
    Notification::create(text,success?NotificationIcon::Success:NotificationIcon::Info,4)->show();
}
inline std::optional<std::string> expanded(int id,std::string_view native,bool& missing) {
    missing=false;
    auto packageId=Mod::get()->getSavedValue<std::string>(paletteKey(id,native)+"/file");
    if (packageId.empty()) return {};
    if (packageId.size()!=32 || packageId.find_first_not_of("0123456789abcdef")!=std::string::npos) {missing=true;return {};}
    auto data=read(storage()/(packageId+".gdobj"));
    auto package=data?decode(*data):std::nullopt;
    if (!package) {missing=true;return {};}
    // Remove only the package header; object and color data are already contiguous.
    data->erase(0,std::size_t(package->objects.data()-data->data()));
    return data;
}
inline void exportSelection(LevelEditorLayer* layer) {
    if (!active(layer)) return;
    auto ui=layer->m_editorUI;
    auto selection=ui->getSelectedObjects();
    if ((!selection || selection->count()==0) && ui->m_selectedObject) {
        selection=CCArray::create();selection->addObject(ui->m_selectedObject);
    }
    if (!selection || !selection->count()) {
        notice("Selecciona los objetos y triggers que quieras compartir.");return;
    }
    auto objects=ui->copyObjects(selection,false,false);
    auto colored=ui->copyObjects(selection,true,false);
    if (!count(objects) || !colored.starts_with(objects) || !palette(std::string_view(colored).substr(objects.size()))) {
        notice("El juego no devolvió una copia de objetos válida.");return;
    }
    auto package=encode(objects,std::string_view(colored).substr(objects.size()));
    using namespace geode::utils::file;
    FilePickOptions options;options.filters.push_back({"Objeto Geometry Dash",{"*.gdobj"}});
    async::spawn(pick(PickMode::SaveFile,std::move(options)),[package=std::move(package)](PickResult result) {
        if (result.isErr()) {notice("No se pudo abrir el diálogo para guardar.");return;}
        auto path=std::move(result).unwrap();
        if (!path) return;
        auto file=fs::path(path->native());
        if (file.extension()!=L".gdobj" && file.extension()!=L".GDOBJ") file+=L".gdobj";
        std::ofstream out(file,std::ios::binary|std::ios::trunc);
        if (!out.write(package.data(),std::streamsize(package.size())).flush()) {notice("No se pudo escribir el archivo .gdobj.");return;}
        notice("Archivo .gdobj exportado.",true);
    });
}
inline void importPreset(LevelEditorLayer* layer) {
    if (!active(layer)) return;
    using namespace geode::utils::file;
    FilePickOptions options;options.filters.push_back({"Objeto Geometry Dash",{"*.gdobj"}});
    async::spawn(pick(PickMode::OpenFile,std::move(options)),[weak=WeakRef<LevelEditorLayer>(layer)](PickResult result) {
        auto editor=weak.lock();
        if (!active(editor.data())) return;
        if (result.isErr()) {notice("No se pudo abrir el diálogo de importación.");return;}
        auto path=std::move(result).unwrap();
        if (!path) return;
        auto raw=read(fs::path(path->native()));
        if (!raw) {notice("No se pudo leer el .gdobj. Comprueba el archivo y la memoria disponible.");return;}
        auto package=decode(*raw);
        if (!package) {notice("Formato .gdobj inválido o versión incompatible.");return;}
        auto manager=GameManager::sharedState();
        auto ids=nativeIds(manager);
        if (!manager || !manager->m_customObjectDict) {notice("No se pudo abrir la biblioteca nativa.");return;}
        std::string packageId;
        std::string entry;
        // The palette builds previews eagerly. Keep large structures as one
        // library entry without rebuilding thousands of sprites at every open.
        if (package->objectCount>1000 || package->objects.size()>2*1024*1024) {
            packageId=fmt::format("{:016x}{:016x}",identity(package->objects),identity(package->colors));
            entry=fmt::format("1,211,2,{},3,{},21,1011;",identity(package->objects)%10000,identity(package->colors)%10000);
            std::error_code ec;
            fs::create_directories(storage(),ec);
            std::ofstream out(storage()/(packageId+".gdobj"),std::ios::binary|std::ios::trunc);
            if (ec || !out.write(raw->data(),std::streamsize(raw->size())).flush()) {notice("No se pudo guardar la estructura en la biblioteca.");return;}
        } else entry=package->objects;
        manager->addNewCustomObject(entry);
        auto after=nativeIds(manager);
        auto added=std::ranges::find_if(after,[&](int id){return !ids.contains(id);});
        if (added==after.end()) {notice("El juego no pudo añadir el objeto a su biblioteca.");return;}
        auto mod=Mod::get();
        if (packageId.empty()) mod->setSavedValue(paletteKey(*added,entry),std::string(package->colors));
        else mod->setSavedValue(paletteKey(*added,entry)+"/file",std::move(packageId));
        if (mod->saveData().isErr()) log::warn("Editor Tools no pudo guardar la paleta del .gdobj.");
        editor->m_editorUI->reloadCustomItems();
        notice(fmt::format("{} objetos añadidos a Objetos personalizados.",package->objectCount),true);
    });
}
}
