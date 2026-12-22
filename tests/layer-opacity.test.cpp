#include "../src/LayerOpacityModel.hpp"
#include <cassert>

int main() {
    picker::studio::LayerOpacityModel opacity;
    assert(opacity.get(0) == 1.f);
    assert(opacity.get(99) == 1.f);
    assert(opacity.get(100) == 1.f);
    assert(opacity.get(1000000) == 1.f);
    assert(opacity.get(-1) == 1.f);
    opacity.set(100, .42f);
    opacity.set(2147483647, .18f);
    opacity.set(3, -2.f);
    opacity.set(4, 2.f);
    opacity.set(-1, .1f);
    assert(opacity.get(100) > .419f && opacity.get(100) < .421f);
    assert(opacity.get(2147483647) > .179f && opacity.get(2147483647) < .181f);
    assert(opacity.get(3) == 0.f && opacity.get(4) == 1.f);
    assert(opacity.dimmed());
}
