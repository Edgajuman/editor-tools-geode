#pragma once

namespace picker::studio {
struct SpectrumSettings {
    int layout=0,palette=0;
    double start=0,duration=8,size=120,gain=1;
    bool spin=false;
};
inline constexpr std::array<std::array<RGB,4>,2> spectrumPalettes{{
    {{{115,255,207},{112,189,255},{177,139,255},{249,157,233}}},
    {{{255,106,95},{255,163,87},{255,217,129},{221,110,199}}}
}};
inline Vec spectrumDirection(int layout,unsigned band) {
    return layout==1?rotate({0,1},45.*band):Vec{0,1};
}
inline Vec spectrumOrigin(SpectrumSettings const& settings,unsigned band) {
    auto u=(double(band)-3.5)/7.;
    return settings.layout==1?spectrumDirection(1,band)*settings.size*.42 :
        Vec{u*settings.size,settings.layout==2?u*settings.size*.13:0.};
}
inline double spectrumValue(audio::Analysis const& audio,SpectrumSettings const& settings,unsigned band,double offset) {
    auto slice=audio.at(offset);
    if (!slice) return 0.;
    return std::clamp(double(slice->bands[band])*settings.gain,0.,1.)*settings.size*.38;
}
inline Inserted exportSpectrum(Transport* transport,audio::Analysis const& data,SpectrumSettings const& settings) {
    auto level=transport?transport->layer():nullptr;
    if (!level || level->m_isPlatformer || transport->testing() || !level->m_levelSettings)
        return {0,0,"El espectro se genera en niveles clasicos, fuera del playtest."};
    auto selected=selection(level);
    if (selected.size()!=1 || selected[0]->getType()==GameObjectType::Solid || selected[0]->getType()==GameObjectType::Hazard ||
        selected[0]->m_isHide) return {0,0,"Selecciona una sola decoracion visible, sin colision."};
    auto sample=audio::offset(level)+settings.start;
    if (sample<0 || sample>=data.duration()) return {0,0,"El inicio queda fuera de la cancion."};
    auto end=std::min(settings.duration,data.duration()-sample);
    if (end<.30) return {0,0,"El intervalo tiene menos de 0,3 segundos de audio."};
    auto source=selected.front();
    auto raw=source->getSaveString(level);
    editor::ObjectRecord record(std::string_view(raw.c_str(),raw.size()));
    auto bias=saveOrigin(source,level);
    if (!record.valid() || !bias) return {0,0,"No se pudo leer la decoracion."};
    auto pose=poseOf(source);
    auto launch=transport->chartPosition(settings.start);
    auto x=std::max(15.,double(launch.x)),y=std::clamp(pose.p.y+settings.size+100.,-1900000.,1900000.);
    if (!std::isfinite(x+y) || x>=1900000.) return {0,0,"El inicio queda fuera del editor."};
    GroupSlots slots(level);
    auto root=slots.take();
    if (!root) return {0,0,"No quedan grupos libres."};
    std::array<int,8> bands{};
    std::array<Vec,8> last{};
    auto body=fmt::format("1,1268,2,{:.8g},3,{:.8g},51,{};",x,y,root);
    unsigned count=1;
    // Native clones retain the geometry and object ID of the source. Temporary
    // control groups are not copied from the selection.
    for (unsigned band=0;band<bands.size();++band) {
        auto group=slots.take();
        if (!group) return {0,0,"No quedan grupos libres."};
        bands[band]=group;
        auto base=pose.p+spectrumOrigin(settings,band)+*bias;
        auto ratio=std::clamp(settings.size/240.,.25,2.);
        auto sx=std::clamp(pose.sx*ratio*(settings.layout==0?.48:.64),.02,30.);
        auto sy=std::clamp(pose.sy*ratio*(settings.layout==0?1.6:.64),.02,30.);
        auto row=record.copyAt(base.x,base.y,pose.angle+(settings.layout==1?45.*band:0.),false,std::pair{sx,sy});
        if (row.empty()) return {0,0,"Una pieza quedaria fuera del lienzo."};
        row.pop_back();body+=row+fmt::format(",57,{};",group);++count;
        if (settings.spin && settings.layout==1) {
            body+=fmt::format("1,1346,2,{:.8g},3,{:.8g},10,{:.7g},51,{},57,{},62,1,68,360,71,{},87,1;",
                x+8.+4.*band,y+12.,end,group,root,group);
            ++count;
        }
    }
    auto steps=std::clamp<unsigned>(static_cast<unsigned>(std::ceil(end/.32)),1,94);
    auto interval=end/steps;
    for (unsigned frame=0;frame<=steps;++frame) {
        auto t=frame*interval;
        auto dispatch=slots.take();
        if (!dispatch) return {0,0,"No quedan IDs para los fotogramas de movimiento."};
        auto tx=x+16.+7.*(frame%14),ty=y+38.+22.*(frame/14);
        std::string moves;
        for (unsigned band=0;band<bands.size();++band) {
            auto strength=frame==steps?0.:spectrumValue(data,settings,band,sample+t);
            auto p=spectrumDirection(settings.layout,band)*strength;
            // Round absolute targets, not individual deltas: repeated updates
            // must return exactly to the starting position without drift.
            p={std::round(p.x),std::round(p.y)};
            auto delta=p-last[band];last[band]=p;
            if (norm(delta)<.1) continue;
            moves+=fmt::format("1,901,2,{:.8g},3,{:.8g},10,{:.8g},28,{:.0f},29,{:.0f},51,{},57,{},62,1,87,1;",
                tx+band*2.,ty+8.,interval,delta.x,delta.y,bands[band],dispatch);
            ++count;
        }
        if (moves.empty()) continue;
        body+=fmt::format("1,1268,2,{:.8g},3,{:.8g},51,{},57,{},62,1,63,{:.7g},87,1;",tx,ty,dispatch,root,t);
        body+=moves;++count;
    }
    if (count>900) return {0,0,"El espectro supera 900 objetos. Reduce la duracion."};
    auto result=insertPattern(level,body,count);
    if (!result.error.empty() || !settings.palette || !level->m_effectManager ||
        !level->m_levelSettings->m_effectManager) return result;
    auto placed=selection(level);
    for (unsigned lane=0;lane<4;++lane) {
        auto id=editor::newChannel(level);
        if (!id) break;
        auto rgb=spectrumPalettes[settings.palette-1][lane];
        auto live=ColorAction::create(editor::native(rgb),false,-1);
        auto saved=ColorAction::create(editor::native(rgb),false,-1);
        if (!live || !saved) break;
        editor::installColor(level->m_effectManager,live,id,rgb);
        if (level->m_levelSettings->m_effectManager!=level->m_effectManager)
            editor::installColor(level->m_levelSettings->m_effectManager,saved,id,rgb);
        for (auto object:placed) if (member(object,bands[lane*2]) || member(object,bands[lane*2+1])) {
            if (auto part=editor::spriteFor(object,editor::Part::Base)) {
                part->m_colorID=id;part->m_hsv=cchsv(0,1,1,false,false);
                object->updateHSVState();object->saveActiveColors();level->manualUpdateObjectColors(object);
            }
        }
    }
    return result;
}
}
