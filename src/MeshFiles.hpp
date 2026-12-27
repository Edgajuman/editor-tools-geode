#pragma once
#include "MeshImport.hpp"
#include <bit>
#include <filesystem>
#include <fstream>
#include <set>

namespace picker::studio::meshimport {
inline std::optional<std::string> read(std::filesystem::path const& path,std::size_t limit=std::string{}.max_size()) {
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    auto size=file.tellg();
    if (!file || size<=0 || std::uintmax_t(std::streamoff(size))>limit) return {};
    std::string bytes(static_cast<std::size_t>(size),'\0');file.seekg(0);
    if (!file.read(bytes.data(),std::streamsize(bytes.size()))) return {};
    return bytes;
}
inline unsigned little(std::string_view s,std::size_t at,unsigned width=4) {
    unsigned result=0;for (unsigned i=0;i<width;++i) result|=unsigned(static_cast<unsigned char>(s[at+i]))<<(8*i);
    return result;
}
inline unsigned rgb(double r,double g,double b,bool linear=false) {
    auto byte=[&](double v) {
        v=std::isfinite(v)?std::clamp(v,0.,1.):1.;
        if (linear) v=v<=.0031308?12.92*v:1.055*std::pow(v,1./2.4)-.055;
        return unsigned(std::lround(v*255.));
    };
    return (byte(r)<<16)|(byte(g)<<8)|byte(b);
}
inline std::map<std::string,unsigned> readMaterials(std::filesystem::path const& path,std::string_view objText) {
    std::map<std::string,unsigned> colors;
    // Only load a regular sibling file, never absolute paths, links or remote resources.
    std::filesystem::path file=path.stem();file+=".mtl";
    for (unsigned i=0;i<2000 && !objText.empty();++i) {
        auto end=objText.find('\n');auto s=objText.substr(0,end);objText.remove_prefix(end==objText.npos?objText.size():end+1);
        if (s.starts_with("mtllib ")) {
            s.remove_prefix(7);
            if (!s.empty() && s.back()=='\r') s.remove_suffix(1);
            if (s.find_first_of("/\\:")!=s.npos || s.empty()) return colors;
            file=std::filesystem::path(std::u8string_view(reinterpret_cast<char8_t const*>(s.data()),s.size()));break;
        }
    }
    auto material=path.parent_path()/file;
    std::error_code ec;
    if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(material,ec))) return colors;
    auto data=read(material,128*1024);
    if (!data) return colors;
    std::istringstream input(*data);
    std::string line,name;
    while (std::getline(input,line)) {
        std::istringstream row(line);row.imbue(std::locale::classic());std::string tag;row>>tag;
        if (tag=="newmtl") {std::getline(row>>std::ws,name);if (name.ends_with('\r')) name.pop_back();}
        if (tag=="Kd" && !name.empty()) {
            double r,g,b;if (row>>r>>g>>b) colors[name]=rgb(r,g,b);
        }
    }
    return colors;
}
inline std::optional<Model> stl(std::string_view data,std::string& error) {
    std::vector<Vertex> points;std::vector<Triangle> faces;
    std::map<std::tuple<double,double,double>,unsigned> unique;
    auto insert=[&](Vertex v)->std::optional<unsigned> {
        if (!std::isfinite(v.x+v.y+v.z)) return {};
        auto [it,added]=unique.try_emplace({v.x,v.y,v.z},unsigned(points.size()));
        if (added) points.push_back(v);
        return it->second;
    };
    auto count=data.size()>=84?little(data,80):0;
    if (count && std::uint64_t(84)+std::uint64_t(count)*50==data.size()) {
        faces.reserve(count);
        for (unsigned i=0;i<count;++i) {
            Triangle triangle{};
            for (unsigned j=0;j<3;++j) {
                auto offset=96+i*50+j*12;
                auto f=[&](unsigned d){return double(std::bit_cast<float>(little(data,offset+d)));};
                auto id=insert({f(0),f(8),-f(4)});
                if (!id) {error="Vértice STL inválido.";return {};}
                triangle.ids[j]=*id;
            }
            faces.push_back(triangle);
        }
    } else {
        std::istringstream input{std::string(data)};input.imbue(std::locale::classic());std::string token;
        unsigned n=0;Triangle triangle{};
        while (input>>token) if (token=="vertex") {
            double x,y,z;
            if (!(input>>x>>y>>z)) {error="Vértice STL inválido.";return {};}
            auto id=insert({x,z,-y});
            if (!id) {error="Vértice STL inválido.";return {};}
            triangle.ids[n++]=*id;
            if (n==3) {faces.push_back(triangle);n=0;}
        }
        if (n) {error="Cara incompleta en el STL.";return {};}
    }
    return normalize(points,faces,error);
}
using Matrix=std::array<double,16>;
inline constexpr Matrix unit{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
inline Matrix multiply(Matrix const& a,Matrix const& b) {
    Matrix out{};
    for (int c=0;c<4;++c) for (int r=0;r<4;++r) for (int i=0;i<4;++i) out[c*4+r]+=a[i*4+r]*b[c*4+i];
    return out;
}
inline matjson::Value field(matjson::Value const& value,char const* key) {
    auto child=value.get(key);
    return child?child.unwrap():matjson::Value{};
}
inline std::vector<matjson::Value> list(matjson::Value const& value,char const* key) {
    auto child=value.get(key);
    if (!child) return {};
    auto array=child.unwrap().asArray();
    return array?array.unwrap():std::vector<matjson::Value>{};
}
inline Matrix localMatrix(matjson::Value const& node) {
    auto m=list(node,"matrix");
    if (m.size()==16) {Matrix out;for (unsigned i=0;i<16;++i) out[i]=m[i].asDouble().unwrapOr(unit[i]);return out;}
    auto t=list(node,"translation"),r=list(node,"rotation"),s=list(node,"scale");
    auto component=[](auto const& a,unsigned i,double def){return i<a.size()?a[i].asDouble().unwrapOr(def):def;};
    double x=component(r,0,0),y=component(r,1,0),z=component(r,2,0),w=component(r,3,1);
    Matrix out{1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w),0,
        2*(x*y-z*w),1-2*(x*x+z*z),2*(y*z+x*w),0,
        2*(x*z+y*w),2*(y*z-x*w),1-2*(x*x+y*y),0,
        component(t,0,0),component(t,1,0),component(t,2,0),1};
    for (unsigned i=0;i<3;++i) for (unsigned j=0;j<3;++j) out[4*i+j]*=component(s,i,1);
    return out;
}
inline std::optional<Model> glb(std::string_view data,std::string& error) {
    auto fail=[&](char const* what)->std::optional<Model>{error=what;return {};};
    if (data.size()<20 || little(data,4)!=2 || little(data,8)!=data.size()) return fail("Cabecera GLB 2.0 inválida.");
    std::string_view json,bin;
    for (std::size_t i=12;i+8<=data.size();) {
        auto bytes=little(data,i),type=little(data,i+4);i+=8;
        if (bytes>data.size()-i) return fail("Bloque GLB truncado.");
        if (type==0x4e4f534a) json=data.substr(i,bytes);
        if (type==0x004e4942) bin=data.substr(i,bytes);
        i+=bytes;
    }
    if (bin.empty()) return fail("Usa un GLB con todos los datos incorporados.");
    auto parsed=matjson::parse(json);
    if (!parsed) return fail("JSON GLB inválido.");
    auto root=parsed.unwrap();
    auto meshes=list(root,"meshes"),nodes=list(root,"nodes"),views=list(root,"bufferViews"),
        accessors=list(root,"accessors"),materials=list(root,"materials"),scenes=list(root,"scenes");
    auto index=[](matjson::Value const& a,char const* k,int fallback=-1){return a.get<int>(k).unwrapOr(fallback);};
    struct Stream {unsigned offset,stride,count,bytes;};
    auto stream=[&](int id,bool position)->std::optional<Stream>{
        if (id<0 || std::size_t(id)>=accessors.size()) return {};
        auto const& a=accessors[id];auto iv=index(a,"bufferView"),count=index(a,"count");
        auto component=index(a,"componentType"),offset=index(a,"byteOffset",0);
        auto type=a.get<std::string>("type").unwrapOrDefault();
        if (iv<0 || std::size_t(iv)>=views.size() || count<=0 || offset<0 || a.get("sparse").isOk()) return {};
        unsigned bytes=position?(component==5126 && type=="VEC3"?12:0):
            (type=="SCALAR"?(component==5121?1:component==5123?2:component==5125?4:0):0);
        auto const& v=views[iv];
        auto start=index(v,"byteOffset",0),length=index(v,"byteLength"),stride=index(v,"byteStride",int(bytes));
        if (!bytes || stride<int(bytes) || stride>252 || start<0 || length<=0 || index(v,"buffer")!=0 ||
            std::uint64_t(offset)+std::uint64_t(count-1)*stride+bytes>std::uint64_t(length) ||
            std::uint64_t(start)+length>bin.size()) return {};
        return Stream{unsigned(start+offset),unsigned(stride),unsigned(count),bytes};
    };
    std::vector<Vertex> points;std::vector<Triangle> faces;
    bool valid=true;
    auto append=[&](int mesh,Matrix const& world) {
        if (mesh<0 || std::size_t(mesh)>=meshes.size()) return false;
        for (auto const& p:list(meshes[mesh],"primitives")) {
            auto mode=index(p,"mode",4);if (mode<4 || mode>6) return false;
            auto pos=stream(index(field(p,"attributes"),"POSITION"),true);
            auto ii=index(p,"indices");
            auto indices=stream(ii,false);
            if (!pos || (ii>=0 && !indices)) return false;
            auto count=indices?indices->count:pos->count;
            if (count<3 || (mode==4 && count%3) || points.size()+pos->count>std::size_t(std::numeric_limits<int>::max())) return false;
            unsigned color=0xffffff;
            auto mat=index(p,"material");
            if (mat>=0 && std::size_t(mat)<materials.size()) {
                auto values=list(field(materials[mat],"pbrMetallicRoughness"),"baseColorFactor");
                if (values.size()>=3) color=rgb(values[0].asDouble().unwrapOr(1),values[1].asDouble().unwrapOr(1),
                    values[2].asDouble().unwrapOr(1),true);
            }
            auto origin=unsigned(points.size());
            for (unsigned i=0;i<pos->count;++i) {
                auto offset=pos->offset+i*pos->stride;
                auto f=[&](unsigned k){return double(std::bit_cast<float>(little(bin,offset+4*k)));};
                auto x=f(0),y=f(1),z=f(2);
                points.push_back({world[0]*x+world[4]*y+world[8]*z+world[12],
                    world[1]*x+world[5]*y+world[9]*z+world[13],world[2]*x+world[6]*y+world[10]*z+world[14]});
            }
            auto determinant=world[0]*(world[5]*world[10]-world[9]*world[6])-
                world[4]*(world[1]*world[10]-world[9]*world[2])+world[8]*(world[1]*world[6]-world[5]*world[2]);
            for (unsigned i=0;i+2<count;i+=mode==4?3:1) {
                Triangle tri{{},color};
                for (unsigned j=0;j<3;++j) {
                    auto iid=mode==6 && j==0?0u:i+j;
                    auto n=indices?little(bin,indices->offset+iid*indices->stride,indices->bytes):iid;
                    if (n>=pos->count) return false;
                    tri.ids[j]=origin+n;
                }
                if ((determinant<0)!=(mode==5 && i%2)) std::swap(tri.ids[1],tri.ids[2]);
                faces.push_back(tri);
            }
        }
        return true;
    };
    std::set<int> path;
    auto visit=[&](auto&& self,int i,Matrix const& parent,unsigned depth)->void {
        if (!valid) return;
        if (i<0 || std::size_t(i)>=nodes.size() || depth>32 || !path.insert(i).second) {valid=false;return;}
        auto const& n=nodes[i];auto world=multiply(parent,localMatrix(n));auto mesh=index(n,"mesh");
        if (n.get("skin").isOk() || (mesh>=0 && !append(mesh,world))) valid=false;
        for (auto const& k:list(n,"children")) self(self,k.as<int>().unwrapOr(-1),world,depth+1);
        path.erase(i);
    };
    auto scene=index(root,"scene",0);
    if (scene>=0 && std::size_t(scene)<scenes.size()) {
        for (auto const& n:list(scenes[scene],"nodes")) visit(visit,n.as<int>().unwrapOr(-1),unit,0);
    } else if (nodes.empty()) {for (unsigned i=0;i<meshes.size() && valid;++i) valid=append(int(i),unit);}
    else valid=false;
    if (!valid) return fail("GLB incompatible. Usa una malla estática, sin Draco, skinning ni accesores dispersos.");
    return normalize(points,faces,error);
}
inline std::optional<Model> load(std::filesystem::path const& path,std::string& error) {
    auto data=read(path);
    if (!data) {error="No se pudo leer el archivo 3D. Comprueba el formato y la memoria disponible.";return {};}
    auto ext=path.extension().string();for (auto& c:ext) c=char(std::tolower(static_cast<unsigned char>(c)));
    if (data->starts_with("glTF")) return glb(*data,error);
    auto binaryStl=data->size()>=84 && std::uint64_t(84)+50ull*little(*data,80)==data->size();
    if (ext==".stl" || (ext==".3d" && (binaryStl || data->starts_with("solid ")))) return stl(*data,error);
    if (ext==".obj" || ext==".3d") {
        if (ext==".3d" && data->find('\0')!=data->npos) {error="Formato .3d no reconocido. Exporta a OBJ, GLB o STL.";return {};}
        auto model=obj(*data,readMaterials(path,*data),error);
        if (!model && ext==".3d" && error=="El archivo no contiene caras válidas.") error="Formato .3d no reconocido. Exporta a OBJ, GLB o STL.";
        return model;
    }
    error="Formato no reconocido. Exporta a OBJ, GLB o STL.";return {};
}
}
