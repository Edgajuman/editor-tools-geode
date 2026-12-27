#include "../src/TriggerValuesModel.hpp"
#include <cassert>
#include <limits>

using namespace picker::trigger_values;

int main() {
    Values move{{1,901},{2,15},{3,60},{10,.8f},{28,10},{29,20},{30,4},{51,80},
        {57,9},{62,1},{71,20},{85,1.8f},{143,9},{615,80},{616,std::numeric_limits<float>::infinity()}};
    std::set<int> tags{1,2,3,10,28,29,30,51,57,62,71,85,615,616};
    auto filtered=select(move,tags,{615});
    assert((filtered==Values{{10,.8f},{28,10},{29,20},{30,4},{85,1.8f}}));
    auto clip=Clipboard{901,filtered};
    assert(clip.matches(901) && !clip.matches(1346));
    assert((select(Values{{10,0.f},{35,1.f},{51,99}}, {10,35,51}, {})==Values{{10,0.f},{35,1.f}}));
    assert(!editable(206,{}));
    assert(editable(56,{}));
}
