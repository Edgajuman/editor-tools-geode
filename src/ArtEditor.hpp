#pragma once

#include <Geode/cocos/misc_nodes/CCRenderTexture.h>
#include <Geode/cocos/platform/CCImage.h>
#include "ArtRaster.hpp"
#include "EditorOptimize.hpp"
#include "EditorPreview.hpp"
#include <bit>
#include <map>
#include <set>

namespace picker::art {
using namespace geode::prelude;
struct Image {
    unsigned w=0,h=0;
    studio::Vec origin,size;
    unsigned originals=0;
    std::vector<unsigned char> rgba;
    std::vector<unsigned char> traceRgba;
    std::vector<editor::ObjectRecord> preservedLights;
    auto const& tracePixels() const {return traceRgba.empty()?rgba:traceRgba;}
    static constexpr int grid=96;
    std::vector<int> layers;
};
struct ExportOptions {bool hsv=false; int layers=0;};
inline int artLayer(Image const& image,ExportOptions options,unsigned palette,double x,double y) {
    if (options.layers==1) return int(palette)+1;
    if (options.layers==2 && image.layers.size()==Image::grid*Image::grid) {
        auto cell=[](double v){return std::clamp(int(v*Image::grid),0,Image::grid-1);};
        return std::max(0,image.layers[cell(y)*Image::grid+cell(x)]);
    }
    return 0;
}
inline void artHSV(GameObject* obj,RGB color) {
    auto hsv=picker::toHSV(color);
    if (hsv.h>180.f) hsv.h-=360.f;
    for (auto sprite:{obj->m_baseColor,obj->m_detailColor})
        if (sprite) sprite->m_hsv=cchsv(hsv.h,hsv.s,hsv.v,true,false);
    obj->updateHSVState();obj->m_isDirty=true;
}
struct Library {
    std::optional<Mask> fill;
    std::vector<Mask> shapes;
    Mask const* find(int key) const {
        auto it=std::ranges::find(shapes,key,&Mask::key);
        return it==shapes.end()?nullptr:&*it;
    }
};
inline Library buildLibrary() {
    Library out;
    auto toolbox=ObjectToolbox::sharedState();
    if (!toolbox) return out;
    editor::SpriteShapes shapes;
    // Known shape/pixel-art families only. The atlas and object type are
    // verified at run time; a missing texture never becomes a fatal error.
    constexpr std::array candidates{3627,3638,916,917,1964,1965,1966,1967,1968,1969,1970,1971,
        1972,1973,1974,1975,1976,1977,1978,1979,1980,1981,1982,1983,1984,1985,
        3621,3637,3628,3622,3623,3624,3625,3626,3629,3630,3631,3632,3633,3634,3635,3636,
        3355,3399,3400,3092,211,
        50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,
        85,86,87,236,503,504,505,1009,1010,1011,1012,1013,1019,1020,1021,
        3620,3639,3640,3641,3642,3643,3644,3645,3646,3647,3648,3649};
    for (auto key:candidates) {
        auto name=toolbox->intKeyToFrame(key);
        if (!name || !*name || !CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name)) continue;
        auto object=GameObject::createWithKey(key);
        if (!object) continue;
        object->firstSetup();object->customSetup();
        if (object->isTrigger() || object->getType()!=GameObjectType::Decoration) continue;
        object->addColorSprite(std::string(name));
        object->setupCustomSprites(std::string(name));
        if (!object->m_baseColor && !object->m_detailColor) continue;
        auto sprite=object;
        auto shape=shapes.inspect(sprite);
        if (!shape || !shape->simpleInk) continue;
        static_assert(opt::Silhouette::resolution==maskSize);
        auto size=object->getContentSize();
        if (!(size.width>=1 && size.height>=1)) continue;
        Mask item{key,size.width,size.height,shape->rows};
        unsigned fill=0;
        for (auto bits:item.rows) fill+=std::popcount(bits);
        if (fill==maskSize*maskSize) {
            if (!out.fill || size.width*size.height<out.fill->width*out.fill->height) out.fill=item;
        } else if (fill>=28 && fill<maskSize*maskSize-14 &&
            std::ranges::none_of(out.shapes,[&](Mask const& mask){return mask.rows==item.rows;})) out.shapes.push_back(item);
    }
    if (!out.fill) {
        // Some stock colorable sprites are loaded into a non-readable atlas.
        // Use the game-registered square initialized like a native placement.
        for (auto key:{3627,3638,1964,917}) {
            auto frame=toolbox->intKeyToFrame(key);
            if (!frame || !*frame || !CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(frame)) continue;
            auto object=GameObject::createWithKey(key);
            if (!object) continue;
            object->firstSetup();object->customSetup();
            if (object->isTrigger() || object->getType()!=GameObjectType::Decoration) continue;
            object->addColorSprite(std::string(frame));
            object->setupCustomSprites(std::string(frame));
            auto size=object->getContentSize();
            if (size.width<=0 || size.height<=0 || (!object->m_baseColor && !object->m_detailColor)) continue;
            Mask m{key,size.width,size.height,{}};
            m.rows.fill((1u<<maskSize)-1u);out.fill=m;break;
        }
    }
    return out;
}

