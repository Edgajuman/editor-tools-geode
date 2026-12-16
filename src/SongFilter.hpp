#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <utility>

namespace picker::song_filter {
enum class Field { All, Title, Artist, Id };
inline std::string fold(std::string_view s) {
    std::string out;
    for (std::size_t i=0;i<s.size();++i) {
        unsigned char c=s[i];
        if (c==0xc3 && i+1<s.size()) {
            auto next=static_cast<unsigned char>(s[i+1])|0x20;
            char latin=0;
            if (next>=0xa0 && next<=0xa5) latin='a';
            else if (next==0xa7) latin='c';
            else if (next>=0xa8 && next<=0xab) latin='e';
            else if (next>=0xac && next<=0xaf) latin='i';
            else if (next==0xb1) latin='n';
            else if (next>=0xb2 && next<=0xb6) latin='o';
            else if (next>=0xb9 && next<=0xbc) latin='u';
            else if (next==0xbd || next==0xbf) latin='y';
            if (latin) {out+=latin;++i;continue;}
        }
        out+=char(c>='A' && c<='Z'?c-'A'+'a':c);
    }
    return out;
}
inline std::vector<std::string> terms(std::string_view search) {
    std::vector<std::string> out;
    while (!search.empty()) {
        auto start=search.find_first_not_of(" \t\r\n");
        if (start==search.npos) break;
        search.remove_prefix(start);
        auto end=search.find_first_of(" \t\r\n");
        auto token=search.substr(0,end);
        if (token.size()>1 && token.front()=='#') token.remove_prefix(1);
        out.push_back(fold(token));
        if (end==search.npos) break;
        search.remove_prefix(end);
    }
    return out;
}
inline bool matches(std::vector<std::string> const& words,Field field,std::string_view title,std::string_view artist,int id) {
    if (words.empty()) return true;
    auto name=field==Field::All || field==Field::Title?fold(title):std::string{};
    auto author=field==Field::All || field==Field::Artist?fold(artist):std::string{};
    auto songId=field==Field::All || field==Field::Id?std::to_string(id):std::string{};
    for (auto const& term:words)
        if (!name.contains(term) && !author.contains(term) && !songId.contains(term)) return false;
    return true;
}
}
