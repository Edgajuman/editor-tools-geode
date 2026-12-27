#pragma once

#include "ArtEditor.hpp"
#include "EditorColor.hpp"
#include "NativeTimeline.hpp"
#include "vendor/paim/svg/services/GifArtVectorizer.hpp"
#include "vendor/paim/svg/services/GifPrimitiveSerializer.hpp"
#include "vendor/paim/svg/services/GifSvgImporter.hpp"
#include <numbers>

namespace picker::art::vector {
using namespace geode::prelude;

inline void recoverSourceColors(paimon::gifimport::ImportPlan& plan,Image const& image) {
    auto const& pixels=image.tracePixels();
    if (!image.w || !image.h || plan.width<=0 || plan.height<=0 || pixels.size()!=std::size_t(image.w)*image.h*4) return;
    struct Bin {unsigned hits=0;std::uint64_t r=0,g=0,b=0;};
    std::vector<std::map<unsigned,Bin>> samples(plan.palette.size());
    auto coord=[](double v,unsigned size){return static_cast<unsigned>(std::clamp(v,0.,double(size-1)));};
    for (auto const& piece:plan.staticObjects) {
        if (piece.color>=plan.palette.size() || !std::isfinite(piece.x+piece.y+piece.width+piece.height+piece.rotation)) continue;
        auto a=piece.rotation*std::numbers::pi/180.,c=std::cos(a),s=std::sin(a);
        auto& votes=samples[piece.color];
        for (auto u:{-.24,0.,.24}) for (auto v:{-.24,0.,.24}) {
            auto x=piece.x+u*piece.width*c-v*piece.height*s;
            auto y=piece.y+u*piece.width*s+v*piece.height*c;
            if (x<0 || y<0 || x>=plan.width || y>=plan.height) continue;
            auto col=coord(x*image.w/plan.width,image.w);
            auto row=image.h-1-coord(y*image.h/plan.height,image.h);
            auto pixel=pixels.data()+(std::size_t(row)*image.w+col)*4;
            if (pixel[3]<128) continue;
            auto recover=[&](unsigned k){return std::min(255u,(unsigned(pixel[k])*255u+pixel[3]/2)/pixel[3]);};
            auto r=recover(0),g=recover(1),b=recover(2);
            unsigned bucket=(r>>3)*1024+(g>>3)*32+(b>>3);
            auto& bin=votes[bucket];++bin.hits;bin.r+=r;bin.g+=g;bin.b+=b;
        }
    }
    for (unsigned i=0;i<samples.size();++i) {
        auto& target=plan.palette[i];
        auto const prior=RGB{target.r,target.g,target.b};
        double best=0.,runner=0.;
        unsigned votes=0;
        RGB chosen=prior;
        for (auto const& [_,bin]:samples[i]) {
            auto rgb=RGB{static_cast<unsigned char>((bin.r+bin.hits/2)/bin.hits),
                static_cast<unsigned char>((bin.g+bin.hits/2)/bin.hits),static_cast<unsigned char>((bin.b+bin.hits/2)/bin.hits)};
            // Vote by local source color. Favor proximity when a primitive overlaps
            // two different regions or an antialiased border.
            auto score=bin.hits/(1.+picker::error(prior,rgb)/12000.);
            if (score>best) {runner=best;best=score;chosen=rgb;votes=bin.hits;}
            else runner=std::max(runner,score);
        }
        if (votes>=3 && picker::error(prior,chosen)<2400 && (best>=runner*1.12 || picker::error(prior,chosen)<900)) {
            target.r=chosen.r;target.g=chosen.g;target.b=chosen.b;
        }
    }
}

inline Preview preview(paimon::gifimport::ImportPlan const& plan) {
    Preview result;
    if (plan.width<=0 || plan.height<=0 || plan.width>680 || plan.height>680) return result;
    auto pixels=paimon::gifimport::renderPlanFrame(plan,0,1,true);
    if (pixels.size()!=std::size_t(plan.width)*plan.height*4) return result;
    result.w=static_cast<unsigned>(plan.width);
    result.h=static_cast<unsigned>(plan.height);
    result.rgba=std::move(pixels);
    return result;
}

inline studio::Inserted exportNative(LevelEditorLayer* layer,Image const& image,
    paimon::gifimport::ImportPlan const& plan,ExportOptions options={}) {
    using namespace paimon::gifimport;
    if (!layer || layer!=LevelEditorLayer::get() || layer->m_playbackMode!=PlaybackMode::Not ||
        !layer->m_effectManager || !layer->m_levelSettings || !layer->m_levelSettings->m_effectManager)
        return {0,0,"El editor ya no esta disponible."};
    if (plan.width<=0 || plan.height<=0 || plan.palette.empty() || plan.staticObjects.empty())
        return {0,0,"El trazado SVG no contiene formas estaticas que insertar."};
    auto shapes=defaultShapes();
    for (auto& shape:shapes) shape.zLayer=static_cast<int>(ZLayer::B1);
    auto used=editor::channelUsage(layer);
    auto live=layer->m_effectManager;
    auto saved=layer->m_levelSettings->m_effectManager;
    struct Channel { int id=0; RGB color{}; float opacity=1.f; ColorAction* a=nullptr; ColorAction* b=nullptr; };
    std::vector<Channel> channels;
    std::map<int,Channel> byAlpha;
    channels.reserve(plan.palette.size());
    for (std::size_t i=0;i<plan.palette.size();++i) {
        float opacity=i<plan.paletteOpacities.size()?std::clamp(plan.paletteOpacities[i],0.f,1.f):
            (static_cast<int>(i)==plan.transparentPaletteIndex?0.f:1.f);
        auto alpha=int(std::lround(opacity*255));
        if (options.hsv) if (auto it=byAlpha.find(alpha);it!=byAlpha.end()) {channels.push_back(it->second);continue;}
        auto id=freeChannel(used,layer->getNextColorChannel());
        if (!id) return {0,0,"No quedan suficientes canales de color libres."};
        reserve(used,id);
        auto const& c=plan.palette[i];
        ccColor3B color=options.hsv?ccc3(255,255,255):ccc3(c.r,c.g,c.b);
        auto a=ColorAction::create(color,false,-1);
        auto b=live==saved?a:ColorAction::create(color,false,-1);
        if (!a || !b) return {0,0,"No se pudo preparar la paleta nativa."};
        channels.push_back({id,RGB{color.r,color.g,color.b},opacity,a,b});
        if (options.hsv) byAlpha.emplace(alpha,channels.back());
    }

    float const pixelSize=std::min(image.size.x/plan.width,image.size.y/plan.height);
    if (!std::isfinite(pixelSize) || pixelSize<=0.f || pixelSize>10000.f)
        return {0,0,"El tamaño de la imagen no es valido para el editor."};
    float originX=static_cast<float>(image.origin.x);
    if (image.originals) originX+=static_cast<float>(image.size.x)+36.f;
    PrimitivePlacement placement{pixelSize,originX,static_cast<float>(image.origin.y),plan.height,
        0,true,static_cast<int>(ZLayer::B1),0};
    auto all=Ref<CCArray>(CCArray::create());
    if (!all) return {0,0,"No se pudo preparar la lista de objetos."};
    std::string payload;
    unsigned pending=0;
    auto flush=[&]() {
        if (!pending) return true;
        using NativeString=studio::NativeString;
        auto created=layer->createObjectsFromString(NativeString(payload.c_str()),true,true);
        if (created) all->addObjectsFromArray(created);
        bool const complete=created && created->count()==pending;
        payload.clear();pending=0;
        return complete;
    };
    auto abort=[&](char const* reason) {
        studio::rollback(layer,all.data());
        return studio::Inserted{0,0,reason};
    };
    for (auto const& object:plan.staticObjects) {
        if (object.color>=channels.size() || !std::isfinite(object.x+object.y+object.width+object.height+object.rotation) ||
            object.width<=0.f || object.height<=0.f || shapeIndex(object.kind)>=shapes.size())
            return abort("El SVG contiene una forma o un color fuera de rango; no se inserto parcialmente.");
        PrimitiveStyle style;
        style.channel=channels[object.color].id;
        style.shape=shapes[shapeIndex(object.kind)];
        if (object.kind==PrimitiveKind::Stamp) {
            if (object.stamp>=plan.stamps.size()) return abort("El SVG contiene una textura nativa invalida.");
            auto const& stamp=plan.stamps[object.stamp];
            style.shape={stamp.objectId,stamp.baseWidth,stamp.baseHeight,static_cast<int>(ZLayer::B1)};
            style.stamp=&stamp;
        }
        appendSerializedPrimitive(payload,object,style,placement,
            artLayer(image,options,object.color,object.x/plan.width,1.-object.y/plan.height));
        ++pending;
        if (pending>=300 && !flush()) return abort("Geometry Dash no acepto todas las formas SVG; se revirtio el lote.");
    }
    for (auto const& light:image.preservedLights) {
        auto copy=lightCopy(light,originX-image.origin.x);
        if (copy.empty()) return abort("No se pudo colocar un brillo nativo.");
        payload+=copy;
        if (++pending>=300 && !flush()) return abort("No se pudieron copiar todos los brillos.");
    }
    if (!flush() || all->count()!=plan.staticObjects.size()+image.preservedLights.size())
        return abort("Geometry Dash no creo todas las formas SVG; se revirtio la importacion.");
    auto undo=UndoObject::createWithArray(all.data(),UndoCommand::Paste);
    if (!undo) return abort("No se pudo preparar Deshacer para las formas SVG.");

    studio::linkFreshDecoration(layer,all.data());
    layer->addToUndoList(undo,false);
    layer->recreateGroups();layer->dirtifyTriggers();
    std::set<int> installed;
    for (auto& channel:channels) {
        if (!installed.insert(channel.id).second) continue;
        RGB color{channel.color.r,channel.color.g,channel.color.b};
        auto install=[&](GJEffectManager* manager,ColorAction* action) {
            editor::installColor(manager,action,channel.id,color);
            action->m_fromColor=action->m_toColor=action->m_color;
            action->m_currentOpacity=action->m_fromOpacity=action->m_toOpacity=channel.opacity;
            if (action->m_colorSprite) manager->updateColorAction(action);
        };
        install(saved,channel.a);
        if (live!=saved) install(live,channel.b);
    }
    live->calculateBaseActiveColors();
    if (saved!=live) saved->calculateBaseActiveColors();
    auto ui=layer->m_editorUI;
    ui->deselectAll();
    for (unsigned i=0;i<all->count();++i) {
        auto obj=static_cast<GameObject*>(all->objectAtIndex(i));
        if (options.hsv && i<plan.staticObjects.size()) {
            auto color=plan.palette[plan.staticObjects[i].color];
            artHSV(obj,{color.r,color.g,color.b});
        }
        layer->manualUpdateObjectColors(obj);
    }
    return {all->count(),0,{}};
}
}
