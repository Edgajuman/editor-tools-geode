#pragma once

#include <Geode/Geode.hpp>
#include <Geode/loader/ModSettingsManager.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>

namespace picker {
inline void migrateEditorToolsData() {
    using namespace geode::prelude;
    namespace fs=std::filesystem;
    auto mod=Mod::get();
    constexpr auto marker="migrated-from-color-picker-v1";
    if (mod->getSavedValue<bool>(marker,false)) return;
    auto destination=fs::path(mod->getSaveDir().native());
    auto source=destination.parent_path()/"akiomae.color-picker";
    std::error_code ec;
    if (!fs::is_directory(fs::symlink_status(source,ec))) return;
    auto failed=[] { log::warn("Editor Tools could not finish copying the previous mod data; it will retry next time."); };
    auto read=[&](fs::path const& path)->std::optional<matjson::Value> {
        ec.clear();
        auto status=fs::symlink_status(path,ec);
        if (status.type()==fs::file_type::not_found) return matjson::Value::object();
        if (ec || !fs::is_regular_file(status) || fs::file_size(path,ec)>8u*1024*1024 || ec) return {};
        std::ifstream file(path,std::ios::binary);
        if (!file) return {};
        auto text=std::string(std::istreambuf_iterator<char>(file),{});
        auto value=matjson::parse(text);
        if (!value || !value.unwrap().isObject()) return {};
        return std::move(value).unwrap();
    };
    auto saved=read(source/"saved.json");
    auto settings=read(source/"settings.json");
    auto own=read(destination/"settings.json");
    if (!saved || !settings || !own) {failed();return;}

    auto sourceArt=source/"local-art",destArt=destination/"local-art";
    ec.clear();
    auto artStatus=fs::symlink_status(sourceArt,ec);
    if (fs::is_directory(artStatus)) {
        fs::create_directories(destArt,ec);
        if (ec || !fs::is_directory(fs::symlink_status(destArt,ec))) {failed();return;}
        for (fs::directory_iterator it(sourceArt,ec),end;!ec && it!=end;it.increment(ec)) {
            auto const& asset=*it;
            auto name=asset.path().stem().string();
            if (asset.path().extension()!=".img" || name.size()!=24 || !std::ranges::all_of(name,[](char c) {
                return (c>='0' && c<='9') || (c>='a' && c<='f');
            })) continue;
            if (!fs::is_regular_file(asset.symlink_status(ec)) || ec) continue;
            auto size=asset.file_size(ec);
            if (ec) break;
            if (size>24u*1024*1024) continue;
            fs::copy_file(asset.path(),destArt/asset.path().filename(),fs::copy_options::skip_existing,ec);
        }
        if (ec) {failed();return;}
    } else if (artStatus.type()!=fs::file_type::not_found) {failed();return;}

    auto& values=mod->getSaveContainer();
    for (auto const& [key,value]:*saved) if (!values.contains(key)) values[key]=value;
    for (auto const& [key,value]:*settings)
        if (!own->contains(key) && mod->getSetting(key)) (*own)[key]=value;
    if (auto manager=ModSettingsManager::from(mod)) {
        if (!manager->load(*own)) {failed();return;}
        manager->getSaveData();
    }
    mod->setSavedValue(marker,true);
    if (!mod->saveData()) {
        mod->setSavedValue(marker,false);
        failed();
    }
}
}
