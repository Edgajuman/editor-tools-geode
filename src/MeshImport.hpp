#pragma once
#include "PrismSilhouette.hpp"
#include <charconv>
#include <limits>
#include <optional>
#include <sstream>
#include <string_view>

namespace picker::studio::meshimport {
using namespace trigger3d;
struct Model { Extrusion mesh; double width=30,height=30; };
struct Triangle { std::array<unsigned,3> ids; unsigned color=noSourceColor; };
inline std::optional<Model> normalize(std::vector<Vertex> const& points,std::vector<Triangle> const& faces,std::string& error) {
    if (faces.empty()) {
        error="El archivo no contiene caras válidas.";return {};
    }
    Model model;
    std::vector<int> indices(points.size(),-1);
    for (auto const& face:faces) {
        auto ids=face.ids;
        if (std::ranges::any_of(ids,[&](unsigned i){return i>=points.size();})) {error="Una cara apunta a un vértice que no existe.";return {};}
        auto a=points[ids[0]],b=points[ids[1]],c=points[ids[2]];
        auto ux=b.x-a.x,uy=b.y-a.y,uz=b.z-a.z,vx=c.x-a.x,vy=c.y-a.y,vz=c.z-a.z;
        if (std::hypot(uy*vz-uz*vy,uz*vx-ux*vz,ux*vy-uy*vx)<=1.e-20) continue;
        for (auto& i:ids) {
            if (indices[i]<0) {
                if (model.mesh.vertices.size()>=std::size_t(std::numeric_limits<int>::max())) {error="La malla excede el rango de índices.";return {};}
                indices[i]=int(model.mesh.vertices.size());
                model.mesh.vertices.push_back(points[i]);
            }
            i=unsigned(indices[i]);
        }
        model.mesh.faces.push_back({{ids[0],ids[1],ids[2],ids[2]},0,face.color});
    }
    if (model.mesh.faces.empty()) {error="Todas las caras de la malla están degeneradas.";return {};}
    auto lo=model.mesh.vertices.front(),hi=lo;
    for (auto v:model.mesh.vertices) {
        if (!std::isfinite(v.x+v.y+v.z) || std::max({std::abs(v.x),std::abs(v.y),std::abs(v.z)})>1.e12) {
            error="La malla contiene coordenadas no válidas.";return {};
        }
        lo={std::min(lo.x,v.x),std::min(lo.y,v.y),std::min(lo.z,v.z)};
        hi={std::max(hi.x,v.x),std::max(hi.y,v.y),std::max(hi.z,v.z)};
    }
    auto extent=std::max({hi.x-lo.x,hi.y-lo.y,hi.z-lo.z});
    if (extent<=1.e-10) {error="La malla no tiene un tamaño utilizable.";return {};}
    model.width=std::max(1.,150.*(hi.x-lo.x)/extent);
    model.height=std::max(1.,150.*(hi.y-lo.y)/extent);
    for (auto& v:model.mesh.vertices) v={(v.x-(lo.x+hi.x)*.5)*150./extent,
        (v.y-(lo.y+hi.y)*.5)*150./extent,(v.z-(lo.z+hi.z)*.5)/extent};
    return model;
}

// Ear clipping, on the dominant plane, preserves concave Wavefront faces and winding.
inline bool polygon(std::vector<Vertex> const& pts,std::vector<unsigned> poly,std::vector<Triangle>& out,unsigned color) {
    poly.erase(std::unique(poly.begin(),poly.end()),poly.end());
    if (poly.size()>3 && poly.front()==poly.back()) poly.pop_back();
    if (poly.size()<3) return false;
    Vertex n{};
    for (std::size_t i=0;i<poly.size();++i) {
        auto a=pts[poly[i]],b=pts[poly[(i+1)%poly.size()]];
        n.x+=(a.y-b.y)*(a.z+b.z);n.y+=(a.z-b.z)*(a.x+b.x);n.z+=(a.x-b.x)*(a.y+b.y);
    }
    auto project=[&](unsigned i) {
        auto v=pts[i];
        if (std::abs(n.x)>=std::max(std::abs(n.y),std::abs(n.z))) return std::pair{v.y,v.z};
        if (std::abs(n.y)>=std::abs(n.z)) return std::pair{v.z,v.x};
        return std::pair{v.x,v.y};
    };
    double sign=(std::abs(n.x)>=std::max(std::abs(n.y),std::abs(n.z))?n.x:std::abs(n.y)>=std::abs(n.z)?n.y:n.z)<0?-1.:1.;
    auto cross=[&](unsigned a,unsigned b,unsigned c) {
        auto [x,y]=project(a);auto [u,v]=project(b);auto [p,q]=project(c);
        return sign*((u-x)*(q-y)-(v-y)*(p-x));
    };
    // Fast path for planar convex faces with arbitrarily many vertices.
    bool convex=true;
    for (std::size_t i=0;i<poly.size();++i) if (cross(poly[i],poly[(i+1)%poly.size()],poly[(i+2)%poly.size()])<0) {convex=false;break;}
    if (convex) {
        for (std::size_t i=1;i+1<poly.size();++i) out.push_back({{poly[0],poly[i],poly[i+1]},color});
        return true;
    }
    while (poly.size()>3) {
        bool found=false;
        for (std::size_t i=0;i<poly.size();++i) {
            auto a=poly[(i+poly.size()-1)%poly.size()],b=poly[i],c=poly[(i+1)%poly.size()];
            if (cross(a,b,c)<=0) continue;
            if (std::ranges::any_of(poly,[&](unsigned p){return p!=a && p!=b && p!=c &&
                    cross(a,b,p)>=0 && cross(b,c,p)>=0 && cross(c,a,p)>=0;})) continue;
            out.push_back({{a,b,c},color});poly.erase(poly.begin()+i);found=true;break;
        }
        if (!found) return false;
    }
    out.push_back({{poly[0],poly[1],poly[2]},color});return true;
}
inline std::optional<Model> obj(std::string_view data,std::map<std::string,unsigned> const& colors,std::string& error) {
    std::vector<Vertex> points;
    std::vector<Triangle> faces;
    unsigned color=noSourceColor;
    while (!data.empty()) {
        auto end=data.find('\n');std::istringstream line{std::string(data.substr(0,end))};
        line.imbue(std::locale::classic());data.remove_prefix(end==data.npos?data.size():end+1);
        std::string key; line>>key;
        if (key=="v") {
            Vertex v{};if (!(line>>v.x>>v.y>>v.z) || !std::isfinite(v.x+v.y+v.z) ||
                     std::max({std::abs(v.x),std::abs(v.y),std::abs(v.z)})>1.e12 || points.size()>=std::size_t(std::numeric_limits<int>::max())) {
                error="Vértices OBJ no válidos.";return {};
            }
            points.push_back(v);
        } else if (key=="usemtl") {
            std::string name;std::getline(line>>std::ws,name);if (name.ends_with('\r')) name.pop_back();
            auto it=colors.find(name);color=it==colors.end()?noSourceColor:it->second;
        } else if (key=="f") {
            std::vector<unsigned> ids;
            std::string token;
            while (line>>token && !token.starts_with('#')) {
                auto part=std::string_view(token).substr(0,token.find('/'));
                std::int64_t index=0;auto [end,ec]=std::from_chars(part.data(),part.data()+part.size(),index);
                auto i=index>0?index-1:static_cast<std::int64_t>(points.size())+index;
                if (ec!=std::errc{} || end!=part.data()+part.size() || !index || i<0 || std::size_t(i)>=points.size()) {
                    error="El OBJ contiene una cara con índices inválidos.";return {};
                }
                ids.push_back(unsigned(i));
            }
            if (!polygon(points,std::move(ids),faces,color)) {
                error="No se pudo triangular una cara del OBJ (contorno degenerado o cruzado).";return {};
            }
        }
    }
    return normalize(points,faces,error);
}
}