inline bool reusableLight(GameObject* object) {
    constexpr std::array ids{1009,1010,1011,1012,1013,1019,1020,1021,
        1291,1292,1293,1754,1758,1759,1760,1761,1762,1763,1886,1887,1888};
    return object && object->getType()==GameObjectType::Decoration &&
        std::ranges::find(ids,object->m_objectID)!=ids.end();
}
inline std::optional<Image> selection(LevelEditorLayer* layer,std::string& error,unsigned maxPixels=1536,bool preserveLights=false) {
    if (!layer || layer->m_playbackMode!=PlaybackMode::Not) {error="Deten el playtest antes de capturar.";return {};}
    auto picked=preview::selected(layer,std::numeric_limits<unsigned>::max());
    if (picked.empty()) {error="Selecciona los objetos visibles que quieras capturar.";return {};}
    std::erase_if(picked,[](auto const& item){return !item.object || item.object->isTrigger() || item.object->m_isHide;});
    if (picked.empty()) {error="No hay arte visible en la seleccion.";return {};}
    auto ui=layer->m_editorUI;
    auto selected=CCArray::create();
    if (!selected) {error="No se pudo guardar la seleccion del editor.";return {};}
    if (auto current=ui->getSelectedObjects()) selected->addObjectsFromArray(current);
    struct SelectionRestore {
        LevelEditorLayer* layer;
        CCArray* selected;
        ~SelectionRestore() {
            if (!layer || !layer->m_editorUI) return;
            auto editor=layer->m_editorUI;
            editor->deselectAll();
            if (selected && selected->count()) editor->selectObjects(selected,true);
            for (unsigned i=0;selected && i<selected->count();++i)
                if (auto object=typeinfo_cast<GameObject*>(selected->objectAtIndex(i))) layer->manualUpdateObjectColors(object);
        }
    } restore{layer,selected};
    ui->resetSelectedObjectsColor();
    ui->deselectAll();
    for (auto const& item:picked) layer->manualUpdateObjectColors(item.object);
    std::stable_sort(picked.begin(),picked.end(),[](auto const& a,auto const& b){return preview::renderOrder(a)<preview::renderOrder(b);});
    double left=1e9,bottom=1e9,right=-1e9,top=-1e9;
    auto root=CCNode::create();
    std::vector<CCNode*> lightNodes;
    std::vector<editor::ObjectRecord> lights;
    std::vector<std::pair<CCRect,int>> layerBoxes;
    unsigned captured=0;
    for (auto const& item:picked) {
        auto b=item.object->boundingBox();
        if (!(b.size.width>0 && b.size.height>0) || !std::isfinite(b.getMinX()+b.getMinY()+b.size.width+b.size.height)) continue;
        auto node=preview::clone(item,layer->m_effectManager,true);
        if (!typeinfo_cast<CCSprite*>(node)) continue;
        left=std::min(left,double(b.getMinX()));right=std::max(right,double(b.getMaxX()));
        bottom=std::min(bottom,double(b.getMinY()));top=std::max(top,double(b.getMaxY()));
        root->addChild(node,int(captured++));
        if (preserveLights && reusableLight(item.object)) {
            auto str=item.object->getSaveString(layer);
            editor::ObjectRecord record(std::string_view(str.c_str(),str.size()));
            if (record.valid() && record.number(2) && record.number(3)) {
                lights.push_back(std::move(record));lightNodes.push_back(node);
            }
        }
        layerBoxes.emplace_back(b,int(item.object->m_editorLayer));
    }
    if (!captured) {error="Ningun objeto seleccionado se pudo rasterizar.";return {};}
    auto width=std::max(1.,right-left),height=std::max(1.,top-bottom);
    auto pad=std::max(2.,std::max(width,height)*.02);
    left-=pad;bottom-=pad;width+=2*pad;height+=2*pad;
    if (width>100000 || height>100000) {error="La seleccion ocupa un area demasiado grande.";return {};}
    auto scale=std::min(5.,double(std::clamp(maxPixels,64u,1536u))/std::max(width,height));
    auto w=std::max(1,int(std::ceil(width*scale))),h=std::max(1,int(std::ceil(height*scale)));
    auto target=CCRenderTexture::create(w,h,kCCTexture2DPixelFormat_RGBA8888);
    if (!target) {error="No se pudo crear la captura transparente.";return {};}
    root->setPosition({float(-left*scale),float(-bottom*scale)});root->setScale(float(scale));
    auto scissor=glIsEnabled(GL_SCISSOR_TEST);
    if (scissor) glDisable(GL_SCISSOR_TEST);
    target->beginWithClear(0.f,0.f,0.f,0.f);
    root->visit();
    target->end();
    auto pixels=std::unique_ptr<CCImage>(target->newCCImage(false));
    if (scissor) glEnable(GL_SCISSOR_TEST);
    if (!pixels || !pixels->getData() || !pixels->hasAlpha()) {
        error="No se pudo leer el lienzo transparente.";return {};
    }
    Image image;
    image.w=pixels->getWidth();image.h=pixels->getHeight();
    if (!image.w || !image.h || image.w>4096 || image.h>4096) {error="La captura excede el tamano compatible.";return {};}
    image.origin={left,bottom};image.size={w/scale,h/scale};image.originals=captured;
    // Approximate source ownership from topmost captured bounds; composited pixels
    // cannot preserve exact layer ownership where sprites overlap or blend.
    image.layers.assign(Image::grid*Image::grid,-1);
    auto position=[](double v){return std::clamp(int(v*Image::grid),0,Image::grid-1);};
    for (auto const& [b,index]:layerBoxes) {
        for (int y=position((b.getMinY()-bottom)/image.size.y);y<=position((b.getMaxY()-bottom)/image.size.y);++y)
            std::fill_n(image.layers.begin()+y*Image::grid+position((b.getMinX()-left)/image.size.x),
                position((b.getMaxX()-left)/image.size.x)-position((b.getMinX()-left)/image.size.x)+1,index);
    }
    image.rgba.assign(pixels->getData(),pixels->getData()+std::size_t(image.w)*image.h*4);
    if (!lights.empty() && lights.size()<captured) {
        for (auto node:lightNodes) node->setVisible(false);
        if (scissor) glDisable(GL_SCISSOR_TEST);
        target->beginWithClear(0.f,0.f,0.f,0.f);
        root->visit();target->end();
        auto base=std::unique_ptr<CCImage>(target->newCCImage(false));
        if (scissor) glEnable(GL_SCISSOR_TEST);
        if (base && base->getData() && base->hasAlpha() && base->getWidth()==image.w && base->getHeight()==image.h) {
            image.preservedLights=std::move(lights);
            image.traceRgba.assign(base->getData(),base->getData()+std::size_t(image.w)*image.h*4);
        }
    }
    error.clear();return image;
}

