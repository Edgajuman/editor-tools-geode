#pragma once

#include <Geode/Geode.hpp>
#if defined(_WIN32)
#include <windows.h>
#include <wincodec.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfobjects.h>
#include <mfreadwrite.h>
#include <mferror.h>
#else
#include <Geode/cocos/platform/CCImage.h>
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <mutex>
#include <thread>
#include <tuple>
#include <cstdint>
#include "FrameSampling.hpp"

namespace picker::props {
using namespace geode::prelude;
using Bytes=std::vector<unsigned char>;
inline constexpr std::size_t byteLimit=5u*1024*1024;
inline constexpr std::size_t videoPayloadLimit=24u*1024*1024;
inline constexpr unsigned dimensionLimit=2048,frameLimit=180;
inline constexpr unsigned packedEdge=768,packedFrames=45;
inline void append32(Bytes& bytes,std::uint32_t value) {
    for (unsigned i=0;i<4;++i) bytes.push_back(static_cast<unsigned char>(value>>(8*i)));
}
inline std::uint32_t little32(Bytes const& bytes,std::size_t at) {
    return std::uint32_t(bytes[at])|(std::uint32_t(bytes[at+1])<<8)|(std::uint32_t(bytes[at+2])<<16)|(std::uint32_t(bytes[at+3])<<24);
}
inline bool videoPayload(Bytes const& bytes) {
    if (bytes.size()<16 || bytes.size()>videoPayloadLimit || bytes[0]!='A' || bytes[1]!='K' || bytes[2]!='R' || bytes[3]!='F') return false;
    auto width=little32(bytes,4),height=little32(bytes,8),count=little32(bytes,12);
    if (!width || !height || width>packedEdge || height>packedEdge || !count || count>packedFrames) return false;
    auto frame=std::size_t(width)*height*4;
    return bytes.size()==16+std::size_t(count)*(4+frame);
}
inline bool gifHeader(Bytes const& bytes) {
    if (bytes.size()<14) return false;
    auto id=std::string_view(reinterpret_cast<char const*>(bytes.data()),6);
    return id=="GIF87a" || id=="GIF89a";
}
inline std::pair<unsigned,unsigned> gifDimensions(Bytes const& bytes) {
    return {unsigned(bytes[6])+256u*bytes[7],unsigned(bytes[8])+256u*bytes[9]};
}
inline bool dimensionsOK(unsigned w,unsigned h) {return w && h && w<=dimensionLimit && h<=dimensionLimit;}
struct Media {
    struct Frame {Ref<CCTexture2D> texture;unsigned endMs=0;};
    std::vector<Frame> frames;
    bool animated() const {return frames.size()>1;}
    std::size_t indexAt(double ms=0.) const {
        if (!animated()) return 0;
        auto seek=static_cast<unsigned>(std::fmod(std::max(0.,ms),double(frames.back().endMs)));
        auto frame=std::upper_bound(frames.begin(),frames.end(),seek,[](unsigned t,auto const& f){return t<f.endMs;});
        return frame!=frames.end()?std::size_t(frame-frames.begin()):0;
    }
    CCTexture2D* at(double ms=0.) const {
        return frames.empty()?nullptr:frames[indexAt(ms)].texture.data();
    }
};
namespace media {
#if defined(_WIN32)
template<class T>
struct Com {
    T* value=nullptr;
    Com()=default;
    Com(Com const&)=delete;
    Com& operator=(Com const&)=delete;
    ~Com(){if (value) value->Release();}
    T** put(){return &value;}
    T* operator->() const {return value;}
};
struct Apartment {
    HRESULT status=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    ~Apartment(){if (SUCCEEDED(status)) CoUninitialize();}
};
inline unsigned query(IWICMetadataQueryReader* reader,wchar_t const* name,unsigned fallback=0) {
    if (!reader) return fallback;
    PROPVARIANT val{};
    auto result=fallback;
    if (SUCCEEDED(reader->GetMetadataByName(name,&val))) {
        if (val.vt==VT_UI1) result=val.bVal;
        else if (val.vt==VT_UI2) result=val.uiVal;
        else if (val.vt==VT_UI4) result=val.ulVal;
        else if (val.vt==VT_BOOL) result=val.boolVal!=VARIANT_FALSE;
    }
    PropVariantClear(&val);
    return result;
}
#else
inline bool decodeStill(Bytes& bytes,unsigned& width,unsigned& height,Bytes& rgba) {
    if (bytes.empty() || bytes.size()>byteLimit || gifHeader(bytes)) return false;
    CCImage image;
    if (!image.initWithImageData(bytes.data(),int(bytes.size())) || !image.getData()) return false;
    width=image.getWidth();height=image.getHeight();
    if (!dimensionsOK(width,height)) return false;
    auto data=image.getData();
    auto alpha=image.hasAlpha(),premultiplied=image.isPremultipliedAlpha();
    auto count=std::size_t(width)*height;
    rgba.resize(count*4);
    for (std::size_t i=0;i<count;++i) {
        auto src=data+i*(alpha?4:3);auto dst=rgba.data()+4*i;
        auto a=alpha?unsigned(src[3]):255u;
        dst[3]=static_cast<unsigned char>(a);
        for (unsigned c=0;c<3;++c) dst[c]=static_cast<unsigned char>(alpha && premultiplied?
            (a?std::min(255u,(unsigned(src[c])*255+a/2)/a):0u):src[c]);
    }
    return true;
}
#endif
inline Ref<CCTexture2D> upload(Bytes const& rgba,unsigned w,unsigned h) {
    auto texture=new CCTexture2D;
    if (!texture->initWithData(rgba.data(),kCCTexture2DPixelFormat_RGBA8888,w,h,{float(w),float(h)})) {
        texture->release();return {};
    }
    texture->setAntiAliasTexParameters();
    Ref<CCTexture2D> keep(texture);
    texture->release();
    return keep;
}
inline void straightAlpha(CCSprite* sprite) {
    if (!sprite) return;
    sprite->setOpacityModifyRGB(false);
    sprite->setBlendFunc({GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA});
}
struct Tile {unsigned x=0,y=0,w=0,h=0,delay=100,disposal=0;bool transparent=false;};
#if defined(_WIN32)
inline bool readPixels(IWICImagingFactory* factory,IWICBitmapFrameDecode* frame,Tile tile,Bytes& pixels) {
    unsigned w=0,h=0;
    if (FAILED(frame->GetSize(&w,&h))) return false;
    Com<IWICBitmapScaler> scaled;
    Com<IWICFormatConverter> color,rgba;
    auto convert=[&](Com<IWICFormatConverter>& converter,IWICBitmapSource* src) {
        return SUCCEEDED(factory->CreateFormatConverter(converter.put())) &&
            SUCCEEDED(converter->Initialize(src,GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,
                nullptr,0,WICBitmapPaletteTypeCustom));
    };
    if (!convert(color,frame)) return false;
    IWICBitmapSource* source=color.value;
    if (w!=tile.w || h!=tile.h) {
        if (FAILED(factory->CreateBitmapScaler(scaled.put())) ||
            FAILED(scaled->Initialize(source,tile.w,tile.h,WICBitmapInterpolationModeFant))) return false;
        source=scaled.value;
    }
    WICPixelFormatGUID format{};
    if (FAILED(source->GetPixelFormat(&format))) return false;
    if (!IsEqualGUID(format,GUID_WICPixelFormat32bppRGBA)) {
        if (!convert(rgba,source)) return false;
        source=rgba.value;
    }
    pixels.resize(std::size_t(tile.w)*tile.h*4);
    return SUCCEEDED(source->CopyPixels(nullptr,tile.w*4,static_cast<unsigned>(pixels.size()),pixels.data()));
}
#endif
inline void fill(Bytes& canvas,unsigned width,Tile tile,std::array<unsigned char,4> color) {
    for (unsigned row=0;row<tile.h;++row) {
        auto out=canvas.data()+(std::size_t(tile.y+row)*width+tile.x)*4;
        for (unsigned x=0;x<tile.w;++x,out+=4) std::copy_n(color.data(),4,out);
    }
}
inline void combine(Bytes& canvas,unsigned width,Tile tile,Bytes const& rgba) {
    for (unsigned y=0;y<tile.h;++y) {
        auto out=canvas.data()+(std::size_t(tile.y+y)*width+tile.x)*4;
        auto in=rgba.data()+std::size_t(y)*tile.w*4;
        for (unsigned x=0;x<tile.w;++x,in+=4,out+=4) {
            if (in[3]==0) continue;
            if (in[3]==255 || out[3]==0) {std::copy_n(in,4,out);continue;}
            unsigned a=in[3],b=unsigned(out[3])*(255-a)/255;
            for (int c=0;c<3;++c) out[c]=static_cast<unsigned char>((in[c]*a+out[c]*b)/(a+b));
            out[3]=static_cast<unsigned char>(a+b);
        }
    }
}
inline std::shared_ptr<Media> decode(Bytes& bytes,unsigned maxFrames=0,Bytes* sampledGif=nullptr) {
    if (sampledGif) sampledGif->clear();
    if (bytes.empty()) return {};
    if (videoPayload(bytes)) {
        auto width=little32(bytes,4),height=little32(bytes,8),count=little32(bytes,12);
        auto result=std::make_shared<Media>();
        auto pixels=std::size_t(width)*height*4;
        std::vector<unsigned> delays;
        delays.reserve(count);
        for (unsigned i=0;i<count;++i) {
            delays.push_back(std::clamp(little32(bytes,16+i*(pixels+4)),20u,frameLimit*10000u));
        }
        auto samples=sampleFrames(delays,maxFrames);
        result->frames.reserve(samples.size());
        for (auto sample:samples) {
            auto offset=20+std::size_t(sample.index)*(pixels+4);
            auto begin=bytes.begin()+static_cast<std::ptrdiff_t>(offset);
            auto texture=upload(Bytes(begin,begin+static_cast<std::ptrdiff_t>(pixels)),width,height);
            if (!texture.data()) return {};
            result->frames.push_back({std::move(texture),sample.endMs});
        }
        return result;
    }
#if defined(_WIN32)
    Apartment apartment;
    if (FAILED(apartment.status) && apartment.status!=RPC_E_CHANGED_MODE) return {};
    Com<IWICImagingFactory> factory;
    auto factoryId=__uuidof(IWICImagingFactory);
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,factoryId,reinterpret_cast<void**>(factory.put())))) return {};
    Com<IWICStream> stream;
    Com<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateStream(stream.put())) || FAILED(stream->InitializeFromMemory(bytes.data(),static_cast<DWORD>(bytes.size()))) ||
        FAILED(factory->CreateDecoderFromStream(stream.value,nullptr,WICDecodeMetadataCacheOnDemand,decoder.put()))) return {};
    const auto gif=gifHeader(bytes);
    unsigned count=1,width=0,height=0;
    if (gif) {
        std::tie(width,height)=gifDimensions(bytes);
        if (FAILED(decoder->GetFrameCount(&count)) || count==0 || count>frameLimit) return {};
    } else {
        Com<IWICBitmapFrameDecode> first;
        if (FAILED(decoder->GetFrame(0,first.put())) || FAILED(first->GetSize(&width,&height))) return {};
    }
    if (!dimensionsOK(width,height)) return {};
    std::vector<Tile> tiles(count);
    std::vector<unsigned> delays;
    delays.reserve(count);
    bool transparent=!gif;
    for (unsigned i=0;i<count;++i) {
        auto& tile=tiles[i];
        Com<IWICBitmapFrameDecode> frame;
        if (FAILED(decoder->GetFrame(i,frame.put())) || FAILED(frame->GetSize(&tile.w,&tile.h))) return {};
        if (gif) {
            Com<IWICMetadataQueryReader> reader;
            if (SUCCEEDED(frame->GetMetadataQueryReader(reader.put()))) {
                tile.x=query(reader.value,L"/imgdesc/Left");tile.y=query(reader.value,L"/imgdesc/Top");
                tile.delay=std::clamp(query(reader.value,L"/grctlext/Delay",10)*10u,20u,10000u);
                tile.disposal=query(reader.value,L"/grctlext/Disposal");
                tile.transparent=query(reader.value,L"/grctlext/TransparencyFlag")!=0;transparent|=tile.transparent;
            }
        }
        if (!tile.w || !tile.h || tile.x>=width || tile.y>=height || tile.w>width-tile.x || tile.h>height-tile.y) return {};
        delays.push_back(tile.delay);
    }
    auto samples=sampleFrames(delays,gif?maxFrames:0);
    constexpr double pixelsBudget=8.*1024*1024/4;
    auto edge=gif?double(packedEdge):1024.;
    auto ratio=std::min({1.,edge/std::max(width,height),std::sqrt(pixelsBudget/(double(samples.size())*width*height))});
    auto w=std::max(1u,static_cast<unsigned>(std::floor(width*ratio)));
    auto h=std::max(1u,static_cast<unsigned>(std::floor(height*ratio)));
    std::array<unsigned char,4> background{};
    if (gif && !transparent) {
        Com<IWICMetadataQueryReader> reader;
        Com<IWICPalette> palette;
        std::array<WICColor,256> colors{};
        unsigned used=0;
        if (SUCCEEDED(decoder->GetMetadataQueryReader(reader.put())) && SUCCEEDED(factory->CreatePalette(palette.put())) &&
            SUCCEEDED(decoder->CopyPalette(palette.value)) && SUCCEEDED(palette->GetColors(256,colors.data(),&used))) {
            auto index=query(reader.value,L"/logscrdesc/BackgroundColorIndex",256);
            if (index<used) {
                auto c=colors[index];
                background={static_cast<unsigned char>(c>>16),static_cast<unsigned char>(c>>8),static_cast<unsigned char>(c),255};
            }
        }
    }
    Bytes canvas(std::size_t(w)*h*4),previous,patch;
    fill(canvas,w,{0,0,w,h},background);
    auto result=std::make_shared<Media>();
    result->frames.reserve(samples.size());
    Bytes packed;
    if (gif && sampledGif && samples.size()<count && samples.size()<=packedFrames) {
        packed.reserve(16+samples.size()*(4+canvas.size()));
        packed.insert(packed.end(),{'A','K','R','F'});
        append32(packed,w);append32(packed,h);append32(packed,static_cast<unsigned>(samples.size()));
    }
    std::size_t next=0;
    unsigned previousEnd=0;
    // GIF tiles are deltas: compose every source frame in order, and only
    // upload and persist the full canvases selected by the sampling plan.
    for (unsigned i=0;i<count;++i) {
        auto tile=tiles[i];
        auto x=std::min(w-1,tile.x*w/width),y=std::min(h-1,tile.y*h/height);
        auto right=std::max(x+1,(tile.x+tile.w)*w/width),bottom=std::max(y+1,(tile.y+tile.h)*h/height);
        tile.x=x;tile.y=y;tile.w=right-x;tile.h=bottom-y;
        Com<IWICBitmapFrameDecode> frame;
        if (FAILED(decoder->GetFrame(i,frame.put())) || !readPixels(factory.value,frame.value,tile,patch)) return {};
        if (tile.disposal==3) previous=canvas;
        combine(canvas,w,tile,patch);
        if (next<samples.size() && samples[next].index==i) {
            auto texture=upload(canvas,w,h);
            if (!texture.data()) return {};
            auto end=samples[next++].endMs;
            result->frames.push_back({std::move(texture),end});
            if (!packed.empty()) {
                append32(packed,end-previousEnd);
                packed.insert(packed.end(),canvas.begin(),canvas.end());
            }
            previousEnd=end;
        }
        if (tile.disposal==2) fill(canvas,w,tile,background);
        else if (tile.disposal==3) canvas.swap(previous);
    }
    if (sampledGif) *sampledGif=std::move(packed);
    return result;
