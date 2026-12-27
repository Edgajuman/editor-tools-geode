#pragma once
#include "PrismSilhouette.hpp"
#include <set>
#include <unordered_map>

namespace picker::studio::meshimport {
using namespace trigger3d;

inline Extrusion cluster(Extrusion const& shape,unsigned resolution) {
    struct Cell {Vertex sum{};std::size_t count=0;};
    std::unordered_map<std::uint64_t,unsigned> cells;
    std::vector<Cell> sums;
    std::vector<unsigned> ids;ids.reserve(shape.vertices.size());
    for (auto const& p:shape.vertices) {
        auto lane=[&](double v){return unsigned(std::clamp(std::floor((v+.5)*resolution),0.,double(resolution-1)));};
        auto key=(std::uint64_t(lane(p.x/150.))<<32)|(std::uint64_t(lane(p.y/150.))<<16)|lane(p.z);
        auto [it,fresh]=cells.try_emplace(key,unsigned(sums.size()));
        if (fresh) sums.emplace_back();
        auto& cell=sums[it->second];
        cell.sum.x+=p.x;cell.sum.y+=p.y;cell.sum.z+=p.z;++cell.count;
        ids.push_back(it->second);
    }
    Extrusion result;
    result.vertices.reserve(sums.size());
    for (auto const& c:sums) result.vertices.push_back({c.sum.x/c.count,c.sum.y/c.count,c.sum.z/c.count});
    std::set<std::pair<std::array<unsigned,4>,unsigned>> seen;
    for (auto face:shape.faces) {
        if (std::ranges::any_of(face.ids,[&](unsigned i){return i>=ids.size();})) continue;
        for (auto& id:face.ids) id=ids[id];
        std::array<unsigned,4> polygon{};unsigned n=0;
        for (auto id:{face.ids[0],face.ids[1],face.ids[3],face.ids[2]})
            if (std::find(polygon.begin(),polygon.begin()+n,id)==polygon.begin()+n) polygon[n++]=id;
        if (n<3) continue;
        auto a=result.vertices[polygon[0]],b=result.vertices[polygon[1]],c=result.vertices[polygon[2]];
        auto u=Vertex{b.x-a.x,b.y-a.y,b.z-a.z},v=Vertex{c.x-a.x,c.y-a.y,c.z-a.z};
        if (std::hypot(u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x)<1.e-12) continue;
        face.ids={polygon[0],polygon[1],n==4?polygon[3]:polygon[2],polygon[2]};
        auto key=face.ids;
        // Deduplicate identical triangles without deleting their reverse winding.
        if (n==3 && key[1]<key[0] && key[1]<key[2]) key={key[1],key[2],key[0],key[0]};
        else if (n==3 && key[2]<key[0] && key[2]<key[1]) key={key[2],key[0],key[1],key[1]};
        if (seen.emplace(key,face.sourceColor).second) result.faces.push_back(face);
    }
    // Remove unreferenced cells so the bake does not allocate phantom anchors.
    std::vector<int> used(result.vertices.size(),-1);
    std::vector<Vertex> compact;
    for (auto& face:result.faces) for (auto& id:face.ids) {
        if (used[id]<0) {used[id]=int(compact.size());compact.push_back(result.vertices[id]);}
        id=unsigned(used[id]);
    }
    result.vertices=std::move(compact);
    return result;
}

inline Extrusion simplify(Extrusion const& shape,std::size_t faces,std::size_t vertices) {
    if (shape.faces.size()<=faces && shape.vertices.size()<=vertices) return shape;
    Extrusion best;
    unsigned lo=2,hi=256;
    while (lo<=hi) {
        auto mid=(lo+hi)/2;
        auto attempt=cluster(shape,mid);
        if (attempt.faces.size()>faces || attempt.vertices.size()>vertices) {hi=mid-1;continue;}
        if (attempt.faces.size()>best.faces.size()) best=std::move(attempt);
        lo=mid+1;
    }
    return best;
}
}
