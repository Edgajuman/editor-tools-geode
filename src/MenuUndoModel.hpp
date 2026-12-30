#pragma once

#include <cstddef>
#include <deque>
#include <optional>
#include <span>
#include <utility>

namespace picker::menu_history {
// Color channels, raw color selectors and Color triggers use the same
// Geometry Dash popup class, but don't instantiate the same controls.
struct ColorSections {bool rgb=false,opacity=false,duration=false,hsv=false;};
inline constexpr std::size_t colorSnapshotSize=11;
inline ColorSections colorChanges(std::span<double const> before,std::span<double const> after,ColorSections present) {
    if (before.size()!=colorSnapshotSize || after.size()!=colorSnapshotSize) return {};
    auto changed=[&](std::size_t first,std::size_t last) {
        for (auto i=first;i<last;++i) if (before[i]!=after[i]) return true;
        return false;
    };
    return {present.rgb && changed(0,3),present.opacity && changed(3,4),
        present.duration && (changed(4,5) || changed(10,11)),present.hsv && changed(5,10)};
}

template<class T,std::size_t Capacity=24>
class History {
    std::optional<T> current;
    std::deque<T> previous,next;
    bool grouping=false;
    static void push(std::deque<T>& snapshots,T value) {
        if (snapshots.size()>=Capacity) snapshots.pop_front();
        snapshots.push_back(std::move(value));
    }
public:
    void clear() {current.reset();previous.clear();next.clear();grouping=false;}
    void rebase(T value) {current=std::move(value);}
    void endGroup() {grouping=false;}
    void observe(T value,bool held=false) {
        if (!held) grouping=false;
        if (!current) {current=std::move(value);return;}
        if (*current==value) return;
        if (!grouping) push(previous,std::move(*current));
        current=std::move(value);
        grouping=held;
        next.clear();
    }
    bool apply(bool redo,auto restore) {
        auto& from=redo?next:previous;
        auto& to=redo?previous:next;
        if (from.empty() || !current || !restore(from.back())) return false;
        push(to,std::move(*current));
        current=std::move(from.back());from.pop_back();grouping=false;
        return true;
    }
};
}
