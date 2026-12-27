#pragma once
#include <bitset>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace picker::studio::exchange {
inline constexpr std::string_view magic="GDOBJ 1\n";
inline std::optional<unsigned> number(std::string_view raw) {
    unsigned n=0;auto [stop,ec]=std::from_chars(raw.data(),raw.data()+raw.size(),n);
    if (ec!=std::errc{} || stop!=raw.data()+raw.size()) return {};
    return n;
}
inline std::size_t count(std::string_view native) {
    if (native.empty()) return 0;
    std::size_t n=0;
    for (auto c:native) if (static_cast<unsigned char>(c)<32 || c==127) return 0;
    while (!native.empty()) {
        auto semi=native.find(';');
        auto row=native.substr(0,semi);
        native.remove_prefix(semi==native.npos?native.size():semi+1);
        if (row.empty()) return 0;
        bool id=false;
        for (unsigned fields=0;!row.empty();++fields) {
            auto comma=row.find(',');
            if (comma==row.npos || fields>=512) return 0;
            auto key=number(row.substr(0,comma));
            if (!key || !*key || *key>4096) return 0;
            row.remove_prefix(comma+1);
            auto end=row.find(',');
            auto val=row.substr(0,end);
            if (*key==1) {
                auto object=number(val);
                if (id || !object || !*object || *object>65535) return 0;
                id=true;
            }
            row.remove_prefix(end==row.npos?row.size():end+1);
        }
        if (!id) return 0;
        ++n;
    }
    return n;
}
inline bool palette(std::string_view extra) {
    if (extra.empty()) return true;
    // GD 2.2091: #channel,ColorAction|channel,ColorAction
    if (extra.front()!='#') return false;
    extra.remove_prefix(1);
    std::bitset<1000> handled;
    while (!extra.empty()) {
        auto end=extra.find('|');auto def=extra.substr(0,end);
        if (end!=extra.npos && end+1==extra.size()) return false;
        extra.remove_prefix(end==extra.npos?extra.size():end+1);
        auto comma=def.find(',');
        if (comma==def.npos) return false;
        auto id=number(def.substr(0,comma));
        if (!id || !*id || *id>=handled.size() || handled.test(*id)) return false;
        handled.set(*id);
        def.remove_prefix(comma+1);
        if (def.empty() || def.size()>1024) return false;
        for (char c:def) if (std::string_view("0123456789._-+eEavAV").find(c)==std::string_view::npos) return false;
    }
    return handled.any();
}
struct Package { std::string_view objects,colors; std::size_t objectCount; };
inline std::optional<Package> decode(std::string_view raw) {
    if (!raw.starts_with(magic)) return {};
    raw.remove_prefix(magic.size());
    auto end=raw.find('\n');
    if (end==raw.npos || !end || end>20) return {};
    std::size_t len=0;auto [last,error]=std::from_chars(raw.data(),raw.data()+end,len);
    if (error!=std::errc{} || last!=raw.data()+end || !len) return {};
    raw.remove_prefix(end+1);
    if (len>raw.size()) return {};
    auto native=raw.substr(0,len),colors=raw.substr(len);
    auto n=count(native);
    if (!n || !palette(colors)) return {};
    return Package{native,colors,n};
}
inline std::string encode(std::string_view objects,std::string_view colors) {
    auto out=std::string(magic)+std::to_string(objects.size())+'\n';out+=objects;out+=colors;return out;
}
inline std::uint64_t identity(std::string_view objects) {
    std::uint64_t x=14695981039346656037ull;
    for (unsigned char b:objects) {x^=b;x*=1099511628211ull;}
    return x;
}
}
