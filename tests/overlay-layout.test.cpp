#include "../src/EditorOverlayLayout.hpp"
#include <array>
#include <cassert>
#include <vector>

int main() {
    using namespace picker::overlay_layout;
    // Native Move popup and Hide UI button, reduced to the logical 568x320 view.
    std::vector<Box> boxes{{65,4,440,310},{508,3,32,31},{45,210,40,48}};
    Point screen{568,320};
    for (auto target:std::array<Point,4>{{{518,292},{50,292},{50,269},{50,246}}}) {
        auto at=nearest(target,20,20,screen,boxes);
        assert(at && available(*at,20,20,screen,boxes));
        boxes.push_back(bounds(*at,22,22));
    }
    std::vector<Box> crowded{{65,4,440,310},{508,3,32,31},{45,210,40,48},{15,254,30,45}};
    auto clipboard=clipboardStrip({50,292},screen,20,3,3,crowded);
    assert(clipboard && !clipboard->horizontal);
    assert(clipboard->items[0].x==clipboard->items[1].x && clipboard->items[1].x==clipboard->items[2].x);
    assert(clipboard->items[0].y>clipboard->items[1].y && clipboard->items[1].y>clipboard->items[2].y);
    for (auto point:clipboard->items) assert(available(point,20*clipboard->scale,20*clipboard->scale,screen,crowded));
    auto narrow=clipboardStrip({20,25},{100,48},20,3,3,{});
    assert(narrow && narrow->horizontal && narrow->items[0].x<narrow->items[2].x);
    std::array pause{Box{487,90,75,225},Box{190,70,185,195},Box{90,12,390,38},Box{16,95,43,132}};
    auto credit=nearest({527,74},88,24,screen,pause);
    assert(credit && available(*credit,88,24,screen,pause));
    auto aligned=underSidebar(524.5f,90.f,75.f,24.f,screen,pause);
    assert(aligned && aligned->x==524.5f && aligned->y==75.f);
    std::array shortPause{Box{487,27,75,286},Box{25,0,50,70}};
    auto compact=underSidebar(524.5f,27.f,61.f,18.f,screen,shortPause);
    assert(compact && compact->x==524.5f);
    std::array blocked{Box{0,0,400,300}};
    assert(!nearest({10,10},88,24,{400,300},blocked));
}