inline std::string lightCopy(editor::ObjectRecord const& source,double xOffset) {
    return source.copyAt(source.number(2).value_or(0.)+xOffset,source.number(3).value_or(0.),
        source.number(6).value_or(0.),false);
}

inline std::optional<Image> file(LevelEditorLayer* layer,std::filesystem::path const& path,std::string& error) {
    using namespace picker::props;
    using namespace picker::props::media;
    if (!layer || !layer->m_objectLayer) {error="Abre un nivel antes de importar.";return {};}
    auto bytes=read(path);
    if (!fitsImage(bytes) || gifHeader(bytes)) {error="Elige un archivo PNG o JPEG valido de hasta 2048 x 2048 y 5 MB.";return {};}
    Image image;
#if defined(_WIN32)
    Apartment apartment;
    if (FAILED(apartment.status) && apartment.status!=RPC_E_CHANGED_MODE) return {};
    Com<IWICImagingFactory> factory;
    Com<IWICStream> stream;
    Com<IWICBitmapDecoder> decoder;
    Com<IWICBitmapFrameDecode> frame;
    UINT width=0,height=0;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,__uuidof(IWICImagingFactory),
        reinterpret_cast<void**>(factory.put()))) ||
        FAILED(factory->CreateStream(stream.put())) ||
        FAILED(stream->InitializeFromMemory(bytes.data(),DWORD(bytes.size()))) ||
        FAILED(factory->CreateDecoderFromStream(stream.value,nullptr,WICDecodeMetadataCacheOnLoad,decoder.put())) ||
        FAILED(decoder->GetFrame(0,frame.put())) || FAILED(frame->GetSize(&width,&height)) ||
        !dimensionsOK(width,height)) {error="Windows no pudo leer esta imagen.";return {};}
    image.w=width;image.h=height;
    if (!readPixels(factory.value,frame.value,props::media::Tile{0,0,image.w,image.h},image.rgba)) {
        error="No se pudo convertir la imagen a RGBA.";return {};
    }
