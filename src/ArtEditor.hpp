#pragma once

#include <Geode/cocos/misc_nodes/CCRenderTexture.h>
#include <Geode/cocos/platform/CCImage.h>
#include "ArtRaster.hpp"

namespace picker::art {
using namespace geode::prelude;
struct Image {
    unsigned w=0,h=0;
    studio::Vec origin,size;
    unsigned originals=0;
    std::vector<unsigned char> rgba;
};

inline std::optional<Image> selection(LevelEditorLayer* layer,std::string& error) {
    if (!layer || layer->m_playbackMode!=PlaybackMode::Not) {error="Deten el playtest antes de capturar.";return {};}
    auto picked=preview::selected(layer,4001);
    if (picked.empty() || picked.size()>4000) {error="Selecciona de 1 a 4.000 objetos visibles.";return {};}
    std::erase_if(picked,[](auto const& item){return !item.object || item.object->isTrigger() || item.object->m_isHide;});
    if (picked.empty()) {error="No hay arte visible en la seleccion.";return {};}
    std::stable_sort(picked.begin(),picked.end(),[](auto const& a,auto const& b){return preview::renderOrder(a)<preview::renderOrder(b);});
    double left=1e9,bottom=1e9,right=-1e9,top=-1e9;
    auto root=CCNode::create();
    unsigned captured=0;
    for (auto const& item:picked) {
        auto b=item.object->boundingBox();
        if (!(b.size.width>0 && b.size.height>0) || !std::isfinite(b.getMinX()+b.getMinY()+b.size.width+b.size.height)) continue;
        auto node=preview::clone(item,layer->m_effectManager);
        if (!typeinfo_cast<CCSprite*>(node)) continue;
        left=std::min(left,double(b.getMinX()));right=std::max(right,double(b.getMaxX()));
        bottom=std::min(bottom,double(b.getMinY()));top=std::max(top,double(b.getMaxY()));
        root->addChild(node,int(captured++));
    }
    if (!captured) {error="Ningun objeto seleccionado se pudo rasterizar.";return {};}
    auto width=std::max(1.,right-left),height=std::max(1.,top-bottom);
    auto pad=std::max(2.,std::max(width,height)*.02);
    left-=pad;bottom-=pad;width+=2*pad;height+=2*pad;
    if (width>100000 || height>100000) {error="La seleccion ocupa un area demasiado grande.";return {};}
    auto scale=std::min(4.,512./std::max(width,height));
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
    image.rgba.assign(pixels->getData(),pixels->getData()+std::size_t(image.w)*image.h*4);
    error.clear();return image;
}

inline std::optional<Image> file(LevelEditorLayer* layer,std::filesystem::path const& path,std::string& error) {
    using namespace picker::props;
    using namespace picker::props::media;
    if (!layer || !layer->m_objectLayer) {error="Abre un nivel antes de importar.";return {};}
    auto bytes=read(path);
    if (!fitsImage(bytes) || gifHeader(bytes)) {error="Elige un archivo PNG o JPEG valido de hasta 2048 x 2048 y 5 MB.";return {};}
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
    Image image;
    auto ratio=std::min(1.,512./std::max(width,height));
    image.w=std::max(1u,unsigned(std::lround(width*ratio)));
    image.h=std::max(1u,unsigned(std::lround(height*ratio)));
    if (!readPixels(factory.value,frame.value,props::media::Tile{0,0,image.w,image.h},image.rgba)) {
        error="No se pudo convertir la imagen a RGBA.";return {};
    }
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

inline studio::Inserted exportNative(LevelEditorLayer* layer,Image const& image,Plan const& plan,bool optimize) {
    if (!layer || layer!=LevelEditorLayer::get() || layer->m_playbackMode!=PlaybackMode::Not ||
        !layer->m_effectManager || !layer->m_levelSettings || !layer->m_levelSettings->m_effectManager)
        return {0,0,"El editor ya no esta disponible."};
    if (plan.tiles.empty() || plan.tiles.size()>1400 || !plan.width || !plan.height)
        return {0,0,"Usa una calidad menor: el limite es de 1.400 piezas."};
    if (optimize && plan.tiles.size()>=image.originals) return {0,0,"Reduce la calidad hasta obtener menos objetos que el original."};
    constexpr int pixelID=917;
    auto pixel=GameObject::createWithKey(pixelID);
    if (!pixel || pixel->getType()==GameObjectType::Solid || pixel->getType()==GameObjectType::Hazard ||
        (!editor::spriteFor(pixel,editor::Part::Base) && !editor::spriteFor(pixel,editor::Part::Detail)))
        return {0,0,"El juego no pudo cargar una pieza decorativa con color."};
    auto dim=pixel->getContentSize();
    if (dim.width<=0 || dim.height<=0) return {0,0,"La pieza de pixel art no esta disponible."};
    auto used=editor::channelUsage(layer);
    auto live=layer->m_effectManager,saved=layer->m_levelSettings->m_effectManager;
    struct Reservation {int id=0;ColorAction* live=nullptr,*saved=nullptr;Color color;};
    std::vector<Reservation> palette;
    for (auto color:plan.colors) {
        auto id=freeChannel(used,1);
        if (!id) return {0,0,"No quedan suficientes canales de color libres."};
        reserve(used,id);
        auto rgb=editor::native(RGB{static_cast<unsigned char>(color.r),static_cast<unsigned char>(color.g),static_cast<unsigned char>(color.b)});
        auto a=ColorAction::create(rgb,false,-1),b=ColorAction::create(rgb,false,-1);
        if (!a || !b) return {0,0,"No se pudieron reservar los colores."};
        palette.push_back({id,a,b,color});
    }
    auto origin=image.origin;
    if (image.originals) origin.x+=image.size.x+36.;
    auto dx=image.size.x/plan.width,dy=image.size.y/plan.height;
    std::string objectString;
    for (auto const& t:plan.tiles) {
        auto center=origin+studio::Vec{dx*(t.x+t.w*.5),dy*(t.y+t.h*.5)};
        auto sx=t.w*dx/dim.width,sy=t.h*dy/dim.height;
        if (sx<.015 || sy<.015 || sx>30 || sy>30 || std::abs(center.x)>1900000 || std::abs(center.y)>1900000)
            return {0,0,"La escala nativa no admite una pieza de ese tamano. Ajusta la calidad."};
        auto channel=palette[t.palette].id;
        objectString+=fmt::format("1,{},2,{:.9g},3,{:.9g},21,{},22,{},128,{:.9g},129,{:.9g};",
            pixelID,center.x,center.y,channel,channel,sx,sy);
    }
    auto result=studio::insertPattern(layer,objectString,static_cast<unsigned>(plan.tiles.size()));
    if (!result.error.empty()) return result;
    for (auto& entry:palette) {
        auto install=[&](GJEffectManager* manager,ColorAction* action) {
            auto c=entry.color;
            editor::installColor(manager,action,entry.id,RGB{static_cast<unsigned char>(c.r),
                static_cast<unsigned char>(c.g),static_cast<unsigned char>(c.b)});
            action->m_currentOpacity=action->m_fromOpacity=action->m_toOpacity=c.a/255.f;
            if (action->m_colorSprite) manager->updateColorAction(action);
        };
        install(live,entry.live);if (saved!=live) install(saved,entry.saved);
    }
    live->calculateBaseActiveColors();
    if (saved!=live) saved->calculateBaseActiveColors();
    for (auto object:studio::selection(layer)) layer->manualUpdateObjectColors(object);
    return result;
}
}
