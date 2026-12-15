namespace cut_ui {
using picker::workspace::View;
using picker::workspace::EditClip;

inline std::string timecode(double seconds) {
    auto ms=std::max(0ll,std::llround(seconds*1000.));
    return fmt::format("{:02}:{:02}.{:03}",ms/60000,(ms/1000)%60,ms%1000);
}
inline void rect(CCDrawNode* art,float x,float y,float w,float h,unsigned color) {
    if (w<=0.f || h<=0.f) return;
    CCPoint p[]={{x,y},{x+w,y},{x+w,y+h},{x,y+h}};
    art->drawPolygon(p,4,skin::ink(color),0,skin::ink(color));
}
inline void text(CCNode* root,std::string const& title,float x,float y,float width,float size,unsigned color=skin::bright,bool left=true) {
    if (width<7.f || title.empty()) return;
    auto l=skin::label(root,title.c_str(),x,y,size,color,left);
    auto actual=l->getContentSize().width;
    if (actual>width) l->setScale(width/actual);
}
inline void glyph(CCNode* holder,int id,float side,G fallback=G::Object) {
    holder->removeAllChildren();
    auto box=ObjectToolbox::sharedState();
    auto key=box && id>0?box->intKeyToFrame(id):nullptr;
    if (key && *key) if (auto frame=CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(key)) {
        auto sprite=CCSprite::createWithSpriteFrame(frame);
        auto sz=sprite->getContentSize();sprite->setScale(side/std::max({1.f,sz.width,sz.height}));
        holder->addChild(sprite);return;
    }
    auto paint=CCDrawNode::create();holder->addChild(paint);
    glyphs::paint(paint,fallback,{0,0},side*.76f,ccc4f(.89f,.8f,1,1),ccc4f(.52f,.93f,.87f,1));
}
inline float pixel(View const& view,double time,float left,float width) {return left+float(view.fraction(time))*width;}
inline double seconds(View const& view,float x,float left,float width) {return view.time((x-left)/width);}
inline void ruler(CCDrawNode* draw,CCNode* labels,View const& view,float x,float w,float low,float rulerY,float top) {
    rect(draw,x,low,w,top-low,0x141527);
    auto large=view.major(),minorStep=large/5.;
    auto start=std::ceil((view.start-1.e-8)/minorStep)*minorStep;
    for (int i=0;i<95;++i) {
        auto t=start+i*minorStep;
        if (t>view.start+view.span+1.e-8) break;
        auto px=pixel(view,t,x,w);
        if (px<x-.05f || px>x+w+.05f) continue;
        auto major=std::abs(t/large-std::round(t/large))<.0001;
        draw->drawSegment({px,rulerY},{px,rulerY+(major?6.f:3.f)},.35f,skin::ink(major?0xacaac5:0x64647f));
        if (!major) continue;
        draw->drawSegment({px,low},{px,rulerY},.32f,skin::ink(0x33334d));
        if (px+48.f<x+w) text(labels,timecode(t),px+2.f,top-6.5f,45,6.6f,0xdddaf3);
    }
    draw->drawSegment({x,rulerY},{x+w,rulerY},.4f,skin::ink(0x686780));
}
inline void playhead(CCDrawNode* draw,View const& view,double now,float l,float w,float low,float high) {
    draw->clear();
    auto x=pixel(view,now,l,w);
    if (x<l || x>l+w) return;
    draw->drawSegment({x,low},{x,high},.55f,skin::ink(0xff73af));
    CCPoint pin[]={{x-4,high},{x+4,high},{x+4,high-6},{x,high-10},{x-4,high-6}};
    draw->drawPolygon(pin,5,skin::ink(0xf78ab8),.3f,skin::ink(0xffa5ce));
}
inline void clip(CCDrawNode* draw,CCNode* labels,View const& view,double begin,double end,float l,float w,float y,float h,
                 bool selected,unsigned tint,std::string const& title,int icon=0,bool locked=false) {
    auto px=pixel(view,begin,l,w),tail=pixel(view,end,l,w);
    if (tail<=l || px>=l+w) return;
    auto a=std::max(px,l),b=std::min(tail,l+w),width=b-a;
    rect(draw,a+.5f,y+.5f,std::max(0.f,width-1.f),h-1.f,selected?0xd7abff:0x54546e);
    rect(draw,a+1.15f,y+1.15f,std::max(0.f,width-2.3f),h-2.3f,tint);
    if (width<7) return;
    if (px>=l && !locked) rect(draw,a+1.5f,y+3,2,h-6,0xab9ada);
    if (tail<=l+w && !locked) rect(draw,b-3.5f,y+3,2,h-6,0xab9ada);
    auto leading=a+6.f;
    if (icon && width>=34) {
        auto holder=CCNode::create();holder->setPosition({a+12,y+h*.5f});
        labels->addChild(holder);glyph(holder,icon,11.f);leading+=13.f;
    }
    if (b-leading>=14.f) text(labels,title,leading,y+h*.5f,b-leading-4,8,0xf2eaff);
}
inline EditClip grip(float localX,float trueLeft,float trueRight,float visibleLeft,float visibleRight) {
    auto width=trueRight-trueLeft;
    if (width<9.f) return EditClip::Move;
    auto gripSize=std::clamp(width*.22f,3.f,7.f);
    if (trueLeft>=visibleLeft && localX<=trueLeft+gripSize) return EditClip::TrimIn;
    if (trueRight<=visibleRight && localX>=trueRight-gripSize) return EditClip::TrimOut;
    return EditClip::Move;
}

class TimelineTouch final : public CCNode,public CCTouchDelegate {
    using Move=std::function<void(CCPoint,bool,bool)>;
    std::function<bool(CCPoint)> m_begin;
    Move m_move;
    CCTouch* m_touch=nullptr;
    bool m_registered=false;
    int m_priority=-525;
    bool reachable() {
        for (auto n=static_cast<CCNode*>(this);n;n=n->getParent()) if (!n->isVisible()) return false;
        return isRunning();
    }
    void removeTouch() {
        if (std::exchange(m_registered,false)) CCDirector::get()->getTouchDispatcher()->removeDelegate(this);
        m_touch=nullptr;
    }
    void onEnter() override {
        CCNode::onEnter();
        CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this,m_priority,true);
        m_registered=true;
    }
    void onExitTransitionDidStart() override {removeTouch();CCNode::onExitTransitionDidStart();}
    void onExit() override {removeTouch();CCNode::onExit();}
    bool ccTouchBegan(CCTouch* touch,CCEvent*) override {
        if (!touch || m_touch || !reachable()) return false;
        auto p=convertToNodeSpace(touch->getLocation());
        auto s=getContentSize();
        if (!CCRectMake(0,0,s.width,s.height).containsPoint(p) || !m_begin(p)) return false;
        m_touch=touch;return true;
    }
    void ccTouchMoved(CCTouch* touch,CCEvent*) override {
        if (touch && m_touch==touch && reachable()) m_move(convertToNodeSpace(touch->getLocation()),false,false);
    }
    void ccTouchEnded(CCTouch* touch,CCEvent*) override {finish(touch,false);}
    void ccTouchCancelled(CCTouch* touch,CCEvent*) override {finish(touch,true);}
    void finish(CCTouch* touch,bool cancel) {
        if (!touch || m_touch!=touch) return;
        m_touch=nullptr;
        if (reachable()) m_move(convertToNodeSpace(touch->getLocation()),true,cancel);
    }
public:
    static void attach(CCNode* parent,CCPoint at,CCSize size,std::function<bool(CCPoint)> begin,Move move,int priority=-525) {
        auto node=new TimelineTouch;
        if (!node->init()) {delete node;return;}
        node->m_begin=std::move(begin);node->m_move=std::move(move);node->m_priority=priority;
        node->setContentSize(size);node->setPosition(at);parent->addChild(node,8);node->release();
    }
};
}
