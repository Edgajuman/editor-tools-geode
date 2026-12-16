#pragma once
#include <algorithm>
#include <array>
#include <span>

namespace picker::selection_links {
struct Record {
    std::span<int const> groups{};
    std::array<int,2> colors{};
    int target=0,reference=0,channel=0;
    bool trigger=false,dispatches=false,spawned=false;
};
enum class Kind { Target, Source, Reference };
struct Match {int id=0;bool channel=false;explicit operator bool() const{return id>0;}};
inline bool hasGroup(Record const& r,int id) {
    return id>0 && std::ranges::find(r.groups,id)!=r.groups.end();
}
inline bool hasColor(Record const& r,int id) {
    return id>0 && std::ranges::find(r.colors,id)!=r.colors.end();
}
inline Match destination(Record const& from,Record const& to) {
    if (!from.trigger) return {};
    if (from.dispatches) return to.trigger && to.spawned && hasGroup(to,from.target)?Match{from.target,false}:Match{};
    if (hasGroup(to,from.target)) return {from.target,false};
    if (!to.trigger && hasColor(to,from.channel)) return {from.channel,true};
    return {};
}
inline Match relation(Record const& root,Record const& other,Kind kind) {
    if (kind==Kind::Target) return destination(root,other);
    if (kind==Kind::Source) return destination(other,root);
    if (root.trigger && hasGroup(other,root.reference)) return {root.reference,false};
    if (other.trigger && hasGroup(root,other.reference)) return {other.reference,false};
    return {};
}
}