#else
    if (!decodeStill(bytes,image.w,image.h,image.rgba)) {error="Android no pudo leer los datos de la imagen.";return {};}
#endif
    auto row=std::size_t(image.w)*4;
    for (unsigned y=0;y<image.h/2;++y) {
        auto top=image.rgba.begin()+y*row;
        std::swap_ranges(top,top+row,image.rgba.begin()+(image.h-y-1)*row);
    }
    for (std::size_t i=0;i<image.rgba.size();i+=4) for (unsigned c=0;c<3;++c)
        image.rgba[i+c]=static_cast<unsigned char>((unsigned(image.rgba[i+c])*image.rgba[i+3]+127)/255);
    auto win=CCDirector::sharedDirector()->getWinSize();
    auto point=layer->m_objectLayer->convertToNodeSpace({win.width*.5f,win.height*.55f});
    auto visible=240./std::max(image.w,image.h);
    image.size={image.w*visible,image.h*visible};image.origin={point.x-image.size.x*.5,point.y-image.size.y*.5};
    error.clear();return image;
}

inline double nativeArtScale(Image const& image,Plan const& plan,Library const& library) {
    if (!plan.width || !plan.height || !library.fill) return 1.;
    // Native sprites have a minimum reliable size. At extreme resolutions,
    // enlarge the entire import uniformly instead of dropping tiny details.
    return std::max({1.,.016*library.fill->width*plan.width/image.size.x,
        .016*library.fill->height*plan.height/image.size.y});
}

