#include "../src/SelectionLinks.hpp"
#include <cassert>

int main() {
    using namespace picker::selection_links;
    std::array memberGroups{13,42};
    Record shape{memberGroups,{7,8}};
    Record move{{},{},42,13,0,true,false,false};
    assert(relation(move,shape,Kind::Target).id==42);
    assert(relation(shape,move,Kind::Source).id==42);
    assert(relation(move,shape,Kind::Reference).id==13);
    Record color{{},{},0,0,8,true,false,false};
    assert(relation(shape,color,Kind::Source).channel);
    Record launch{{},{},42,0,0,true,true,false};
    assert(!relation(launch,shape,Kind::Target));
    move.groups=memberGroups;move.spawned=true;
    assert(relation(launch,move,Kind::Target).id==42);
    assert(relation(move,launch,Kind::Source).id==42);
    move.spawned=false;
    assert(!relation(move,launch,Kind::Source));
}
