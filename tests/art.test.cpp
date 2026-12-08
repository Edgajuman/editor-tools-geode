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
    // Preserve near-identical RGBA colors rather than merging them into a
    // coarse bucket when both fit within the available palette.
    paint(0,0,{200,104,100,255});
    paint(1,0,{201,105,101,255});
    auto sameBucket=tile(image,8,8,8,8);
    assert(sameBucket.colors.size()==4 && sameBucket.cells[0]!=sameBucket.cells[1]);
    // No output is truncated near the old 1,400-object ceiling.
    std::vector<unsigned char> checker(64*64*4,255);
    for(unsigned y=0;y<64;++y) for(unsigned x=0;x<64;++x)
        checker[(y*64+x)*4]=static_cast<unsigned char>((x+y)%2?40:210);
    auto large=tile(checker,64,64,64,12);
    assert(large.pieces()==4096);
    splitLongTiles(large,2,2);
    assert(large.pieces()==4096);
    auto rendered=rasterPreview(large,{},1.);
    assert(rendered.w==64 && rendered.h==64 && rendered.rgba==checker);
    std::stop_source cancellation;
    cancellation.request_stop();
    assert(tile(checker,64,64,64,12,cancellation.get_token()).pieces()==0);
    Plan varied;varied.width=maskSize;varied.height=maskSize;
    varied.colors={{15,120,220,255},{220,60,30,255}};
    varied.cells.assign(maskSize*maskSize,-1);
    Mask disk{3621,24,24,{}};
    for (unsigned y=0;y<maskSize;++y) for (unsigned x=0;x<maskSize;++x)
        if (std::hypot(x+.5-maskSize*.5,y+.5-maskSize*.5)<maskSize*.5) {
            disk.rows[y]|=1u<<x;varied.cells[y*maskSize+x]=0;
        }
    varied.cells[0]=1;
    rectangles(varied);
    assert(varied.tiles.size()>4);
    fitMasks(varied,std::span(&disk,1),.025);
    assert(varied.shapes.size()==1 && varied.shapes[0].key==disk.key);
    assert(varied.tiles.size()==1 && varied.tiles[0].palette==1 && varied.pieces()==2);
    assert(rasterPreview(varied,std::span(&disk,1),1.).rgba[3]==255);
}
