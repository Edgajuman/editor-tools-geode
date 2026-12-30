#include "../src/EditorWorkBudget.hpp"
#include "../src/MenuUndoModel.hpp"
#include "../src/SelectionFilterModel.hpp"
#include <array>
#include <cassert>

int main() {
    using namespace picker;
    using namespace selection_filter;
    Rule rule;
    assert(!rule.valid() && rule.typeMatches(8));
    const auto ids=parseIDs(" 8, 3; 1  8 ");
    assert(ids && *ids==std::vector<int>({1,3,8}));
    rule.ids=*ids;
    assert(rule.valid() && rule.typeMatches(3) && !rule.typeMatches(2));
    assert(!parseIDs("4px") && !parseIDs("-20") && !parseIDs("0") && !parseIDs("5.2"));
    assert(parseRGB(" #A1EF02  ")==0xa1ef02u && !parseRGB("#A1EF0G") && !parseRGB("#FFF"));
    assert(parseHSV("360, -0.5; 0.25",true,false) &&
        !parseHSV("360 0.2",false,false) && !parseHSV("nan 1 1",false,false));
    assert(matches(*parseHSV("360 -0.5 0.25",true,false),Hsv{0,-.5f,.25f,true,false}));
    assert(!matches(Hsv{0,1,1,true,false},Hsv{0,1,1,false,false}));
    const auto quick=onlyTypes({82,6,82,19});
    assert(quick.enabled && quick.ids==std::vector<int>({6,19,82}) && quick.mode==Mode::None);
    assert(!onlyTypes({}).enabled && !onlyTypes({0,4}).enabled);
    std::vector<int> tooMany;
    for (int i=1;i<=int(maxTypes)+1;++i) tooMany.push_back(i);
    assert(!onlyTypes(std::move(tooMany)).enabled);

    menu_history::History<int,3> undo;
    int state=0;
    auto restore=[&](int v){state=v;return true;};
    undo.observe(0);undo.observe(1,true);undo.observe(2,true);undo.observe(3,true);undo.observe(3,false);
    undo.observe(4);
    assert(undo.apply(false,restore) && state==3);
    assert(undo.apply(false,restore) && state==0);
    assert(!undo.apply(false,restore));
    assert(undo.apply(true,restore) && state==3);
    assert(!undo.apply(true,[](int){return false;}));
    assert(undo.apply(true,restore) && state==4);
    assert(undo.apply(false,restore) && state==3);
    undo.observe(5);
    assert(!undo.apply(true,restore));
    undo.observe(6);undo.observe(7);undo.observe(8);
    assert(undo.apply(false,restore) && state==7);
    assert(undo.apply(false,restore) && state==6);
    assert(undo.apply(false,restore) && state==5);
    assert(!undo.apply(false,restore));
    undo.clear();
    assert(!undo.apply(true,restore));
    undo.observe(100);
    undo.observe(90,true);undo.observe(75,true);
    undo.endGroup();
    undo.observe(70,true);undo.observe(50,true);
    undo.endGroup();
    assert(undo.apply(false,restore) && state==75);
    undo.rebase(74); // Rebuilt widgets can normalize the restored value.
    undo.observe(74);
    assert(undo.apply(true,restore) && state==50);
    assert(undo.apply(false,restore) && state==74);

    // Native color-channel popups do not have a fade time field even though
    // their class and saved snapshot layout are shared with Color triggers.
    using menu_history::ColorSections;
    const std::array<double,menu_history::colorSnapshotSize> initial{255,255,255,1,0,0,1,1,0,0,0};
    auto edited=initial;
    edited[0]=24;
    edited[3]=.5;
    edited[4]=2.;
    edited[5]=90;
    edited[10]=.2;
    auto plain=menu_history::colorChanges(edited,initial,ColorSections{true,false,false,false});
    assert(plain.rgb && !plain.duration && !plain.opacity && !plain.hsv);
    auto channel=menu_history::colorChanges(edited,initial,ColorSections{true,true,false,true});
    assert(channel.rgb && channel.opacity && channel.hsv && !channel.duration);
    auto undoTrigger=menu_history::colorChanges(edited,initial,ColorSections{true,true,true,true});
    auto redoTrigger=menu_history::colorChanges(initial,edited,ColorSections{true,true,true,true});
    assert(undoTrigger.rgb && undoTrigger.opacity && undoTrigger.duration && undoTrigger.hsv);
    assert(redoTrigger.rgb && redoTrigger.opacity && redoTrigger.duration && redoTrigger.hsv);
    auto rgbOnly=initial;
    rgbOnly[2]=2;
    auto untouchedControls=menu_history::colorChanges(initial,rgbOnly,ColorSections{true,true,true,true});
    assert(untouchedControls.rgb && !untouchedControls.opacity && !untouchedControls.duration && !untouchedControls.hsv);

    work::Budget budget;
    budget.frame(.5f,false);
    assert(!budget.mayLoad() && !budget.reduce());
    for (int i=0;i<8;++i) budget.frame(1.f/60.f,true);
    assert(!budget.mayLoad());
    for (int i=0;i<8;++i) budget.frame(1.f/60.f,true);
    assert(budget.mayLoad() && !budget.reduce());
    for (int i=0;i<3;++i) budget.frame(.06f,true);
    assert(budget.reduce());
    for (int i=0;i<32;++i) budget.frame(1.f/60.f,true);
    assert(!budget.reduce());
    assert(work::lowMemory(320ULL*1024*1024,70) && work::lowMemory(800ULL*1024*1024,96));
    assert(!work::lowMemory(800ULL*1024*1024,75));
}
