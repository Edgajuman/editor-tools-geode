#pragma once

#include <array>
#include <charconv>
#include <optional>
#include <string>
#include <string_view>

namespace picker::release_notice {
using Version=std::array<unsigned,3>;
inline constexpr auto endpoint="https://api.github.com/repos/Edgajuman/editor-tools-geode/releases/latest";
inline constexpr auto links="https://github.com/Edgajuman/editor-tools-geode/releases/tag/";

inline std::optional<Version> version(std::string_view tag) {
    if (tag.empty() || tag.size()>32 || tag.front()!='v') return std::nullopt;
    tag.remove_prefix(1);
    Version parts{};
    for (unsigned i=0;i<parts.size();++i) {
        auto end=tag.find('.');
        if ((i==2)!=(end==std::string_view::npos)) return std::nullopt;
        auto part=tag.substr(0,end);
        if (part.empty() || (part.size()>1 && part.front()=='0')) return std::nullopt;
        auto result=std::from_chars(part.data(),part.data()+part.size(),parts[i]);
        if (result.ec!=std::errc{} || result.ptr!=part.data()+part.size()) return std::nullopt;
        if (i!=2) tag.remove_prefix(end+1);
    }
    return parts;
}
inline bool newer(std::string_view tag,std::string_view installed) {
    auto online=version(tag);
    return online && *online>version(installed).value_or(Version{});
}
inline bool shouldPop(std::string_view available,std::string_view installed,std::string_view seen,bool enabled) {
    return enabled && newer(available,installed) && newer(available,seen);
}
inline std::string url(std::string_view tag) {return version(tag)?std::string(links)+std::string(tag):std::string{};}
}
