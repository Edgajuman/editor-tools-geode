#include "../src/ReleaseNoticeModel.hpp"
#include <cassert>

int main() {
    using namespace picker::release_notice;
    assert(version("v4.1.2")==Version({4,1,2}));
    assert(newer("v4.10.0","v4.9.99"));
    assert(!newer("v4.1.1","v4.1.1"));
    assert(!newer("v4.1.0","v4.1.1"));
    assert(shouldPop("v4.2.0","v4.1.2","v4.1.9",true));
    assert(!shouldPop("v4.2.0","v4.1.2","v4.2.0",true));
    assert(!shouldPop("v4.1.9","v4.1.2","v4.2.0",true));
    assert(!shouldPop("v4.2.0","v4.1.2","",false));
    assert(!version("v4.1.2-beta.1"));
    assert(!version("v4.01.2"));
    assert(!version("v4.5.6/../"));
    assert(!version("v4294967296.1.2"));
    assert(!version("v4..2"));
    assert(url("https://example.com/").empty());
    assert(url("v4.1.2")=="https://github.com/Edgajuman/editor-tools-geode/releases/tag/v4.1.2");
}
