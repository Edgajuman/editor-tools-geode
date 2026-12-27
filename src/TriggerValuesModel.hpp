#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <vector>

namespace picker::trigger_values {
using Values=std::map<int,float>;
struct Clipboard {
    int type=0;
    Values values;
    bool matches(int objectID) const {return objectID>0 && objectID==type && !values.empty();}
};
inline bool editable(int property,std::set<int> const& references) {
    // Preserve object identity/placement, groups, links, channels, target/center,
    // item and block IDs, and the trigger's activation wiring.
    constexpr std::array protectedFields{1,2,3,4,5,6,11,20,21,22,23,24,25,32,33,50,51,52,57,61,62,
        71,80,87,95,108,128,129,203,204,205,206,243,274,330,343,395,442,446,447,449,466,467,468,469,470};
    return property>0 && !references.contains(property) &&
        std::ranges::find(protectedFields,property)==protectedFields.end();
}
inline Values select(Values const& values,std::set<int> const& controls,std::set<int> const& references) {
    Values result;
    for (auto [tag,value]:values)
        if (controls.contains(tag) && editable(tag,references) && std::isfinite(value)) result.emplace(tag,value);
    return result;
}
}
