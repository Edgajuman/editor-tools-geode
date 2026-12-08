#pragma once

#include "Timeline.hpp"
#include <numeric>

namespace picker::timeline {
struct CurveKnot {
    double at=0.;
    Vec offset{},in{},out{};
};
struct Curve {
    static constexpr std::size_t maxKnots=24;
    Vec in{},out{};
    int turns=0;
    unsigned quality=70;
    bool orient=false;
    std::vector<CurveKnot> knots;
    Curve(Vec incoming={},Vec outgoing={},int rotations=0):in(incoming),out(outgoing),turns(rotations){}
};
inline Vec lerp(Vec a,Vec b,double t) {return a+(b-a)*t;}
struct Cubic {
    Vec a,p,q,b;
    double first=0.,last=1.;
    Vec at(double t) const {
        auto u=lerp(a,p,t),v=lerp(p,q,t),w=lerp(q,b,t);
        return lerp(lerp(u,v,t),lerp(v,w,t),t);
    }
    Vec tangent(double t) const {
        auto result=lerp(lerp(p-a,q-p,t),lerp(q-p,b-q,t),t);
        return norm(result)>.00001?result:b-a;
    }
};
inline Vec knotPoint(Vec a,Vec b,CurveKnot const& knot) {
    return lerp(a,b,knot.at)+knot.offset;
}
inline Cubic curvePiece(Vec a,Vec b,Curve const& curve,std::size_t index) {
    auto start=index?knotPoint(a,b,curve.knots[index-1]):a;
    auto finish=index<curve.knots.size()?knotPoint(a,b,curve.knots[index]):b;
    auto out=index?curve.knots[index-1].out:curve.out;
    auto in=index<curve.knots.size()?curve.knots[index].in:curve.in;
    return {start,lerp(start,finish,1./3.)+out,lerp(start,finish,2./3.)+in,finish,
        index?curve.knots[index-1].at:0.,index<curve.knots.size()?curve.knots[index].at:1.};
}
inline Cubic curvePieceAt(Vec a,Vec b,Curve const& curve,double t) {
    auto it=std::upper_bound(curve.knots.begin(),curve.knots.end(),t,[](double at,auto const& k){return at<k.at;});
    return curvePiece(a,b,curve,std::size_t(it-curve.knots.begin()));
}
inline double pieceTime(Cubic const& piece,double t) {
    return std::clamp((t-piece.first)/(piece.last-piece.first),0.,1.);
}
inline Vec bezier(Vec a,Vec b,Curve const& curve,double t) {
    auto piece=curvePieceAt(a,b,curve,t);
    return piece.at(pieceTime(piece,t));
}
inline Vec curveTangent(Vec a,Vec b,Curve const& curve,double t) {
    auto piece=curvePieceAt(a,b,curve,t);
    return piece.tangent(pieceTime(piece,t));
}
inline Vec& outgoing(Curve& curve,std::size_t segment) {
    return segment?curve.knots[segment-1].out:curve.out;
}
inline Vec& incoming(Curve& curve,std::size_t segment) {
    return segment<curve.knots.size()?curve.knots[segment].in:curve.in;
}
inline bool splitCurve(Vec a,Vec b,Curve& curve,std::size_t index,double t) {
    if (index>curve.knots.size() || curve.knots.size()>=Curve::maxKnots ||
        !std::isfinite(t) || t<.025 || t>.975) return false;
    auto old=curvePiece(a,b,curve,index);
    auto at=std::lerp(old.first,old.last,t);
    if (at-old.first<.0005 || old.last-at<.0005) return false;
    auto p=lerp(old.a,old.p,t),q=lerp(old.p,old.q,t),r=lerp(old.q,old.b,t);
    auto s=lerp(p,q,t),h=lerp(q,r,t);
    auto point=lerp(s,h,t);
    if (norm(point-old.a)<.01 || norm(point-old.b)<.01) return false;
    outgoing(curve,index)=p-lerp(old.a,point,1./3.);
    incoming(curve,index)=r-lerp(point,old.b,2./3.);
    curve.knots.insert(curve.knots.begin()+static_cast<std::ptrdiff_t>(index),
        {at,point-lerp(a,b,at),s-lerp(old.a,point,2./3.),h-lerp(point,old.b,1./3.)});
    return true;
}
inline bool joinCurve(Vec a,Vec b,Curve& curve,std::size_t knot) {
    if (knot>=curve.knots.size()) return false;
    auto left=curvePiece(a,b,curve,knot),right=curvePiece(a,b,curve,knot+1);
    auto ratio=std::clamp((left.last-left.first)/(right.last-left.first),.002,.998);
    auto p=left.a+(left.p-left.a)*(1./ratio);
    auto q=right.b+(right.q-right.b)*(1./(1.-ratio));
    outgoing(curve,knot)=p-lerp(left.a,right.b,1./3.);
    incoming(curve,knot+1)=q-lerp(left.a,right.b,2./3.);
    curve.knots.erase(curve.knots.begin()+static_cast<std::ptrdiff_t>(knot));
    return true;
}
inline double distanceToSegment(Vec p,Vec a,Vec b,double* t=nullptr) {
    auto v=b-a;
    auto size=dot(v,v);
    auto fraction=size>1.e-8?std::clamp(dot(p-a,v)/size,0.,1.):0.;
    if (t) *t=fraction;
    return norm(p-(a+v*fraction));
}
enum class CurvePart { Out,In,Knot,Stroke };
struct CurveHit {CurvePart part;std::size_t index;double t,distance;};
inline std::optional<CurveHit> hitCurve(Vec a,Vec b,Curve const& curve,Vec point,double radius,
    bool controls,bool stroke,bool onlyKnots=false) {
    std::optional<CurveHit> found;
    auto offer=[&](CurvePart part,std::size_t i,double t,double distance) {
        if (distance<radius && (!found || distance<found->distance)) found=CurveHit{part,i,t,distance};
    };
    if (controls) {
        for (std::size_t i=0;i<curve.knots.size();++i)
            offer(CurvePart::Knot,i,0.,norm(point-knotPoint(a,b,curve.knots[i])));
        if (!onlyKnots) for (std::size_t i=0;i<=curve.knots.size();++i) {
            auto c=curvePiece(a,b,curve,i);
            offer(CurvePart::Out,i,0.,norm(point-c.p));
            offer(CurvePart::In,i,0.,norm(point-c.q));
        }
    }
    if (found || !stroke) return found;
    for (std::size_t i=0;i<=curve.knots.size();++i) {
        auto c=curvePiece(a,b,curve,i);
        auto previous=c.a;
        for (int j=1;j<=24;++j) {
            auto next=c.at(j/24.);
            double nearT=0.;
            auto distance=distanceToSegment(point,previous,next,&nearT);
            offer(CurvePart::Stroke,i,(j-1+nearT)/24.,distance);
            previous=next;
        }
    }
    return found;
}
inline void dragOnCurve(Curve& curve,CurveHit hit,Vec delta) {
    delta={std::clamp(delta.x,-50000.,50000.),std::clamp(delta.y,-50000.,50000.)};
    if (hit.part==CurvePart::Knot) {
        if (hit.index>=curve.knots.size()) return;
        auto& knot=curve.knots[hit.index];
        auto shift=delta*(1./3.);
        knot.offset=knot.offset+delta;
        knot.in=knot.in+shift;knot.out=knot.out+shift;
        auto& left=outgoing(curve,hit.index);
        auto& right=incoming(curve,hit.index+1);
        left=left-shift;right=right-shift;
        return;
    }
    if (hit.index>curve.knots.size()) return;
    if (hit.part==CurvePart::Stroke) delta=delta*(4./3.);
    if (hit.part!=CurvePart::In) {
        auto& handle=outgoing(curve,hit.index);
        handle=handle+delta;
    }
    if (hit.part!=CurvePart::Out) {
        auto& handle=incoming(curve,hit.index);
        handle=handle+delta;
    }
}
inline double smoothPhase(double t) {return t*t*(3.-2.*t);}
inline double timeForPhase(double t) {
    if (t<=0. || t>=1.) return t;
    double a=0.,b=1.;
    for (int i=0;i<24;++i) {
        auto middle=(a+b)*.5;
        if (smoothPhase(middle)<t) a=middle;else b=middle;
    }
    return (a+b)*.5;
}
inline double snapBeat(double seconds,double bpm,unsigned division,double offset) {
    auto step=60./(std::clamp(bpm,20.,400.)*std::clamp(division,1u,8u));
    return offset+std::round((seconds-offset)/step)*step;
}
inline std::vector<Frame> expand(std::span<Frame const> frames,std::span<Curve const> curves,
    bool smooth,bool closed=false,std::size_t limit=1800) {
    if (frames.empty() || frames.front().poses.empty() || (closed && frames.size()<2)) return {};
    auto count=frames.size()+(closed?1:0);
    auto out=std::vector<Frame>{frames.front()};
    static Curve const straight;
    for (std::size_t i=1;i<count;++i) {
        auto const& authored=frames[(i-1)%frames.size()];
        auto const& target=frames[i%frames.size()];
        auto begin=out.back();
        auto end=target;
        if (end.poses.size()!=begin.poses.size()) return {};
        if (i==frames.size()) end.at=authored.at+frames[1].at-frames[0].at;
        auto const& curve=i-1<curves.size()?curves[i-1]:straight;
        auto a=center(begin.poses),b=center(end.poses);
        auto reach=std::max(norm(curve.in),norm(curve.out));
        auto bend=reach>.05;
        auto turn=360.*std::clamp(curve.turns,-12,12);
        auto density=std::clamp(curve.quality,1u,100u)/70.;
        auto samples=bend?std::clamp(4+static_cast<int>(std::sqrt(reach)*2.*density),4,90):(smooth?10:1);
        auto delta=end.poses[0].angle-authored.poses[0].angle;
        auto ratio=end.poses[0].sx/begin.poses[0].sx;
        bool rigid=begin.poses.size()>1 && std::isfinite(ratio);
        double radius=0.;
        for (std::size_t j=0;j<begin.poses.size();++j) {
            auto const& from=begin.poses[j];
            auto& to=end.poses[j];
            auto difference=to.angle-authored.poses[j].angle;
            if (i==frames.size()) difference=shortest(difference);
            to.angle=from.angle+difference+turn;
            auto local=from.p-a;
            radius=std::max(radius,norm(local));
            rigid=rigid && std::abs(difference-delta)<.1 &&
                norm(rotate(local*ratio,delta)-(to.p-b))<.15 &&
                std::abs(to.sx/from.sx-ratio)<.002 && std::abs(to.sy/from.sy-ratio)<.002;
            samples=std::max(samples,static_cast<int>(std::ceil(std::abs(to.angle-from.angle)/(smooth?48.:75.))));
        }
        if (rigid && std::abs(delta+turn)>.5) {
            auto angleStep=std::clamp(115./std::sqrt(std::max(1.,radius*(1.+ratio))),3.,15.);
            samples=std::max(samples,static_cast<int>(std::ceil(std::abs(delta+turn)/angleStep)));
        }
        if (out.size()+static_cast<std::size_t>(samples)>limit) return {};
        std::vector<double> fractions;
        fractions.reserve(samples+curve.knots.size()*6);
        for (int j=1;j<=samples;++j) fractions.push_back(double(j)/samples);
        if (!curve.knots.empty()) {
            for (std::size_t j=0;j<=curve.knots.size();++j) {
                auto c=curvePiece(a,b,curve,j);
                auto bend=std::max(norm(c.p-lerp(c.a,c.b,1./3.)),norm(c.q-lerp(c.a,c.b,2./3.)));
                auto n=std::clamp(2+static_cast<int>(std::sqrt(bend)*1.55*density),2,55);
                for (int k=1;k<=n;++k) {
                    auto t=std::lerp(c.first,c.last,double(k)/n);
                    fractions.push_back(smooth?timeForPhase(t):t);
                }
            }
            std::sort(fractions.begin(),fractions.end());
            fractions.erase(std::unique(fractions.begin(),fractions.end(),[](double x,double y){return y-x<.00001;}),fractions.end());
            fractions.back()=1.;
            if (out.size()+fractions.size()>limit) return {};
        }
        for (auto fraction:fractions) {
            auto t=smooth?smoothPhase(fraction):fraction;
            Frame frame{{},std::lerp(begin.at,end.at,fraction)};
            auto guide=bezier(a,b,curve,t);
            auto linear=lerp(a,b,t);
            frame.poses.reserve(begin.poses.size());
            for (std::size_t k=0;k<begin.poses.size();++k) {
                auto pose=continuousMix(begin.poses[k],end.poses[k],t);
                if (rigid && fraction<1.)
                    pose.p=guide+rotate((begin.poses[k].p-a)*std::lerp(1.,ratio,t),(delta+turn)*t);
                else pose.p=pose.p+(guide-linear);
                if (curve.orient && fraction<1.) {
                    auto tangentAngle=[](Vec v) {return -std::atan2(v.y,v.x)*180./std::numbers::pi;};
                    auto start=tangentAngle(curveTangent(a,b,curve,0.));
                    auto finish=tangentAngle(curveTangent(a,b,curve,1.));
                    auto baseline=start+shortest(finish-start)*t;
                    auto adjustment=shortest(tangentAngle(curveTangent(a,b,curve,t))-baseline);
                    if (rigid) pose.p=guide+rotate(pose.p-guide,adjustment);
                    pose.angle+=adjustment;
                }
                frame.poses.push_back(pose);
            }
            out.push_back(std::move(frame));
        }
    }
    return out;
}

struct Anchor {Vec p; double angle=0;};
inline std::vector<Pose> distributeAxis(std::span<Pose const> input,unsigned axis,double gap) {
    if (input.size()<2 || axis>1 || !std::isfinite(gap) || gap<0. || gap>20000.) return {};
    std::vector<std::size_t> order(input.size());
    std::iota(order.begin(),order.end(),0);
    auto coordinate=[&](Pose const& pose){return axis?pose.p.y:pose.p.x;};
    auto lane=[&](Pose const& pose){return axis?pose.p.x:pose.p.y;};
    std::ranges::sort(order,[&](auto a,auto b) {
        auto x=lane(input[a]),y=lane(input[b]);
        if (x==y) return coordinate(input[a])==coordinate(input[b])?a<b:coordinate(input[a])<coordinate(input[b]);
        return x<y;
    });
    std::vector<Pose> result(input.begin(),input.end());
    std::vector<std::vector<std::size_t>> lanes;
    for (auto index:order) {
        auto found=std::ranges::find_if(lanes,[&](auto const& group) {
            double center=0.;
            for (auto member:group) center+=lane(input[member]);
            center/=group.size();
            return std::abs(lane(input[index])-center)<=8.;
        });
        if (found==lanes.end()) lanes.push_back({index}); else found->push_back(index);
    }
    if (lanes.size()==input.size()) lanes={order};
    for (auto const& group:lanes) {
        if (group.size()<2) continue;
        auto first=coordinate(input[group.front()]),last=coordinate(input[group.front()]);
        for (auto index:group) {first=std::min(first,coordinate(input[index]));last=std::max(last,coordinate(input[index]));}
        auto center=(first+last)*.5;
        auto sorted=group;
        std::ranges::sort(sorted,[&](auto a,auto b){return coordinate(input[a])==coordinate(input[b])?a<b:coordinate(input[a])<coordinate(input[b]);});
        for (std::size_t i=0;i<sorted.size();++i) {
            auto value=center+(double(i)-double(sorted.size()-1)*.5)*gap;
            auto& point=result[sorted[i]].p;
            if (axis) point.y=value; else point.x=value;
        }
    }
    return result;
}
struct GridFootprint {Vec min,max;};
inline std::vector<Pose> packOnGrid(std::span<Pose const> poses,std::span<GridFootprint const> bounds,
    unsigned axis,double cell=30.) {
    if (poses.size()<2 || poses.size()!=bounds.size() || axis>1 || !std::isfinite(cell) || cell<=0.) return {};
    auto at=[](Vec point,unsigned direction){return direction?point.y:point.x;};
    auto middle=[&](std::size_t i,unsigned direction){return (at(bounds[i].min,direction)+at(bounds[i].max,direction))*.5;};
    auto spans=[&](std::size_t i,unsigned direction){return at(bounds[i].max,direction)-at(bounds[i].min,direction);};
    std::vector<std::size_t> order(poses.size());
    std::iota(order.begin(),order.end(),0);
    double min=std::numeric_limits<double>::infinity(),max=-min;
    double crossMin=min,crossMax=max,crossSpan=0.,width=0.;
    std::vector<double> cells(poses.size());
    for (std::size_t i=0;i<poses.size();++i) {
        if (!valid(poses[i])) return {};
        auto main=spans(i,axis),cross=spans(i,1-axis);
        if (main<0. || cross<0. || !std::isfinite(main+cross) || main>10000. || cross>10000.) return {};
        cells[i]=std::max(1.,std::ceil(main/cell-1.e-5))*cell;
        width+=cells[i];
        min=std::min(min,at(bounds[i].min,axis));max=std::max(max,at(bounds[i].max,axis));
        crossMin=std::min(crossMin,at(bounds[i].min,1-axis));crossMax=std::max(crossMax,at(bounds[i].max,1-axis));
        crossSpan=std::max(crossSpan,cross);
    }
    std::ranges::stable_sort(order,[&](auto a,auto b) {
        if (middle(a,axis)!=middle(b,axis)) return middle(a,axis)<middle(b,axis);
        return middle(a,1-axis)<middle(b,1-axis);
    });
    auto cursor=std::round(((min+max)*.5-width*.5)/cell)*cell;
    auto laneWidth=std::max(1.,std::ceil(crossSpan/cell-1.e-5))*cell;
    auto lane=std::round(((crossMin+crossMax)*.5-laneWidth*.5)/cell)*cell+laneWidth*.5;
    auto out=std::vector<Pose>(poses.begin(),poses.end());
    for (auto index:order) {
        auto offset=cursor+cells[index]*.5-middle(index,axis);
        auto side=lane-middle(index,1-axis);
        out[index].p=out[index].p+(axis?Vec{side,offset}:Vec{offset,side});
        cursor+=cells[index];
        if (!valid(out[index])) return {};
    }
    return out;
}
inline double bearing(Vec v) {return -std::atan2(v.y,v.x)*180./std::numbers::pi;}
inline std::vector<Anchor> repeat(std::span<Vec const> path,unsigned copies,bool tangent,bool closed=false) {
    if (path.size()<2 || !copies) return {};
    std::vector<double> distances{0.};
    for (std::size_t i=1;i<path.size();++i) distances.push_back(distances.back()+norm(path[i]-path[i-1]));
    if (distances.back()<.1) return {};
    std::vector<Anchor> result;
    for (unsigned i=0;i<copies;++i) {
        auto at=distances.back()*i/std::max(1u,closed?copies:copies-1);
        auto it=std::upper_bound(distances.begin(),distances.end(),at);
        auto k=std::clamp<std::size_t>(it-distances.begin(),1,distances.size()-1);
        auto length=distances[k]-distances[k-1];
        auto t=length>.00001?(at-distances[k-1])/length:1.;
        result.push_back({lerp(path[k-1],path[k],t),tangent?bearing(path[k]-path[k-1]):0.});
    }
    return result;
}
inline std::vector<Pose> alignCenters(std::span<Pose const> input,unsigned axis) {
    if (input.empty() || axis>1) return {};
    auto out=std::vector<Pose>(input.begin(),input.end());
    auto target=0.;
    for (auto const& pose:input) target+=axis?pose.p.y:pose.p.x;
    target/=input.size();
    for (auto& pose:out) (axis?pose.p.y:pose.p.x)=target;
    return out;
}
inline std::vector<Anchor> gridPattern(Vec origin,unsigned columns,unsigned rows,double gapX,double gapY) {
    columns=std::clamp(columns,1u,20u);
    rows=std::clamp(rows,1u,20u);
    gapX=std::clamp(std::isfinite(gapX)?gapX:0.,-10000.,10000.);
    gapY=std::clamp(std::isfinite(gapY)?gapY:0.,-10000.,10000.);
    std::vector<Anchor> out;
    out.reserve(std::min<unsigned>(columns*rows,400));
    for (unsigned row=0;row<rows;++row) for (unsigned column=0;column<columns;++column) {
        auto x=(double(column)-double(columns-1)*.5)*gapX;
        auto y=(double(rows-1)*.5-double(row))*gapY;
        out.push_back({origin+Vec{x,y},0.});
    }
    return out;
}
inline std::vector<Anchor> orbit(Vec pivot,double radius,double endRadius,double first,double sweep,
    unsigned count,bool orient,bool includeEnd) {
    std::vector<Anchor> result;
    for (unsigned i=0;i<count;++i) {
        auto t=i/double(std::max(1u,includeEnd?count-1:count));
        auto angle=first+sweep*t;
        result.push_back({pivot+rotate({std::lerp(radius,endRadius,t),0},angle),orient?sweep*t:0.});
    }
    return result;
}
}
