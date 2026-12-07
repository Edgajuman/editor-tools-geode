#include "../src/FrameSampling.hpp"
#include <cassert>

using picker::props::media::sampleFrames;

int main() {
    assert(sampleFrames({}, 15).empty());
    std::vector<unsigned> delays(31, 40);
    auto sampled=sampleFrames(delays,15);
    assert(sampled.size()==15 && sampled.front().index==0 && sampled.back().index==30);
    assert(sampled.back().endMs==1240);
    for (std::size_t i=1;i<sampled.size();++i) {
        assert(sampled[i-1].index<sampled[i].index);
        assert(sampled[i-1].endMs==sampled[i].index*40);
    }
    auto one=sampleFrames(delays,1);
    assert(one.size()==1 && one[0].index==0 && one[0].endMs==1240);
    std::vector<unsigned> irregular{20,100,40,200};
    auto two=sampleFrames(irregular,2);
    assert(two[0].endMs==160 && two[1].endMs==360);
    assert(sampleFrames(irregular,0).size()==4 && sampleFrames(irregular,45).size()==4);
}