inline studio::Inserted exportNative(LevelEditorLayer* layer,Image const& image,Plan const& plan,Library const& library,bool optimize,ExportOptions options={}) {
    if (!layer || layer!=LevelEditorLayer::get() || layer->m_playbackMode!=PlaybackMode::Not ||
        !layer->m_effectManager || !layer->m_levelSettings || !layer->m_levelSettings->m_effectManager)
        return {0,0,"El editor ya no esta disponible."};
    if (!plan.pieces() || !plan.width || !plan.height)
        return {0,0,"No hay piezas visibles que generar."};
    if (optimize && plan.pieces()+image.preservedLights.size()>=image.originals) return {0,0,"No se encontraron ahorros con este detalle."};
    if (!plan.tiles.empty() && !library.fill) return {0,0,"No se pudo cargar ningun relleno decorativo del atlas de este juego."};
    auto used=editor::channelUsage(layer);
    auto live=layer->m_effectManager,saved=layer->m_levelSettings->m_effectManager;
    struct Reservation {int id=0;ColorAction* live=nullptr,*saved=nullptr;Color color;};
    std::vector<Reservation> palette;
    std::map<int,Reservation> byAlpha;
    for (auto color:plan.colors) {
        if (options.hsv) {
            if (auto it=byAlpha.find(color.a);it!=byAlpha.end()) {palette.push_back(it->second);continue;}
            color.r=color.g=color.b=255;
        }
        auto id=freeChannel(used,1);
        if (!id) return {0,0,"No quedan suficientes canales de color libres."};
        reserve(used,id);
        auto rgb=editor::native(RGB{static_cast<unsigned char>(color.r),static_cast<unsigned char>(color.g),static_cast<unsigned char>(color.b)});
        auto a=ColorAction::create(rgb,false,-1),b=ColorAction::create(rgb,false,-1);
        if (!a || !b) return {0,0,"No se pudieron reservar los colores."};
        palette.push_back({id,a,b,color});
        if (options.hsv) byAlpha.emplace(color.a,palette.back());
    }
    auto origin=image.origin;
    if (image.originals) origin.x+=image.size.x+36.;
    auto scale=optimize?1.:nativeArtScale(image,plan,library);
    auto dx=image.size.x*scale/plan.width,dy=image.size.y*scale/plan.height;
    auto all=Ref<CCArray>(CCArray::create());
    if (!all) return {0,0,"No se pudo preparar la importación."};
    std::string objectString;
    std::vector<unsigned> orderedColors;
    unsigned pending=0;
    auto flush=[&]() {
        if (!pending) return true;
        auto created=layer->createObjectsFromString(studio::NativeString(objectString.c_str()),true,true);
        if (created) all->addObjectsFromArray(created);
        if (!created || created->count()!=pending) return false;
        pending=0;objectString.clear();return true;
    };
    auto abort=[&](char const* reason) {
        studio::rollback(layer,all.data());return studio::Inserted{0,0,reason};
    };
    auto append=[&](Mask const& shape,unsigned color,double x,double y,double w,double h,double angle) {
        auto center=origin+studio::Vec{dx*x,dy*y};
        auto sx=w*dx/shape.width,sy=h*dy/shape.height;
        if (sx<.015 || sy<.015 || sx>30 || sy>30 || std::abs(center.x)>1900000 || std::abs(center.y)>1900000)
            return false;
        auto channel=palette[color].id;
        objectString+=fmt::format("1,{},2,{:.9g},3,{:.9g},6,{:.8g},20,{},21,{},22,{},128,{:.9g},129,{:.9g};",
            shape.key,center.x,center.y,angle,artLayer(image,options,color,x/plan.width,y/plan.height),channel,channel,sx,sy);
        orderedColors.push_back(color);
        ++pending;return pending<384 || flush();
    };
    for (auto const& t:plan.tiles) {
        auto overlap=plan.colors[t.palette].a==255?.035:0.;
        if (!append(*library.fill,t.palette,t.x+t.w*.5,t.y+t.h*.5,t.w+overlap,t.h+overlap,0.))
            return abort("El juego no pudo crear una pieza de relleno (escala o límite del nivel). No se importó el arte.");
    }
    for (auto const& shape:plan.shapes) {
        auto native=library.find(shape.key);
        if (!native || !append(*native,shape.palette,shape.x,shape.y,shape.w,shape.h,shape.angle))
            return abort("No se pudo reconstruir una silueta con esa escala. No se importó el arte.");
    }
    for (auto const& light:image.preservedLights) {
        auto copy=lightCopy(light,origin.x-image.origin.x);
        if (copy.empty()) return abort("No se pudo colocar un brillo nativo.");
        objectString+=copy;
        if (++pending>=384 && !flush()) return abort("No se pudieron copiar todos los brillos.");
    }
    if (!flush()) return abort("El juego no aceptó todas las piezas. No se importó el arte.");
    auto undo=UndoObject::createWithArray(all.data(),UndoCommand::Paste);
    if (!undo) return abort("No se pudo preparar Deshacer. No se importó el arte.");
    studio::linkFreshDecoration(layer,all.data());
    layer->addToUndoList(undo,false);layer->recreateGroups();layer->dirtifyTriggers();
    std::set<int> installed;
    for (auto& entry:palette) {
        if (!installed.insert(entry.id).second) continue;
        auto install=[&](GJEffectManager* manager,ColorAction* action) {
            auto c=entry.color;
            editor::installColor(manager,action,entry.id,RGB{static_cast<unsigned char>(c.r),
                static_cast<unsigned char>(c.g),static_cast<unsigned char>(c.b)});
            action->m_fromColor=action->m_toColor=action->m_color;
            action->m_currentOpacity=action->m_fromOpacity=action->m_toOpacity=c.a/255.f;
            if (action->m_colorSprite) manager->updateColorAction(action);
        };
        install(live,entry.live);if (saved!=live) install(saved,entry.saved);
    }
    live->calculateBaseActiveColors();
    if (saved!=live) saved->calculateBaseActiveColors();
    auto ui=layer->m_editorUI;
    ui->deselectAll();
    for (unsigned i=0;i<all->count();++i) {
        auto obj=static_cast<GameObject*>(all->objectAtIndex(i));
        if (options.hsv && i<orderedColors.size()) {
            auto c=plan.colors[orderedColors[i]];
            artHSV(obj,{static_cast<unsigned char>(c.r),static_cast<unsigned char>(c.g),static_cast<unsigned char>(c.b)});
        }
        layer->manualUpdateObjectColors(obj);
    }
    return {all->count(),0,{}};
}
}