#else
    unsigned w=0,h=0;
    Bytes rgba;
    if (!decodeStill(bytes,w,h,rgba)) return {};
    auto texture=upload(rgba,w,h);
    if (!texture) return {};
    auto result=std::make_shared<Media>();
    result->frames.push_back({std::move(texture),100});
    return result;
#endif
}
#if defined(_WIN32)
inline Bytes videoBytes(std::filesystem::path const& path,unsigned requested,std::string& error,std::stop_token stop={}) {
    auto fail=[&](char const* message){error=message;return Bytes{};};
    if (requested<1 || requested>45) return fail("Elige entre 1 y 45 fotogramas para el video.");
    Apartment apartment;
    if (FAILED(apartment.status) && apartment.status!=RPC_E_CHANGED_MODE) return fail("No se pudo iniciar el decodificador multimedia de Windows.");
    auto started=MFStartup(MF_VERSION,MFSTARTUP_FULL);
    if (FAILED(started)) return fail("Windows Media Foundation no esta disponible para decodificar este video.");
    struct Shutdown {~Shutdown(){MFShutdown();}} shutdown;
    auto source=path.wstring();
    Com<IMFMediaType> output;
    if (FAILED(MFCreateMediaType(output.put())) || FAILED(output->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video)) ||
        FAILED(output->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32)))
        return fail("No se pudo configurar la conversion de video.");
    Com<IMFSourceReader> reader;
    auto open=[&](GUID const& attr) {
        if (reader.value) {reader.value->Release();reader.value=nullptr;}
        Com<IMFAttributes> options;
        return SUCCEEDED(MFCreateAttributes(options.put(),1)) && SUCCEEDED(options->SetUINT32(attr,TRUE)) &&
            SUCCEEDED(MFCreateSourceReaderFromURL(source.c_str(),options.value,reader.put())) &&
            SUCCEEDED(reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS,FALSE)) &&
            SUCCEEDED(reader->SetStreamSelection(MF_SOURCE_READER_FIRST_VIDEO_STREAM,TRUE)) &&
            SUCCEEDED(reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM,nullptr,output.value));
    };
    if (!open(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING) && !open(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING))
        return fail("El video no contiene una pista visual que Windows pueda decodificar.");
    UINT32 width=0,height=0;
    LONG stride=0;
    auto readFormat=[&] {
        Com<IMFMediaType> type;
        GUID format{};
        UINT32 rawStride=0;
        if (FAILED(reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM,type.put())) ||
            FAILED(type->GetGUID(MF_MT_SUBTYPE,&format)) || format!=MFVideoFormat_RGB32 ||
            FAILED(MFGetAttributeSize(type.value,MF_MT_FRAME_SIZE,&width,&height)) ||
            !width || !height || width>8192 || height>8192) return false;
        stride=0;
        if (SUCCEEDED(type->GetUINT32(MF_MT_DEFAULT_STRIDE,&rawStride))) stride=static_cast<LONG>(rawStride);
        if (!stride) stride=static_cast<LONG>(width*4);
        return std::abs(std::int64_t(stride))>=std::int64_t(width)*4;
    };
    if (!readFormat()) return fail("No se pudo leer el formato de video RGB.");
    UINT64 duration=0;
    PROPVARIANT durationValue{};PropVariantInit(&durationValue);
    if (SUCCEEDED(reader->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE,MF_PD_DURATION,&durationValue)) && durationValue.vt==VT_UI8)
        duration=durationValue.uhVal.QuadPart;
    PropVariantClear(&durationValue);
    if (!duration || duration>3'000'000'000ULL) return fail("Usa un video de hasta cinco minutos con duracion conocida.");
    auto ratio=std::min({1.,480./double(width),270./double(height)});
    auto outW=std::max(1u,static_cast<unsigned>(std::lround(width*ratio)));
    auto outH=std::max(1u,static_cast<unsigned>(std::lround(height*ratio)));
    auto delay=static_cast<unsigned>(std::clamp<UINT64>(duration/10000/std::max(1u,requested),20,10000));
    Bytes payload{'A','K','R','F'};
    auto append=[&](std::uint32_t value){for (int i=0;i<4;++i) payload.push_back(static_cast<unsigned char>(value>>(8*i)));};
    append(outW);append(outH);append(requested);
    auto pixelBytes=std::size_t(outW)*outH*4;
    if (16+std::size_t(requested)*(4+pixelBytes)>videoPayloadLimit) return fail("La resolucion y cantidad de cuadros supera el limite local de 24 MB.");
    Bytes lastFrame;
    LONGLONG lastTime=-1;
    bool endOfStream=false;
    for (unsigned frameIndex=0;frameIndex<requested;++frameIndex) {
        auto target=duration*frameIndex/requested;
        for (unsigned attempts=0;!endOfStream && lastTime<static_cast<LONGLONG>(target) && attempts<20000;++attempts) {
            if (stop.stop_requested()) return fail("Importacion cancelada.");
            Com<IMFSample> sample;
            LONGLONG timestamp=0;
            DWORD flags=0,stream=0;
            if (FAILED(reader->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM,0,&stream,&flags,&timestamp,sample.put()))) return fail("El video se interrumpio durante la decodificacion.");
            if ((flags&(MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED|MF_SOURCE_READERF_NATIVEMEDIATYPECHANGED)) &&
                !readFormat() &&
                (FAILED(reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM,nullptr,output.value)) || !readFormat()))
                return fail("Windows no pudo renegociar el formato de este video. Usa MP4 con H.264.");
            endOfStream=(flags&MF_SOURCE_READERF_ENDOFSTREAM)!=0;
            if (!sample.value) continue;
            if (timestamp<static_cast<LONGLONG>(target) && frameIndex+1<requested && !lastFrame.empty()) continue;
            Com<IMFMediaBuffer> buffer;
            if (FAILED(sample->ConvertToContiguousBuffer(buffer.put()))) return fail("No se pudo leer un fotograma del video.");
            BYTE* sourcePixels=nullptr;DWORD maximum=0,length=0;
            if (FAILED(buffer->Lock(&sourcePixels,&maximum,&length))) return fail("No se pudo acceder a los pixeles del video.");
            auto absStride=static_cast<std::size_t>(std::abs(std::int64_t(stride)));
            if (length<absStride*(height-1)+width*4 || absStride<width*4) {buffer->Unlock();return fail("El decodificador entrego un fotograma incompleto.");}
            // Keep a constant canvas when the decoder reports a new coded
            // resolution, including cropped/padded H.264 frames.
            auto fit=std::min(double(outW)/width,double(outH)/height);
            auto fitW=std::clamp(static_cast<unsigned>(std::lround(width*fit)),1u,outW);
            auto fitH=std::clamp(static_cast<unsigned>(std::lround(height*fit)),1u,outH);
            auto left=(outW-fitW)/2,top=(outH-fitH)/2;
            lastFrame.assign(pixelBytes,0);
            for (unsigned y=0;y<fitH;++y) {
                auto sy=std::min(height-1,static_cast<unsigned>((std::uint64_t(y)*height)/fitH));
                auto row=sourcePixels+(stride<0?std::size_t(height-1-sy)*absStride:std::size_t(sy)*absStride);
                for (unsigned x=0;x<fitW;++x) {
                    auto sx=std::min(width-1,static_cast<unsigned>((std::uint64_t(x)*width)/fitW));
                    auto input=row+std::size_t(sx)*4;auto pixel=lastFrame.data()+(std::size_t(y+top)*outW+x+left)*4;
                    pixel[0]=input[2];pixel[1]=input[1];pixel[2]=input[0];pixel[3]=255;
                }
            }
            buffer->Unlock();
            lastTime=timestamp;
        }
        if (lastFrame.empty()) return fail("No se encontro ningun fotograma decodificable.");
        append(delay);
        payload.insert(payload.end(),lastFrame.begin(),lastFrame.end());
    }
    error.clear();return payload;
}
#else
inline Bytes videoBytes(std::filesystem::path const&,unsigned,std::string& error,std::stop_token={}) {
    error="La importación directa de video está disponible en Windows.";return {};
}
#endif
class VideoImport {
    std::mutex mutex;
public:
    struct Result {std::filesystem::path source;Bytes pixels;std::string error;};
private:
    std::optional<Result> ready;
    bool busy=false;
    std::jthread worker;
public:
    static VideoImport& get() {static VideoImport task;return task;}
    bool start(std::filesystem::path path,unsigned count) {
        {
            std::lock_guard lock(mutex);
            if (busy) return false;
            busy=true;ready.reset();
        }
        try {
            worker=std::jthread([this,path=std::move(path),count](std::stop_token stop) {
                Result result{path,{},{}};
                try {result.pixels=videoBytes(path,count,result.error,stop);}
                catch (...) {result.error="No se pudo procesar este video."; }
                std::lock_guard lock(mutex);
                ready=std::move(result);busy=false;
            });
        } catch (...) {
            std::lock_guard lock(mutex);busy=false;
            return false;
        }
        return true;
    }
    std::optional<Result> take() {
        std::lock_guard lock(mutex);return std::exchange(ready,std::nullopt);
    }
};
}
}
