namespace palette_detail {
using picker::editor::ObjectRecord;

struct Effects {
    float chromaX=0,chromaY=0,pixels=0,bulge=0,pinch=0;
    float gray=0,sepia=0,invert=0,hue=0,blur=0,glitch=0,wave=0,line=0,split=0;
    float radius=.47f,x=.5f,y=.5f,time=0;
};

inline bool shaderId(int id) {
    return id>=2904 && id<=2924 && id!=2906 && id!=2908 && id!=2918;
}

class Surface final : public CCSprite {
    Ref<CCRenderTexture> m_target;
    Ref<CCGLProgram> m_effect;
    std::array<GLint,8> m_uniforms{};
    float m_u=1,m_v=1;
    int m_w=0,m_h=0;
    Effects m_values{};

    static CCGLProgram* makeProgram() {
        constexpr auto vertex=R"(
attribute vec4 a_position;
attribute vec2 a_texCoord;
varying vec2 v_uv;
void main() {
    gl_Position=CC_MVPMatrix*a_position;
    v_uv=a_texCoord;
}
)";
        constexpr auto fragment=R"(
#ifdef GL_ES
precision mediump float;
#endif
varying vec2 v_uv;
uniform vec2 u_extent;
uniform vec2 u_size;
uniform vec4 u_color;
uniform vec4 u_lens;
uniform vec4 u_distort;
uniform vec4 u_filters;
uniform vec4 u_pos;
uniform vec4 u_extra;
vec3 rgb(vec2 p) {
    return texture2D(CC_Texture0,clamp(p,0.001,0.999)*u_extent).rgb;
}
void main() {
    vec2 p=v_uv/u_extent;
    float aspect=u_size.x/u_size.y;
    vec2 d=p-u_pos.xy;
    float r=length(d*vec2(aspect,1.0));
    float inside=max(0.0,1.0-r/max(0.08,u_pos.z));
    p=u_pos.xy+d*(1.0+u_lens.z*inside*inside-u_lens.w*inside);
    p+=normalize(d+vec2(0.00001))*sin(26.0*r-9.0*u_pos.w)*u_distort.y*0.034*exp(-2.5*r);
    p.x+=u_distort.z*sin((p.y-u_pos.w*0.22)*25.0)*0.025;
    float band=floor(p.y*(14.0+35.0*u_distort.x));
    p.x+=u_distort.x*(fract(sin(band*2.12+floor(u_pos.w*18.0))*4375.41)-0.5)*0.12;
    if (u_extra.x>1.0) p.x=fract(p.x*u_extra.x);
    if (u_extra.y>1.0) p.y=fract(p.y*u_extra.y);
    if (u_filters.x>1.0) p=(floor(p*u_size/u_filters.x)+0.5)*u_filters.x/u_size;
    vec3 c=rgb(p);
    vec2 blur=u_filters.y*normalize(d+vec2(0.001))*0.022;
    if (u_filters.y>0.001) c=c*0.40+(rgb(p+blur)+rgb(p-blur))*0.30;
    vec2 ch=u_lens.xy*vec2(0.032,0.052);
    if (abs(ch.x)+abs(ch.y)>0.0001) c=vec3(rgb(p+ch).r,c.g,rgb(p-ch).b);
    c=mix(c,c*vec3(0.93,0.96,1.0),u_distort.w*inside*0.6);
    float lum=dot(c,vec3(0.299,0.587,0.114));
    vec3 s=vec3(dot(c,vec3(0.393,0.769,0.189)),dot(c,vec3(0.349,0.686,0.168)),
        dot(c,vec3(0.272,0.534,0.131)));
    c=mix(c,vec3(lum),u_color.x);
    c=mix(c,s,u_color.y);
    c=mix(c,vec3(1.0)-c,u_color.z);
    vec3 axis=vec3(0.57735027);
    c=c*cos(u_color.w)+cross(axis,c)*sin(u_color.w)+axis*dot(axis,c)*(1.0-cos(u_color.w));
    c=mix(c,c*u_filters.z,u_filters.w);
    gl_FragColor=vec4(clamp(c,0.0,1.0),1.0);
}
)";
        auto shader=new CCGLProgram;
        if (!shader->initWithVertexShaderByteArray(vertex,fragment)) {shader->release();return nullptr;}
        shader->addAttribute(kCCAttributeNamePosition,kCCVertexAttrib_Position);
        shader->addAttribute(kCCAttributeNameTexCoord,kCCVertexAttrib_TexCoords);
        if (!shader->link()) {shader->release();return nullptr;}
        shader->updateUniforms();shader->autorelease();return shader;
    }
    bool init(int w,int h,bool fx) {
        m_target=CCRenderTexture::create(w,h);
        auto base=m_target?m_target->getSprite():nullptr;
        auto texture=base?base->getTexture():nullptr;
        if (!texture || !initWithTexture(texture,base->getTextureRect())) return false;
        m_w=w;m_h=h;
        // RobTop's render target can flip its stock sprite through its node scale.
        // Copying only its flip flag loses that transform on the independent sprite.
        setFlipY(base->isFlipY()!=(base->getScaleY()<0.f));
        m_u=std::clamp(texture->getMaxS(),.001f,1.f);
        m_v=std::clamp(texture->getMaxT(),.001f,1.f);
        if (fx) if (auto p=makeProgram()) {
            m_effect=p;setShaderProgram(p);
            constexpr std::array names{"u_extent","u_size","u_color","u_lens","u_distort","u_filters","u_pos","u_extra"};
            for (std::size_t i=0;i<names.size();++i) m_uniforms[i]=p->getUniformLocationForName(names[i]);
        }
        return true;
    }
