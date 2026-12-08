#pragma once

#include "EditorRecorder.hpp"
#include "NativeLinks.hpp"

namespace picker::studio {
inline Inserted insertPattern(LevelEditorLayer* layer,std::string const& native,unsigned count) {
    auto created=layer->createObjectsFromString(NativeString(native.c_str()),true,true);
    auto undo=created && created->count()==count?UndoObject::createWithArray(created,UndoCommand::Paste):nullptr;
    if (!undo) {rollback(layer,created);return {0,0,"El juego no pudo crear todo el patron. No se aplicaron cambios."};}
    linkDecoration(layer,created);
    layer->addToUndoList(undo,false);
    layer->recreateGroups();
    layer->dirtifyTriggers();
    layer->m_editorUI->deselectAll();
    layer->m_editorUI->selectObjects(created,true);
    return {count,0,{}};
}
inline Inserted copyPattern(LevelEditorLayer* layer,std::span<picker::timeline::Anchor const> anchors,bool groups,
    std::span<GameObject* const> sources={}) {
    auto chosen=sources.empty()?selection(layer):std::vector<GameObject*>(sources.begin(),sources.end());
    if (!layer || layer->m_playbackMode!=PlaybackMode::Not || chosen.empty() || anchors.empty())
        return {0,0,"Selecciona objetos y prepara una trayectoria en el editor."};
    if (chosen.size()*anchors.size()>1800) return {0,0,"El patron supera 1.800 objetos. Reduce las copias."};
    struct Source {Pose pose; Vec bias; editor::ObjectRecord data;};
    std::vector<Source> records;
    std::vector<Pose> poses;
    for (auto obj:chosen) {
        auto raw=obj->getSaveString(layer);
        editor::ObjectRecord data(std::string_view(raw.c_str(),raw.size()));
        auto x=data.number(2),y=data.number(3);
        auto pose=poseOf(obj);
        if (!data.valid() || !x || !y || !valid(pose)) return {0,0,"No se puede copiar uno de los objetos."};
        records.push_back({pose,{*x-pose.p.x,*y-pose.p.y},std::move(data)});
        poses.push_back(pose);
    }
    auto origin=center(poses);
    std::string native;
    unsigned count=0;
    std::vector<picker::timeline::Anchor> placed;
    for (auto const& at:anchors) {
        if (norm(at.p-origin)<.01 && std::abs(shortest(at.angle))<.01) continue;
        if (std::ranges::any_of(placed,[&](auto const& p) {
            return norm(at.p-p.p)<.01 && std::abs(shortest(at.angle-p.angle))<.01;
        })) continue;
        placed.push_back(at);
        for (std::size_t i=0;i<records.size();++i) {
            auto const& original=records[i];
            auto p=at.p+rotate(original.pose.p-origin,at.angle)+original.bias;
            auto keep=groups || (chosen[i]->m_isHide && chosen[i]->m_groupCount>=2);
            auto row=original.data.copyAt(p.x,p.y,original.pose.angle+at.angle,keep);
            if (row.empty()) return {0,0,"Una copia quedaria fuera del area del editor."};
            native+=row;
            ++count;
        }
    }
    if (!count) return {0,0,"El patron coincide con los originales. Cambia el radio o el recorrido."};
    return insertPattern(layer,native,count);
}
inline std::vector<Vec> pathPoints(Recorder const& recorder) {
    std::vector<Vec> points;
    for (auto const& f:recorder.resolved(true)) points.push_back(center(f.poses));
    return points;
}
inline bool prepareOrbit(Recorder& recorder,Vec pivot,double radius,double lastRadius,double start,
    double degrees,unsigned count,double duration,bool spin) {
    if (!recorder.begin()) return false;
    const auto original=recorder.frames.front().poses;
    auto origin=center(original);
    auto anchors=orbit(pivot,radius,lastRadius,start,degrees,count,spin,true);
    recorder.frames.clear();
    for (std::size_t i=0;i<anchors.size();++i) {
        auto const& anchor=anchors[i];
        Frame f{original,duration*i/(anchors.size()-1)};
        for (auto& pose:f.poses) {
            pose.p=anchor.p+rotate(pose.p-origin,anchor.angle);
            pose.angle+=anchor.angle;
        }
        recorder.frames.push_back(std::move(f));
    }
    recorder.loop=false;recorder.easing=0;recorder.curveEditing=false;
    recorder.curves.assign(recorder.frames.size()-1,{});
    recorder.focus(0);
    recorder.status="Orbita preparada. Revisa el recorrido y exporta los triggers en Keyframes.";
    return true;
}

struct SavedTake {
    std::string name;
    std::vector<Frame> frames;
    std::vector<Curve> curves;
    bool loop=false,smooth=false;
};
class Takes {
    static constexpr char key[]="animation-templates-v1";
    static constexpr std::size_t maxPoints=6000;
    static matjson::Value array(std::initializer_list<double> numbers) {
        std::vector<matjson::Value> result;
        for (auto value:numbers) result.emplace_back(value);
        return result;
    }
    static std::vector<matjson::Value> arr(matjson::Value const& value) {
        auto a=value.asArray();
        return a?a.unwrap():std::vector<matjson::Value>{};
    }
    static std::vector<matjson::Value> arr(matjson::Value const& row,char const* field) {
        auto value=row.get(field);
        return value?arr(value.unwrap()):std::vector<matjson::Value>{};
    }
    static std::optional<double> decimal(matjson::Value const& v) {
        auto n=v.asDouble();
        if (!n || !std::isfinite(n.unwrap())) return {};
        return n.unwrap();
    }
    template<std::size_t N>
    static std::optional<std::array<double,N>> tuple(matjson::Value const& value) {
        auto vals=arr(value);
        if (vals.size()!=N) return {};
        std::array<double,N> out{};
        for (std::size_t i=0;i<N;++i) {
            auto n=decimal(vals[i]);
            if (!n) return {};
            out[i]=*n;
        }
        return out;
    }
public:
    static std::vector<SavedTake> load() {
        auto raw=Mod::get()->getSavedValue<std::string>(key,"[]");
        std::vector<SavedTake> out;
        if (raw.size()>1800000) return out;
        for (auto const& item:arr(matjson::parse(raw).unwrapOrDefault())) {
            SavedTake take;
            take.name=item.get<std::string>("name").unwrapOrDefault();
            take.loop=item.get<bool>("loop").unwrapOrDefault();
            take.smooth=item.get<bool>("smooth").unwrapOrDefault();
            auto poses=arr(item,"frames");
            if (take.name.empty() || take.name.size()>80 || poses.size()<2 || poses.size()>Recorder::frameLimit) continue;
            double last=-1.;
            std::size_t expected=0;
            bool okay=true;
            for (auto const& row:poses) {
                auto time=row.get<double>("at").unwrapOr(-1.);
                auto points=arr(row,"objects");
                if (!std::isfinite(time) || time<=last || time>3200. || (last<0. && time!=0.) || points.empty() ||
                    points.size()>Recorder::actorLimit || poses.size()*points.size()>maxPoints ||
                    (expected && points.size()!=expected)) {okay=false;break;}
                expected=points.size();last=time;
                Frame f{{},time};
                for (auto const& value:points) {
                    auto values=tuple<5>(value);
                    if (!values) {okay=false;break;}
                    auto const& p=*values;
                    Pose pose{{p[0],p[1]},p[2],p[3],p[4]};
                    if (!valid(pose) || std::abs(pose.angle)>100000.) {okay=false;break;}
                    f.poses.push_back(pose);
                }
                if (!okay) break;
                take.frames.push_back(std::move(f));
            }
            if (!okay) continue;
            for (auto const& row:arr(item,"curves")) {
                auto p=tuple<5>(row);
                if (!p || take.curves.size()>=poses.size()-1) break;
                take.curves.push_back({{std::clamp((*p)[0],-500000.,500000.),std::clamp((*p)[1],-500000.,500000.)},
                    {std::clamp((*p)[2],-500000.,500000.),std::clamp((*p)[3],-500000.,500000.)},
                    static_cast<int>(std::clamp((*p)[4],-12.,12.))});
            }
            take.curves.resize(take.frames.size()-1);
            auto styles=arr(item,"curveStyles");
            for (std::size_t i=0;i<styles.size() && i<take.curves.size();++i) if (auto v=tuple<2>(styles[i])) {
                take.curves[i].quality=static_cast<unsigned>(std::clamp((*v)[0],1.,100.));
                take.curves[i].orient=(*v)[1]!=0.;
            }
            auto sets=arr(item,"curveKnots");
            auto bound=[](double v){return std::clamp(v,-500000.,500000.);};
            for (std::size_t i=0;i<sets.size() && i<take.curves.size();++i) {
                auto& knots=take.curves[i].knots;
                double previous=0.;
                for (auto const& row:arr(sets[i])) {
                    auto parsed=tuple<7>(row);
                    if (!parsed || knots.size()>=Curve::maxKnots) break;
                    auto const& k=*parsed;
                    if (k[0]-previous<.00049 || k[0]>.99951) break;
                    knots.push_back({k[0],{bound(k[1]),bound(k[2])},{bound(k[3]),bound(k[4])},{bound(k[5]),bound(k[6])}});
                    previous=k[0];
                }
            }
            out.push_back(std::move(take));
            if (out.size()==24) break;
        }
        return out;
    }
    static bool write(std::span<SavedTake const> list) {
        std::vector<matjson::Value> entries;
        for (auto const& take:list) {
            std::vector<matjson::Value> frames,curves,knotSets,styles;
            for (auto const& frame:take.frames) {
                auto row=matjson::Value::object();
                std::vector<matjson::Value> poses;
                for (auto const& p:frame.poses) poses.push_back(array({p.p.x,p.p.y,p.angle,p.sx,p.sy}));
                row["at"]=frame.at;row["objects"]=std::move(poses);
                frames.push_back(std::move(row));
            }
            bool hasKnots=false;
            for (auto const& c:take.curves) {
                curves.push_back(array({c.in.x,c.in.y,c.out.x,c.out.y,double(c.turns)}));
                styles.push_back(array({double(c.quality),c.orient?1.:0.}));
                std::vector<matjson::Value> knots;
                for (auto const& k:c.knots) knots.push_back(array({k.at,k.offset.x,k.offset.y,k.in.x,k.in.y,k.out.x,k.out.y}));
                hasKnots=hasKnots || !knots.empty();
                knotSets.emplace_back(std::move(knots));
            }
            auto row=matjson::Value::object();
            row["name"]=take.name;row["loop"]=take.loop;row["smooth"]=take.smooth;
            row["frames"]=std::move(frames);row["curves"]=std::move(curves);
            row["curveStyles"]=std::move(styles);
            if (hasKnots) row["curveKnots"]=std::move(knotSets);
            entries.push_back(std::move(row));
        }
        auto raw=matjson::Value(std::move(entries)).dump();
        if (raw.size()>1700000) return false;
        Mod::get()->setSavedValue<std::string>(key,std::move(raw));
        return true;
    }
    static bool store(std::string name,Recorder const& recorder,std::string& error) {
        if (name.empty() || name.size()>80) {error="Escribe un nombre de hasta 48 caracteres.";return false;}
        if (recorder.frames.size()<2 || recorder.frames.size()>Recorder::frameLimit ||
            recorder.objects()*recorder.frames.size()>maxPoints) {
            error="Graba una toma de 2 a 150 poses y menos de 6.000 transformaciones.";return false;
        }
        auto all=load();
        if (std::ranges::any_of(all,[&](auto const& take){return take.name==name;})) {
            error="Ese nombre ya existe. Usa otro para conservar la plantilla anterior.";return false;
        }
        if (all.size()>=24) {error="La biblioteca ya tiene 24 plantillas.";return false;}
        SavedTake take{std::move(name),recorder.frames,recorder.curves,recorder.loop,recorder.easing!=0};
        auto const initial=take.frames.front().poses;
        for (auto& f:take.frames) for (std::size_t i=0;i<initial.size();++i) {
            auto const& start=initial[i];
            auto& p=f.poses[i];
            p.p=p.p-start.p;p.angle-=start.angle;p.sx/=start.sx;p.sy/=start.sy;
            if (!valid(p)) {error="Una escala relativa es demasiado extrema para guardar esta toma.";return false;}
        }
        all.push_back(std::move(take));
        if (!write(all)) {error="Almacenamiento de plantillas lleno.";return false;}
        return true;
    }
    static bool apply(SavedTake const& take,Recorder& recorder,std::string& error) {
        auto chosen=selection(recorder.layer());
        auto expected=take.frames.front().poses.size();
        if (chosen.empty() || (expected!=1 && expected!=chosen.size())) {
            error=fmt::format("Selecciona {} objeto(s) en el mismo orden que la plantilla.",expected);return false;
        }
        std::vector<Frame> frames;
        std::vector<Pose> base;
        for (auto obj:chosen) base.push_back(poseOf(obj));
        auto pivot=center(base);
        for (auto const& original:take.frames) {
            Frame f{{},original.at};
            for (std::size_t i=0;i<base.size();++i) {
                auto const& delta=original.poses[expected==1?0:i];
                auto const& start=base[i];
                auto local=start.p-pivot;
                auto p=start.p+delta.p;
                if (expected==1) p=pivot+delta.p+rotate({local.x*delta.sx,local.y*delta.sy},delta.angle);
                auto pose=Pose{p,start.angle+delta.angle,start.sx*delta.sx,start.sy*delta.sy};
                if (!valid(pose)) {error="La escala resultante es incompatible con esta seleccion.";return false;}
                f.poses.push_back(pose);
            }
            frames.push_back(std::move(f));
        }
        if (!recorder.begin()) {error=recorder.status;return false;}
        recorder.frames=std::move(frames);
        recorder.curves=take.curves;recorder.loop=take.loop;recorder.easing=take.smooth?1:0;
        recorder.focus(0);
        recorder.status="Plantilla cargada como borrador. Revisa antes de crear triggers.";
        return true;
    }
};
}
