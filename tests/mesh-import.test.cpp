#include "../src/MeshImport.hpp"
#include "../src/MeshSimplify.hpp"
#include <cassert>
using namespace picker::studio::meshimport;

int main() {
    std::string error;
    auto mesh=obj("v 0 0 0\nv 2 0 0\nv 2 2 0\nv 1 1 0\nv 0 2 0\nusemtl paint\nf -5 -4 -3 -2 -1\n",
        {{"paint",0xff8040}},error);
    assert(mesh && mesh->mesh.vertices.size()==5 && mesh->mesh.faces.size()==3);
    assert(mesh->width==150 && mesh->height==150);
    double area=0;
    for (auto const& face:mesh->mesh.faces) {
        auto const& f=face.ids;
        assert(f[2]==f[3] && face.sourceColor==0xff8040);
        auto a=mesh->mesh.vertices[f[0]],b=mesh->mesh.vertices[f[1]],c=mesh->mesh.vertices[f[2]];
        area+=((b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x))*.5;
    }
    assert(std::abs(area-16875.)<1.e-8);
    assert(!obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 75\n",{},error));
    assert(!obj("v 0 0 0\nv 1 0 0\nv 2 0 0\nf 1 2 3\n",{},error));
    std::string grid;
    constexpr unsigned n=27;
    for (unsigned y=0;y<n;++y) for (unsigned x=0;x<n;++x)
        grid+="v "+std::to_string(x)+" "+std::to_string(y)+" 0\n";
    for (unsigned y=0;y+1<n;++y) for (unsigned x=0;x+1<n;++x) {
        auto a=y*n+x+1;
        grid+="f "+std::to_string(a)+" "+std::to_string(a+1)+" "+std::to_string(a+n+1)+" "+std::to_string(a+n)+"\n";
    }
    auto imported=obj(grid,{},error);
    assert(imported && imported->mesh.faces.size()==2*(n-1)*(n-1) && imported->mesh.vertices.size()==n*n);
    auto light=simplify(imported->mesh,160,220);
    assert(!light.faces.empty() && light.faces.size()<=160 && light.vertices.size()<=220);
}
