#pragma once

#include <algorithm>
#include <charconv>
#include <cmath>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace picker::selection_filter {
enum class Mode { None, RGB, HSV };
enum class Part { Either, Base, Detail };
struct Hsv {
    float h=0,s=1,v=1;
    bool addS=false,addV=false;
    friend bool operator==(Hsv const&,Hsv const&)=default;
};
struct Rule {
    bool enabled=false;
    std::vector<int> ids;
    Mode mode=Mode::None;
    Part part=Part::Either;
    unsigned rgb=0xffffff;
    Hsv hsv;
    bool typeMatches(int id) const {
        return ids.empty() || std::ranges::binary_search(ids,id);
    }
    bool valid() const {return !ids.empty() || mode!=Mode::None;}
};
inline constexpr std::size_t maxTypes=128;
// Quick actions replace the rule rather than silently intersecting it with an older filter.
inline Rule onlyTypes(std::vector<int> ids) {
    std::ranges::sort(ids);
    ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
    Rule rule;
    if (!ids.empty() && ids.size()<=maxTypes && ids.front()>0) {
        rule.enabled=true;rule.ids=std::move(ids);
    }
    return rule;
}
inline constexpr bool separation(char c) {return c==' ' || c==',' || c==';' || c=='\t';}
inline std::optional<std::vector<int>> parseIDs(std::string_view value) {
    std::vector<int> ids;
    while (!value.empty()) {
        if (separation(value.front())) {value.remove_prefix(1);continue;}
        int id=0;
        auto [end,ec]=std::from_chars(value.data(),value.data()+value.size(),id);
        if (ec!=std::errc{} || id<1 || id>9999999 ||
            (end!=value.data()+value.size() && !separation(*end)) || ids.size()==maxTypes) return {};
        ids.push_back(id);value.remove_prefix(static_cast<std::size_t>(end-value.data()));
    }
    std::ranges::sort(ids);
    ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
    return ids;
}
inline std::optional<unsigned> parseRGB(std::string_view value) {
    while (!value.empty() && value.front()==' ') value.remove_prefix(1);
    while (!value.empty() && value.back()==' ') value.remove_suffix(1);
    if (value.starts_with('#')) value.remove_prefix(1);
    if (value.size()!=6) return {};
    unsigned rgb=0;
    auto [end,ec]=std::from_chars(value.data(),value.data()+value.size(),rgb,16);
    if (ec!=std::errc{} || end!=value.data()+value.size()) return {};
    return rgb;
}
inline std::optional<Hsv> parseHSV(std::string_view value,bool addS,bool addV) {
    Hsv result;
    for (auto out:{&result.h,&result.s,&result.v}) {
        while (!value.empty() && separation(value.front())) value.remove_prefix(1);
        if (value.empty()) return {};
        auto [end,ec]=std::from_chars(value.data(),value.data()+value.size(),*out);
        if (ec!=std::errc{} || !std::isfinite(*out) ||
            (end!=value.data()+value.size() && !separation(*end))) return {};
        value.remove_prefix(static_cast<std::size_t>(end-value.data()));
    }
    if (std::ranges::any_of(value,[](char c){return !separation(c);}) ||
        std::abs(result.h)>360 || std::abs(result.s)>10 || std::abs(result.v)>10) return {};
    result.addS=addS;result.addV=addV;
    return result;
}
inline bool matches(Hsv a,Hsv b) {
    return std::isfinite(a.h) && std::isfinite(b.h) && a.addS==b.addS && a.addV==b.addV &&
        std::abs(std::remainder(a.h-b.h,360.f))<=.012f &&
        std::abs(a.s-b.s)<=.001f && std::abs(a.v-b.v)<=.001f;
}
}