public:
    static Surface* create(int w,int h,bool shader) {
        auto s=new Surface;
        if (!s->init(w,h,shader)) {delete s;return nullptr;}
        s->autorelease();return s;
    }
    bool supportsEffects() const {return bool(m_effect);}
    void render(CCNode* root,ccColor3B background,Effects const& values) {
        if (!m_target || !root) return;
        m_values=values;
        m_target->beginWithClear(background.r/255.f,background.g/255.f,background.b/255.f,1.f);
        root->visit();
        m_target->end();
    }
    void draw() override {
        if (auto p=m_effect.data()) {
            auto const& f=m_values;
            p->use();
            p->setUniformLocationWith2f(m_uniforms[0],m_u,m_v);
            p->setUniformLocationWith2f(m_uniforms[1],float(m_w),float(m_h));
            p->setUniformLocationWith4f(m_uniforms[2],f.gray,f.sepia,f.invert,f.hue);
            p->setUniformLocationWith4f(m_uniforms[3],f.chromaX,f.chromaY,f.bulge,f.pinch);
            p->setUniformLocationWith4f(m_uniforms[4],f.glitch,f.wave,f.line,0);
            p->setUniformLocationWith4f(m_uniforms[5],f.pixels,f.blur,1,0);
            p->setUniformLocationWith4f(m_uniforms[6],f.x,f.y,f.radius,f.time);
            p->setUniformLocationWith4f(m_uniforms[7],f.split,1,0,0);
        }
        CCSprite::draw();
    }
};

inline CCParticleSystemQuad* emitter(std::string_view raw,int budget) {
    if (raw.empty() || raw.size()>2500 || budget<=0 ||
        raw.find_first_not_of("0123456789.a+-eE")!=raw.npos) return nullptr;
    cocos2d::ParticleStruct model{};
    try {
        GameToolbox::particleStringToStruct(std::string(raw),model);
    } catch (...) {return nullptr;}
    if (model.TotalParticles<=0) return nullptr;
    auto limited=[](float v,float lower,float upper,float fallback) {
        return std::isfinite(v)?std::clamp(v,lower,upper):fallback;
    };
    model.TotalParticles=std::clamp(model.TotalParticles,1,std::min(budget,100));
    model.Life=limited(model.Life,.05f,14.f,1.f);
    model.LifeVar=limited(model.LifeVar,0.f,model.Life-.01f,0.f);
    model.Duration=limited(model.Duration,-1.f,120.f,-1.f);
    model.EmissionRate=std::clamp(model.EmissionRate,0,210);
    model.StartSize=std::clamp(model.StartSize,0,480);model.EndSize=std::clamp(model.EndSize,0,480);
    model.StartSizeVar=std::clamp(model.StartSizeVar,0,480);model.EndSizeVar=std::clamp(model.EndSizeVar,0,480);
    model.EmitterMode=std::clamp(model.EmitterMode,0,1);
    model.PositionType=std::clamp(model.PositionType,0,2);
    auto cache=CCSpriteFrameCache::sharedSpriteFrameCache();
    auto name=fmt::format("particle_{:02d}_001.png",std::clamp(model.customParticleIdx,0,999));
    auto frame=cache->spriteFrameByName(name.c_str());
    if (!frame && model.sFrame.starts_with("particle_") && model.sFrame.ends_with("_001.png")) {
        name=model.sFrame;
        frame=cache->spriteFrameByName(name.c_str());
    }
    if (!frame || !frame->getTexture()) return nullptr;
    model.sFrame=name;
    auto result=GameToolbox::particleFromStruct(model,nullptr,false);
    if (result) {
        // The atlas crop, not the particle system's built-in square, is authoritative.
        result->setTextureWithRect(frame->getTexture(),frame->getRect());
        result->unscheduleUpdate();
        return result;
    }
    return nullptr;
}

struct Animation {
    std::vector<CCSpriteFrame*> main,accent;
    float frameTime=.08f,rotation=0.f;
    int fixed=-1;
    float phase=0;
    bool active() const {return main.size()>1 || accent.size()>1 || std::abs(rotation)>.001f;}
};

inline std::vector<CCSpriteFrame*> animationFrames(CCDictionary* table,int id,int count) {
    std::vector<CCSpriteFrame*> frames;
    auto source=table?table->objectForKey(id):nullptr;
    auto cache=CCSpriteFrameCache::sharedSpriteFrameCache();
    if (auto array=typeinfo_cast<CCArray*>(source)) {
        auto n=std::min(array->count(),240u);frames.reserve(n);
        for (unsigned i=0;i<n;++i) {
            auto item=array->objectAtIndex(i);
            auto frame=typeinfo_cast<CCSpriteFrame*>(item);
            if (!frame) if (auto name=typeinfo_cast<CCString*>(item)) frame=cache->spriteFrameByName(name->getCString());
            frames.push_back(frame);
        }
    } else if (auto name=typeinfo_cast<CCString*>(source)) {
        std::string pattern=name->getCString();
        auto index=pattern.find("%02d");std::size_t digits=4;
        if (index==pattern.npos) {index=pattern.find("%d");digits=2;}
        if (index==pattern.npos) return frames;
        frames.reserve(count);
        for (int i=0;i<count;++i) {
            auto key=pattern;
            key.replace(index,digits,digits==4?fmt::format("{:02}",i+1):std::to_string(i+1));
            frames.push_back(cache->spriteFrameByName(key.c_str()));
        }
    }
    if (std::ranges::none_of(frames,[](auto f){return f!=nullptr;})) frames.clear();
    return frames;
}
}
