#include "../src/ArtRaster.hpp"
#include <cassert>

using namespace picker::art;
int main() {
    std::vector<unsigned char> image(8*8*4);
    auto paint=[&](unsigned x,unsigned y,std::array<unsigned char,4> pixel) {
        std::copy(pixel.begin(),pixel.end(),image.begin()+(y*8+x)*4);
    };
    for (unsigned y=1;y<7;++y) for (unsigned x=1;x<3;++x) paint(x,y,{255,0,0,255});
    for (unsigned y=2;y<6;++y) for (unsigned x=5;x<8;++x) paint(x,y,{0,0,128,128});
    auto fine=tile(image,8,8,8,8);
    assert(fine.colors.size()==2 && fine.tiles.size()==2);
    assert(fine.tiles[0].x==1 && fine.tiles[0].y==1 && fine.tiles[0].w==2 && fine.tiles[0].h==6);
    assert((fine.colors[fine.tiles[1].palette]==Color{0,0,255,128}));
    splitLongTiles(fine,2,3);
    assert(fine.tiles.size()==6);
    unsigned covered=0;
    for (auto t:fine.tiles) {assert(t.w<=2 && t.h<=3);covered+=t.w*t.h;}
    assert(covered==24);
    assert(tile(image,9,9,8,8).tiles.empty());
    image.assign(8*8*4,0);
    assert(tile(image,8,8,8,8).tiles.empty());
    for (unsigned y=0;y<8;++y) for (unsigned x=0;x<8;++x)
        paint(x,y,(x+y)%2?std::array<unsigned char,4>{200,0,0,255}:std::array<unsigned char,4>{150,0,0,255});
    assert(tile(image,8,8,8,8).tiles.size()==64);
    assert(tile(image,8,8,4,8).tiles.size()==1);
}
