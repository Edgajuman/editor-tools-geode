#pragma once

#include "AudioBands.hpp"
#include <Geode/binding/MusicDownloadManager.hpp>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <thread>

namespace picker::audio {
using namespace geode::prelude;

struct Analysis {
    double step=0;
    std::vector<Slice> slices;
    float duration() const {return static_cast<float>(step*slices.size());}
    Slice const* at(double seconds) const {
        if (!std::isfinite(seconds) || seconds<0 || !(step>0) || seconds>=step*slices.size()) return nullptr;
        return &slices[std::size_t(seconds/step)];
    }
};

inline std::string source(LevelEditorLayer* editor) {
    if (!editor || !editor->m_level) return {};
    auto check=[](std::string const& name)->std::string {
        if (name.empty()) return {};
        auto path=CCFileUtils::sharedFileUtils()->fullPathForFilename(name.c_str(),false);
        std::error_code ec;
        if (std::filesystem::is_regular_file(std::filesystem::u8path(path.c_str()),ec)) return path.c_str();
        ec.clear();
        return std::filesystem::is_regular_file(std::filesystem::u8path(name),ec)?name:std::string{};
    };
    if (auto primary=check(editor->m_level->getAudioFileName());!primary.empty()) return primary;
    if (editor->m_level->m_songID>0) if (auto download=MusicDownloadManager::sharedState())
        return check(download->pathForSong(editor->m_level->m_songID));
    return {};
}
inline double offset(LevelEditorLayer* editor) {
    auto value=editor && editor->m_levelSettings?editor->m_levelSettings->m_songOffset:0.f;
    return std::isfinite(value)?value:0.f;
}

class Service {
    struct AudioSys {FMOD::System* p=nullptr;~AudioSys(){if (p) p->release();}};
    struct Sound {FMOD::Sound* p=nullptr;~Sound(){if (p) p->release();}};
    std::mutex mutex;
    std::string current;
    std::shared_ptr<const Analysis> result;
    bool loading=false;
    std::jthread worker;

    static float decode(unsigned char const* p,FMOD_SOUND_FORMAT format) {
        if (format==FMOD_SOUND_FORMAT_PCM8) return static_cast<std::int8_t>(p[0])/128.f;
        if (format==FMOD_SOUND_FORMAT_PCM16) {
            std::int16_t sample;std::memcpy(&sample,p,2);return sample/32768.f;
        }
        if (format==FMOD_SOUND_FORMAT_PCM24) {
            int sample=int(p[0])+(int(p[1])<<8)+(int(static_cast<std::int8_t>(p[2]))*65536);
            return sample/8388608.f;
        }
        if (format==FMOD_SOUND_FORMAT_PCM32) {
            std::int32_t sample;std::memcpy(&sample,p,4);return float(sample)/2147483648.f;
        }
        if (format==FMOD_SOUND_FORMAT_PCMFLOAT) {
            float sample;std::memcpy(&sample,p,4);return sample;
        }
        return 0.f;
    }
    static std::shared_ptr<const Analysis> read(std::string const& path,std::stop_token stop) {
        AudioSys sys;
        if (FMOD::System_Create(&sys.p)!=FMOD_OK || !sys.p ||
            sys.p->setOutput(FMOD_OUTPUTTYPE_NOSOUND)!=FMOD_OK ||
            sys.p->init(1,FMOD_INIT_NORMAL,nullptr)!=FMOD_OK) return {};
        Sound song;
        if (sys.p->createSound(path.c_str(),FMOD_OPENONLY|FMOD_CREATESTREAM,nullptr,&song.p)!=FMOD_OK || !song.p) return {};
        int channels=0,bits=0;
        FMOD_SOUND_FORMAT format=FMOD_SOUND_FORMAT_NONE;
        float rate=0;
        if (song.p->getFormat(nullptr,&format,&channels,&bits)!=FMOD_OK || song.p->getDefaults(&rate,nullptr)!=FMOD_OK ||
            !(rate>=8000 && rate<=384000) || channels<1 || channels>8 ||
            (format!=FMOD_SOUND_FORMAT_PCM8 && format!=FMOD_SOUND_FORMAT_PCM16 && format!=FMOD_SOUND_FORMAT_PCM24 &&
             format!=FMOD_SOUND_FORMAT_PCM32 && format!=FMOD_SOUND_FORMAT_PCMFLOAT) || bits<8 || bits>32 || bits%8)
            return {};
        auto out=std::make_shared<Analysis>();out->step=window/double(rate);
        auto bytes=static_cast<unsigned>(bits/8),stride=bytes*channels;
        std::vector<unsigned char> block(stride*window);
        std::array<float,window> mono{};
        // Bounded work and memory, even for unusually long or malformed files.
        auto cap=std::min<std::size_t>(60000,std::size_t(1200/out->step));
        for (std::size_t i=0;i<cap && !stop.stop_requested();++i) {
            unsigned size=0;
            auto status=song.p->readData(block.data(),unsigned(block.size()),&size);
            if (status!=FMOD_OK && status!=FMOD_ERR_FILE_EOF) return {};
            auto frames=std::min<unsigned>(window,size/stride);
            if (!frames) break;
            for (unsigned frame=0;frame<frames;++frame) {
                float sample=0;
                for (int channel=0;channel<channels;++channel) sample+=decode(&block[frame*stride+channel*bytes],format);
                mono[frame]=sample/channels;
            }
            out->slices.push_back(analyze(std::span(mono.data(),frames),rate));
            if (status==FMOD_ERR_FILE_EOF || frames<window) break;
        }
        return out->slices.empty() || stop.stop_requested()?nullptr:out;
    }
public:
    static Service& get() {static Service audio;return audio;}
    bool start(std::string path,bool force=false) {
        if (path.empty()) return false;
        {
            std::lock_guard lock(mutex);
            if (loading) return current==path;
            if (current==path && result && !force) return true;
            current=path;result.reset();loading=true;
        }
        worker=std::jthread([this,path=std::move(path)](std::stop_token stop) {
            std::shared_ptr<const Analysis> next;
            try {next=read(path,stop);} catch (...) {}
            std::lock_guard lock(mutex);
            result=std::move(next);loading=false;
        });
        return true;
    }
    struct State {bool loading=false,failed=false;std::shared_ptr<const Analysis> data;};
    State state(std::string const& path) {
        std::lock_guard lock(mutex);
        if (path.empty() || path!=current) return {};
        return {loading,!loading && !result,result};
    }
    void stop() {
        if (worker.joinable()) {worker.request_stop();worker.join();}
        std::lock_guard lock(mutex);result.reset();current.clear();loading=false;
    }
};
}
