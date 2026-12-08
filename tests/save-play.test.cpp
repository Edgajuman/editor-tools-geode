#include "../src/SavePlayFlow.hpp"
#include <cassert>

using namespace picker::saveplay;

int main() {
    Flow normal;
    // The unload callback may arrive during the fade into Loading.
    normal.nativeReady();
    assert(!normal.poll(.1,false,true));
    assert(!normal.poll(.2,true,false));
    assert(normal.poll(.3,true,true));
    normal.nativeReady();
    assert(!normal.poll(.4,true,true));
    normal.finish(true);
    assert(!normal.controls && !normal.request(Target::Editor,.5));

    Flow missingCallback;
    assert(!missingCallback.poll(1.,true,true));
    assert(missingCallback.poll(1.5,true,true));
    missingCallback.finish(true);
    assert(!missingCallback.poll(12.,true,true));

    Flow delayedUnload;
    assert(!delayedUnload.poll(7.9,true,false) && !delayedUnload.controls);
    assert(!delayedUnload.poll(8.,true,false) && delayedUnload.controls);
    assert(delayedUnload.request(Target::Editor,8.1));
    delayedUnload.nativeReady();
    assert(delayedUnload.target==Target::Editor && !delayedUnload.poll(9.,true,false));
    assert(!delayedUnload.request(Target::Editor,10.));
    assert(delayedUnload.poll(11.,true,true));
    delayedUnload.finish(true);

    Flow stillHeld;
    stillHeld.nativeReady();
    assert(!stillHeld.poll(8.,true,false) && stillHeld.controls);
    assert(stillHeld.request(Target::Menu,8.1));
    assert(stillHeld.poll(8.2,true,false));
    stillHeld.finish(true);

    Flow incompleteScene;
    incompleteScene.nativeReady();
    assert(incompleteScene.poll(.2,true,true));
    incompleteScene.finish(false);
    assert(incompleteScene.controls);
    incompleteScene.nativeReady();
    assert(!incompleteScene.poll(12.,true,true));
    assert(incompleteScene.request(Target::Play,12.1));
    assert(incompleteScene.poll(12.2,true,true));
    incompleteScene.finish(true);
}
