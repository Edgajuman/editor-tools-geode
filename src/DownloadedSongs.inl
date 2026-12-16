#include "SongFilter.hpp"

namespace {
class DownloadedSongSearch final : public CCNode {
    using Field=picker::song_filter::Field;
    static constexpr auto nodeId="akiomae.editor-tools/downloaded-songs-search";
    WeakRef<GJSongBrowser> m_browser;
    TextInput* m_input=nullptr;
    CCLabelTTF* m_filter=nullptr;
    CCLabelTTF* m_status=nullptr;
    Field m_field=Field::All;
    std::vector<std::string> m_words;

    void requery(float) {
        auto browser=m_browser.lock();
        if (!browser || !browser->isRunning() || !browser->m_downloadedSongs) return;
        m_words=picker::song_filter::terms(m_input->getString());
        browser->loadPage(0);
    }
    void submit() {
        unschedule(schedule_selector(DownloadedSongSearch::requery));
        if (isRunning()) requery(0);
    }
    void cycle(CCObject*) {
        m_field=static_cast<Field>((int(m_field)+1)%4);
        constexpr std::array labels{"Todo","Titulo","Artista","ID"};
        m_filter->setString(labels[int(m_field)]);
        submit();
    }
    void clear(CCObject*) {m_input->setString("");m_input->unfocus();submit();}
    CCLabelTTF* button(CCMenu* menu,char const* label,CCPoint at,float width,SEL_MenuHandler cb) {
        auto f=CCNode::create();f->setContentSize({width,18});
        auto d=CCDrawNode::create();f->addChild(d);skin::round(d,0,0,width,18,4,0x312948,0x726083,.5f);
        auto t=skin::label(f,label,width*.5f,9,8.2f,skin::bright);
        auto b=CCMenuItemSpriteExtra::create(f,this,cb);b->m_scaleMultiplier=.93f;
        b->setPosition(at);menu->addChild(b);return t;
    }
    bool init(GJSongBrowser* browser) {
        if (!CCNode::init() || !browser->m_mainLayer || !browser->m_listLayer) return false;
        m_browser=WeakRef<GJSongBrowser>(browser);setID(nodeId);
        auto screen=CCDirector::get()->getWinSize();
        auto list=browser->m_listLayer;
        auto box=list->getContentSize();
        auto world=box.width>70?list->convertToWorldSpace({box.width*.5f,0.f}):CCPoint{screen.width*.5f,34.f};
        // The native footer sits below the scrollable rows and has no song buttons.
        auto point=browser->m_mainLayer->convertToNodeSpace(world);
        setPosition(point+CCPoint{0,-15});
        setScale(std::clamp((screen.width-90.f)/290.f,.65f,1.f));
        auto panel=CCDrawNode::create();addChild(panel);
        skin::round(panel,-142,-13,284,26,7,0x171426,0x8465b2,.7f);
        m_input=TextInput::create(140,"Buscar en Descargas...","chatFont.fnt");
        if (!m_input) return false;
        m_input->setScale(.86f);m_input->setMaxCharCount(120);m_input->setPosition({-67,0});
        m_input->setCallback([this](std::string const&) {
            unschedule(schedule_selector(DownloadedSongSearch::requery));
            scheduleOnce(schedule_selector(DownloadedSongSearch::requery),.13f);
        });
        m_input->setEnterCallback([this](std::string const&) {submit();});
        addChild(m_input,1);
        auto menu=CCMenu::create();menu->setPosition({0,0});addChild(menu,2);
        m_filter=button(menu,"Todo",{23,0},49,menu_selector(DownloadedSongSearch::cycle));
        button(menu,"X",{60,0},20,menu_selector(DownloadedSongSearch::clear));
        m_status=skin::label(this,"Titulo / ID / Autor",104,0,7.3f,skin::mint);
        return true;
    }
public:
    static DownloadedSongSearch* get(GJSongBrowser* browser) {
        auto layer=browser?browser->m_mainLayer:nullptr;
        return layer?static_cast<DownloadedSongSearch*>(layer->getChildByID(nodeId)):nullptr;
    }
    static void install(GJSongBrowser* browser) {
        if (get(browser)) return;
        auto n=new DownloadedSongSearch;
        if (!n->init(browser)) {delete n;return;}
        browser->m_mainLayer->addChild(n,180);n->release();
        Loader::get()->queueInMainThread([owner=WeakRef<GJSongBrowser>(browser),search=WeakRef<DownloadedSongSearch>(n)] {
            auto layer=owner.lock();auto box=search.lock();
            if (!layer || !box || !box->isRunning() || !layer->isRunning()) return;
            auto delegate=static_cast<CCTouchDelegate*>(static_cast<CCLayer*>(layer.data()));
            auto handler=CCTouchDispatcher::get()->findHandler(delegate);
            if (handler) geode::cocos::handleTouchPriorityWith(box.data(),handler->m_nPriority-2,false);
        });
    }
    bool active() const {return !m_words.empty();}
    CCArray* matches(CCArray* source) {
        auto list=CCArray::create();
        for (unsigned i=0;source && i<source->count();++i) {
            auto song=typeinfo_cast<SongInfoObject*>(source->objectAtIndex(i));
            if (!song) continue;
            auto artists=std::string(song->m_artistName.c_str(),song->m_artistName.size());
            if (m_field!=Field::Title && m_field!=Field::Id && !song->m_extraArtists.empty()) {
                auto names=song->getArtistNames(0);
                artists+=" ";artists.append(names.c_str(),names.size());
            }
            if (picker::song_filter::matches(m_words,m_field,
                std::string_view(song->m_songName.c_str(),song->m_songName.size()),artists,song->m_songID))
                list->addObject(song);
        }
        m_status->setString(fmt::format("{} coincid.",list->count()).c_str());
        return list;
    }
    void unfiltered() {m_status->setString("Titulo / ID / Autor");}
};
}

class $modify(EditorToolsDownloadedSongs,GJSongBrowser) {
    void customSetup() {
        GJSongBrowser::customSetup();
        DownloadedSongSearch::install(this);
    }
    void loadPage(int page) {
        auto filter=DownloadedSongSearch::get(this);
        if (!filter || !filter->active()) {
            if (filter) filter->unfiltered();
            GJSongBrowser::loadPage(page);return;
        }
        if (!m_downloadedSongs) return;
        auto source=m_downloadedSongs;
        Ref<CCArray> original(source);
        Ref<CCArray> filtered(filter->matches(source));
        auto count=filtered->count();
        auto limit=count?int((count-1)/10):0;
        {
            struct Restore {CCArray*& slot;CCArray* value;~Restore(){slot=value;}} restore{m_downloadedSongs,source};
            m_downloadedSongs=filtered.data();
            GJSongBrowser::loadPage(std::clamp(page,0,limit));
        }
        if (!count && m_countText) m_countText->setString("Sin resultados");
    }
};
