#include "../src/SongFilter.hpp"
#include <cassert>

int main() {
    using namespace picker::song_filter;
    assert(terms(" \t\n").empty());
    assert(matches(terms("FALLEN  ArdOLFGD"),Field::All,"Fallen Demon","ArdolfGD",976432));
    assert(matches(terms("cancion"),Field::Title,"Canción de cristal","Artist",12));
    assert(matches(terms("NUNEZ"),Field::Artist,"Wave","Núñez",907676));
    assert(matches(terms("#976432"),Field::Id,"Fallen Demon","ArdolfGD",976432));
    assert(!matches(terms("976432"),Field::Title,"Fallen Demon","ArdolfGD",976432));
    assert(!matches(terms("demon"),Field::Artist,"Fallen Demon","ArdolfGD",976432));
    assert(!matches(terms("Fallen missing"),Field::All,"Fallen Demon","ArdolfGD",976432));
    assert(matches(terms("日本"),Field::Title,"日本の歌","A",1));
}
