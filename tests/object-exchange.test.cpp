#include "../src/ObjectExchangeModel.hpp"
#include <cassert>
using namespace picker::studio::exchange;

int main() {
    std::string objects="1,211,2,10,3,20,21,7,57,40.41;1,2903,2,4,3,8,21,7,203,40,204,41;";
    auto encoded=encode(objects,"#7,1_255_2_0_3_30|10,1_2_2_3");
    auto read=decode(encoded);
    assert(read && read->objectCount==2 && read->objects==objects && !read->colors.empty());
    assert(decode(encode(objects,""))->colors.empty());
    assert(decode(encode(objects,"#999,1_255_2_255_3_255")));
    assert(!decode("GDOBJ 2\n4\n1,1;"));
    assert(!decode("GDOBJ 1\n20\n1,1;"));
    assert(!decode(encode("2,4,3,5;","")));
    assert(!decode(encode("1,1,1,2;","")));
    assert(!decode(encode(objects,"https://example.invalid")));
    assert(!decode(encode(objects,"#2000000000,1_0_2_0|7,1_0")));
    assert(!decode(encode(objects,"#7,1_0|7,1_1")));
    std::string tooMany;
    for (unsigned i=0;i<200000;++i) tooMany+="1,1,2,1,3,0;";
    assert(decode(encode(tooMany,""))->objectCount==200000);
}
