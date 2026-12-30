namespace {
namespace release_ui {
namespace model=picker::release_notice;
namespace app=picker::appearance;

struct State {
    using Clock=std::chrono::steady_clock;
    std::string cached=Mod::get()->getSavedValue<std::string>("latest-public-release-tag","");
    std::string seen=Mod::get()->getSavedValue<std::string>("last-release-popup-tag","");
    Clock::time_point next{};
    bool pending=false;
    std::string installed() const { return Mod::get()->getVersion().toVString(); }
    bool available() const {return app::checkForUpdates() && model::newer(cached,installed());}
    void markSeen() {
        seen=cached;Mod::get()->setSavedValue("last-release-popup-tag",seen);
    }
    void check() {
        if (!app::checkForUpdates() || pending || Clock::now()<next) return;
        pending=true;
        auto req=geode::utils::web::WebRequest().timeout(asp::Duration::fromSecs(8))
            .userAgent("Editor-Tools-Geode").header("Accept","application/vnd.github+json");
        geode::async::spawn(req.get(model::endpoint),[self=this](geode::utils::web::WebResponse response) {
            std::optional<std::string> tag;
            if (response.ok() && response.data().size()<256*1024) {
                auto json=response.json().unwrapOrDefault();
                auto stable=!json.get<bool>("draft").unwrapOr(true) && !json.get<bool>("prerelease").unwrapOr(true);
                auto candidate=json.get<std::string>("tag_name").unwrapOrDefault();
                if (stable && model::version(candidate)) tag=std::move(candidate);
            }
            Loader::get()->queueInMainThread([self,tag=std::move(tag)] {
                self->pending=false;
                self->next=Clock::now()+std::chrono::minutes(tag?20:5);
                if (!tag || !app::checkForUpdates()) return;
                self->cached=*tag;
                Mod::get()->setSavedValue("latest-public-release-tag",self->cached);
            });
        });
    }
    void openTag() const {
        if (!available()) return;
        auto url=model::url(cached);
        if (!url.empty()) geode::utils::web::openLinkInBrowser(url);
    }
};
inline State& state() {static State value;return value;}

class UpdatePopup final : public tools_ui::WorkspacePopup {
    void openTag(CCObject*) {state().openTag();onClose(nullptr);}
    void mute(CCObject*) {
        app::updatePopups()=false;
        Mod::get()->setSavedValue("show-release-popups",false);
        onClose(nullptr);
    }
    bool init(std::string_view newer,std::string_view installed) {
        if (!surface(360,187,"Actualización disponible","EDITOR TOOLS  /  GITHUB",skin::mint)) return false;
        label(fmt::format("{}  →  {}",installed,newer).c_str(),180,107,15.f,skin::bright);
        label("El enlace abre la versión pública; no se instala nada automáticamente.",180,83,8.5f);
        primary(chip("Ver actualización",95,53,142,23,menu_selector(UpdatePopup::openTag)),skin::mint);
        chip("Después",210,53,75,23,menu_selector(UpdatePopup::closeTap));
        chip("No avisar",297,53,78,23,menu_selector(UpdatePopup::mute));
        label("Puedes volver a abrir el enlace desde la pausa del editor.",22,25,8.4f,skin::dim,true);
        return true;
    }
public:
    static bool open(std::string_view tag,std::string_view installed) {
        auto p=new UpdatePopup;if (!p->init(tag,installed)) {delete p;return false;}
        p->autorelease();p->activate();return true;
    }
};

struct Person {char const* name;char const* es;char const* en;int player;int account;char const* link;unsigned color;};
constexpr std::array people{
    Person{"Edgajuman","Creación y desarrollo","Creator and developer",135358380,14074452,"https://akiomae.xyz/",0x95ebdd},
    Person{"MuffinDesu","Ideas y pruebas","Ideas and playtesting",5789432,761720,"https://www.youtube.com/@MuffinDesu",0xc2aeff},
    Person{"FlozWer","Herramientas y pruebas","Tools and playtesting",163722605,17046382,"https://github.com/FlozWerDev/Paimbnails",0x9ac9fe},
    Person{"Vicolor","Ideas y pruebas","Ideas and playtesting",97774320,10812233,"https://www.youtube.com/@Vicolor",0xf7b8a6},
    Person{"Alex0wu","Pruebas del mod","Playtesting",177662737,19600007,"https://www.youtube.com/@chessysteam",0xf5d187}
};

class CreditsPopup final : public tools_ui::WorkspacePopup {
    struct Card {Chip profile,link;CCNode* portrait=nullptr;CCLabelTTF *name=nullptr,*role=nullptr;int drawn=-1;};
    std::array<Card,3> cards{};
    std::array<CCLabelTTF*,5> about{};
    CCLabelTTF *current=nullptr,*section=nullptr;
    Chip lang,previous,next;
    bool english=Mod::get()->getSavedValue<bool>("credits-english",false);
    int page=0;
    int person(unsigned slot) const {
        auto i=(page-1)*int(cards.size())+int(slot);
        return page && i>=0 && i<int(people.size())?i:-1;
    }
    void repaintPortrait(Card& card,Person const& credit) {
        // The native profile screen owns its own network delegate. Credits never
        // takes that delegate over or replaces data another mod is fetching.
        auto manager=GameLevelManager::sharedState();
        auto score=manager?manager->userInfoForAccountID(credit.account):nullptr;
        bool present=score && score->m_accountID==credit.account && score->m_userID==credit.player &&
            score->m_playerCube>0 && score->m_playerCube<1024;
        auto key=present?score->m_playerCube:0;
        if (card.drawn==key) return;
        card.drawn=key;card.portrait->removeAllChildrenWithCleanup(true);
        if (present) {
            auto gm=GameManager::sharedState();
            if (auto icon=SimplePlayer::create(key);icon && gm) {
                icon->setColor(gm->colorForIdx(score->m_color1));
                icon->setSecondColor(gm->colorForIdx(score->m_color2));
                if (score->m_glowEnabled) icon->setGlowOutline(gm->colorForIdx(score->m_color3));
                icon->setPosition({0,0});icon->setScale(1.22f);card.portrait->addChild(icon);return;
            }
        }
        auto badge=CCDrawNode::create();card.portrait->addChild(badge);
        glyphs::rounded(badge,{0,0},40,40,9,skin::ink(0x272139),skin::ink(credit.color),.7f);
        skin::label(card.portrait,std::string(1,credit.name[0]).c_str(),0,0,23,credit.color);
    }
    void portraits(float) {
        if (!page || !isRunning() || !isVisible()) return;
        for (unsigned slot=0;slot<cards.size();++slot)
            if (auto index=person(slot);index>=0) repaintPortrait(cards[slot],people[index]);
    }
    void refresh() {
        bool first=page==0;
        section->setString(first?(english?"About Editor Tools":"Sobre Editor Tools"):(english?"Thanks for building with us!":"¡Gracias por construir con nosotros!"));
        lang.text->setString(english?"Español":"English");
        current->setString(fmt::format("{} / 3",page+1).c_str());
        previous.item->setEnabled(page>0);next.item->setEnabled(page<2);
        std::array<std::string,5> lines=english?
            std::array<std::string,5>{"Tools for creating, organizing and testing Geometry Dash levels.",
                "Pick colors, draw curves, animate objects and inspect trigger links.",
                "Find your tools in the editor dock or press F7 on Windows.",
                "The mod is open source. Thank you to everyone who helped test it.",
                fmt::format("Installed version: {}",state().installed())}:
            std::array<std::string,5>{"Herramientas para crear, organizar y probar niveles de Geometry Dash.",
                "Toma colores, dibuja curvas, anima y explora conexiones de triggers.",
                "Abre las herramientas desde el editor o pulsa F7 en Windows.",
                "El mod es de código abierto. Gracias a quienes ayudaron a probarlo.",
                fmt::format("Versión instalada: {}",state().installed())};
        for (unsigned i=0;i<about.size();++i) {about[i]->setVisible(first);bounded(about[i],lines[i],410);}
        for (unsigned slot=0;slot<cards.size();++slot) {
            auto index=person(slot);auto& card=cards[slot];bool show=index>=0;
            card.profile.item->setVisible(show);card.profile.item->setEnabled(show);
            card.link.item->setVisible(show);card.link.item->setEnabled(show);
            if (!show) continue;
            auto const& credit=people[index];
            card.drawn=-1;bounded(card.name,credit.name,118);bounded(card.role,english?credit.en:credit.es,119);
            repaintPortrait(card,credit);
        }
    }
    void language(CCObject*) {english=!english;Mod::get()->setSavedValue("credits-english",english);refresh();}
    void turn(CCObject* sender) {page=std::clamp(page+static_cast<CCNode*>(sender)->getTag(),0,2);refresh();}
    void profile(CCObject* sender) {
        auto i=person(static_cast<CCNode*>(sender)->getTag());
        if (i>=0) if (auto profile=ProfilePage::create(people[i].account,false)) profile->show();
    }
    void link(CCObject* sender) {
        auto i=person(static_cast<CCNode*>(sender)->getTag());
        if (i>=0) geode::utils::web::openLinkInBrowser(people[i].link);
    }
    bool init() override {
        if (!surface(468,282,"Editor Tools","INFORMACIÓN  /  ABOUT   ·   CRÉDITOS  /  CREDITS",skin::mint)) return false;
        lang=chip("",369,249,80,22,menu_selector(CreditsPopup::language));
        section=label("",234,204,18.f,skin::bright);
        for (unsigned i=0;i<about.size();++i) about[i]=label("",234,170-22.f*i,11.f,i==4?skin::mint:skin::dim);
        for (unsigned i=0;i<cards.size();++i) {
            auto& card=cards[i];auto x=87.f+i*147.f;
            card.profile=chip("",x,128,135,106,menu_selector(CreditsPopup::profile));card.profile.item->setTag(i);
            auto face=card.profile.text->getParent();
            card.portrait=CCNode::create();card.portrait->setPosition({67.5f,73});face->addChild(card.portrait,2);
            card.name=skin::label(face,"",67.5f,35,12,skin::bright);
            card.role=skin::label(face,"",67.5f,17,9,skin::dim);
            card.link=chip("",x,55,35,21,menu_selector(CreditsPopup::link));card.link.item->setTag(i);
            setGlyph(card.link,glyphs::Icon::Link,skin::mint);
        }
        previous=chip("‹",43,25,40,22,menu_selector(CreditsPopup::turn));previous.item->setTag(-1);
        next=chip("›",425,25,40,22,menu_selector(CreditsPopup::turn));next.item->setTag(1);
        current=label("",234,25,10,skin::dim);
        refresh();schedule(schedule_selector(CreditsPopup::portraits),.65f);return true;
    }
public:
    static void open() {
        if (ChildPopup::isOpen()) return;
        auto p=new CreditsPopup;if (!p->init()) {delete p;return;}p->autorelease();p->activate();
    }
};
}

class EditorReleaseNotice final : public CCNode {
    WeakRef<EditorUI> owner;
    static bool paused(CCNode* root,unsigned depth) {
        if (!root || !depth) return false;
        for (auto child:root->getChildrenExt())
            if (child->isVisible() && (typeinfo_cast<EditorPauseLayer*>(child) || paused(child,depth-1))) return true;
        return false;
    }
    void tick(float) {
        auto ui=owner.lock();
        if (!ui || !editorAlive(ui.data()) || ui->m_isPaused || ui->m_uiHidden || ui->m_editorLayer->m_playbackMode!=PlaybackMode::Not) return;
        auto& s=release_ui::state();s.check();
        if (!s.available() || !release_ui::model::shouldPop(s.cached,s.installed(),s.seen,picker::appearance::updatePopups()) ||
            ChildPopup::isOpen() || PickerPanel::isOpen() || hasNativeEditorPopup(ui.data()) ||
            paused(CCDirector::get()->getRunningScene(),2)) return;
        if (release_ui::UpdatePopup::open(s.cached,s.installed())) s.markSeen();
    }
public:
    static void install(EditorUI* ui) {
        auto node=new EditorReleaseNotice;
        if (!node->init()) {delete node;return;}
        node->owner=WeakRef<EditorUI>(ui);
        ui->addChild(node);node->schedule(schedule_selector(EditorReleaseNotice::tick),1.f);node->release();
    }
};

class EditorToolsPauseButtons final : public CCNode {
    struct Button {CCMenuItemSpriteExtra* item=nullptr;ButtonSprite* base=nullptr;CCLabelBMFont* label=nullptr;CCDrawNode* glyph=nullptr;float width=0;};
    CCMenu* menu=nullptr;
    Button credit,update,filter;
    unsigned revision=~0u;
    CCSize measured{};
    std::chrono::steady_clock::time_point nextLayout{};
    static constexpr float height=24.f;
    void open(CCObject* sender) {
        auto layer=typeinfo_cast<EditorPauseLayer*>(getParent());
        if (!layer || !layer->isRunning() || !layer->m_editorLayer || !editorAlive(layer->m_editorLayer->m_editorUI) ||
            ChildPopup::isOpen() || hasNativeEditorPopup(layer->m_editorLayer->m_editorUI)) return;
        if (sender==filter.item) tools_ui::SelectionFilterPopup::open(layer->m_editorLayer);
        else if (sender==update.item) release_ui::state().openTag();
        else release_ui::CreditsPopup::open();
    }
    Button create(char const* id,char const* text,float width) {
        auto body=CCNode::create();body->setContentSize({width,height});
        auto base=ButtonSprite::create(" ",static_cast<int>(width),true,"bigFont.fnt","GJ_button_04.png",height,.5f);
        if (base) {
            base->setScaleX(width/std::max(1.f,base->getContentSize().width));
            base->setScaleY(height/std::max(1.f,base->getContentSize().height));
            base->setPosition({width/2,height/2});body->addChild(base);
        }
        auto art=CCDrawNode::create();body->addChild(art,1);
        CCLabelBMFont* label=nullptr;
        if (text) {
            label=CCLabelBMFont::create(text,"bigFont.fnt");label->setPosition({(width-15.f)/2,height/2});
            label->setScale(std::min(.48f,(width-27.f)/std::max(1.f,label->getContentSize().width)));
            body->addChild(label,2);
        }
        auto button=CCMenuItemSpriteExtra::create(body,this,menu_selector(EditorToolsPauseButtons::open));
        if (!button) return {};
        button->setID(id);button->m_scaleMultiplier=.93f;button->setVisible(false);button->setEnabled(false);menu->addChild(button);
        return {button,base,label,art,width};
    }
    static void theme(Button const& b,glyphs::Icon icon) {
        if (!b.item) return;
        using namespace picker::appearance;
        auto style=dockStyle(b.item->getID());auto a=style.opacity/100.f;
        auto color=[](unsigned value){return picker::editor::native(RGB::fromPacked(value));};
        if (b.base) {
            b.base->setColor(style.background==DockStyle{}.background?ccc3(255,255,255):color(style.background));
            b.base->setOpacity(static_cast<GLubyte>(255*a));
        }
        if (b.label) b.label->setOpacity(static_cast<GLubyte>(255*a));
        glyphs::clear(b.glyph);
        if (!b.base) glyphs::rounded(b.glyph,{b.width/2,height/2},b.width-1,height-1,5,
            skin::ink(style.background,a),skin::ink(style.border,style.borderOpacity/100.f*a),.5f);
        if ((style.border!=DockStyle{}.border || style.borderOpacity!=100) && style.borderOpacity>0)
            glyphs::rounded(b.glyph,{b.width/2,height/2},b.width-1,height-1,5,ccc4f(0,0,0,0),
                skin::ink(style.border,style.borderOpacity/100.f*a),.5f);
        glyphs::paint(b.glyph,icon,{b.label?b.width-13.f:b.width*.5f,height*.5f},13,
            skin::ink(style.ink,a),skin::ink(style.ink==DockStyle{}.ink?skin::mint:style.ink,a));
    }
    static CCRect extent(CCNode* node) {
        auto s=node->getContentSize();auto a=node->convertToWorldSpace({0,0}),b=node->convertToWorldSpace({s.width,s.height});
        return {std::min(a.x,b.x),std::min(a.y,b.y),std::abs(a.x-b.x),std::abs(a.y-b.y)};
    }
    void occupied(CCNode* node,std::vector<CCRect>& boxes,std::vector<CCRect>& clickable,CCSize screen,unsigned depth) {
        if (!node || !depth || node==this || !node->isVisible()) return;
        auto isButton=typeinfo_cast<CCMenuItem*>(node)!=nullptr;
        if (isButton || typeinfo_cast<Slider*>(node) ||
            typeinfo_cast<CCLabelBMFont*>(node) || typeinfo_cast<CCLabelTTF*>(node)) {
            auto box=extent(node);
            if (box.size.width>2 && box.size.height>2 && box.size.width<screen.width*.95f) {
                if (isButton) clickable.push_back(box);
                boxes.emplace_back(box.origin.x-2,box.origin.y-2,box.size.width+4,box.size.height+4);
            }
        }
        for (auto child:node->getChildrenExt()) occupied(child,boxes,clickable,screen,depth-1);
    }
    void layOut() {
        auto layer=typeinfo_cast<EditorPauseLayer*>(getParent());
        if (!layer) return;
        namespace a=picker::appearance;
        if (revision!=a::dockRevision) {
            revision=a::dockRevision;theme(credit,glyphs::Icon::Credits);theme(update,glyphs::Icon::Update);
            theme(filter,glyphs::Icon::Inspect);
        }
        if (filter.label && layer->m_editorLayer)
            filter.label->setString(tools_ui::SelectionFilterState::active(layer->m_editorLayer->m_editorUI)?"Filtro: si":"Filtro de seleccion");
        auto screen=CCDirector::get()->getWinSize();
        measured=screen;
        std::vector<CCRect> boxes,clickable;occupied(layer,boxes,clickable,screen,7);
        auto inRail=[&](CCRect const& rect) {
            return rect.getMidX()>=screen.width*.76f && rect.size.width>=35.f && rect.size.width<=125.f &&
                rect.size.height>=12.f && rect.size.height<42.f;
        };
        std::optional<CCRect> anchor;
        if (auto settings=layer->getChildByID("settings-menu")) {
            if (auto button=settings->getChildByID("settings-button");button && button->isVisible()) {
                auto rect=extent(button);
                if (rect.size.width>20 && rect.size.height>10) anchor=rect;
            }
            for (auto child:settings->getChildrenExt()) if (child->isVisible() && typeinfo_cast<CCMenuItem*>(child)) {
                auto box=extent(child);
                if (inRail(box) && (!anchor || box.getMaxY()>anchor->getMaxY())) anchor=box;
            }
        }
        if (!anchor)
            for (auto const& box:clickable) if (inRail(box) && (!anchor || box.getMaxY()>anchor->getMaxY())) anchor=box;
        float lane=anchor?anchor->getMidX():screen.width-47.f;
        float low=anchor?anchor->getMinY():screen.height*.38f;
        auto railWidth=anchor?anchor->size.width:78.f;
        auto railHeight=anchor?anchor->size.height:height;
        for (auto const& rect:clickable) {
            if (std::abs(rect.getMidX()-lane)<=std::max(5.f,railWidth*.16f) &&
                rect.size.width>=railWidth*.62f && rect.size.width<=railWidth*1.38f &&
                rect.size.height>=railHeight*.60f && rect.size.height<=railHeight*1.6f)
                low=std::min(low,rect.getMinY());
        }
        namespace grid=picker::overlay_layout;
        std::vector<grid::Box> taken;
        for (auto const& box:boxes) taken.push_back({box.origin.x,box.origin.y,box.size.width,box.size.height});
        auto place=[&](Button const& button,bool show,float x,float bottom,float initial,bool beside=false) {
            if (!button.item) return std::optional<CCPoint>{};
            std::optional<CCPoint> best;
            float scale=1.f;
            if (show) for (auto factor:{1.f,.90f,.79f,.70f}) {
                auto ratio=initial*factor;
                auto point=grid::underSidebar(x,bottom,button.width*ratio,height*ratio,{screen.width,screen.height},taken);
                if (beside && (!point || bottom-point->y>height*.9f))
                    point=grid::underSidebar(lane,bottom-height,button.width*ratio,height*ratio,{screen.width,screen.height},taken);
                if (point) {best=CCPoint{point->x,point->y};scale=ratio;break;}
            }
            button.item->setVisible(best.has_value());button.item->setEnabled(best.has_value());
            if (best) {
                if (button.item->m_baseScale!=scale) {button.item->setScale(scale);button.item->m_baseScale=scale;}
                button.item->setPosition(menu->convertToNodeSpace(*best));
                taken.push_back(grid::bounds({best->x,best->y},button.width*scale+6,height*scale+6));
            }
            return best;
        };
        auto ratio=std::clamp(railWidth/std::max(1.f,credit.width),.57f,1.f);
        auto pos=place(credit,a::dockStyle(a::creditsButton).visible,lane,low,ratio);
        auto updateX=lane-(pos?credit.item->getScaledContentSize().width*.5f:railWidth*.5f)-15.f;
        auto updateTop=pos?pos->y+height*.5f+3.f:low;
        place(update,release_ui::state().available() && a::dockStyle(a::updateButton).visible,updateX,updateTop,1.f,true);
        const auto filterTop=pos?pos->y-height*.5f:low;
        if (!place(filter,true,lane,filterTop,ratio))
            place(filter,true,screen.width*.27f,low,ratio);
    }
    void visit() override {
        auto now=std::chrono::steady_clock::now();
        if (now>=nextLayout || measured!=CCDirector::get()->getWinSize() || revision!=picker::appearance::dockRevision) {
            nextLayout=now+std::chrono::milliseconds(420);layOut();
        }
        CCNode::visit();
    }
    static void find(CCNode* node,LevelEditorLayer* level,unsigned depth) {
        if (!node || !depth || !node->isVisible() || node==level->m_objectLayer) return;
        if (auto pause=typeinfo_cast<EditorPauseLayer*>(node);pause && pause->m_editorLayer==level) {install(pause);return;}
        if (typeinfo_cast<CCMenu*>(node)) return;
        for (auto child:node->getChildrenExt()) find(child,level,depth-1);
    }
public:
    static void install(EditorPauseLayer* layer) {
        constexpr auto id="akiomae.editor-tools/pause-actions";
        if (!layer) return;
        if (auto existing=typeinfo_cast<EditorToolsPauseButtons*>(layer->getChildByID(id))) {existing->layOut();return;}
        if (layer->getChildByID(id)) return;
        auto node=new EditorToolsPauseButtons;
        if (!node->init()) {delete node;return;}
        node->setID(id);
        node->menu=CCMenu::create();node->menu->setPosition({0,0});node->addChild(node->menu);
        node->credit=node->create(picker::appearance::creditsButton,"Editor Tools",88.f);
        node->update=node->create(picker::appearance::updateButton,nullptr,24.f);
        node->filter=node->create("akiomae.editor-tools/selection-filter-button","Filtro de seleccion",88.f);
        layer->addChild(node,40);
        // No scheduler dependency: editor pause can suspend Cocos timers.
        node->layOut();node->release();
    }
    static void findInEditor(EditorUI* ui) {
        if (editorAlive(ui)) find(CCDirector::get()->getRunningScene(),ui->m_editorLayer,6);
    }
};
}
