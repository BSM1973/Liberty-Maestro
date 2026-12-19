#include "Articulation.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <tuple>
namespace maestro {
namespace {
constexpr int minDisabled=-1;
constexpr int maxEvents=100000;
struct Group {size_t start,end;int tick,duration,top,velocity;};
int shorten(int length,int percent){return std::max(1,int(std::int64_t(length)*percent/100));}
bool allowedSwitch(size_t role,int pitch){
    if(role>=roles.size()||role==5||pitch<minDisabled||pitch>127)return false;
    auto r=professionalRanges[role];
    return pitch==-1||pitch<r.low||pitch>r.high;
}
std::vector<Group> groups(const std::vector<Note>& ordered){
    std::vector<Group> g;
    for(size_t i=0;i<ordered.size();){size_t j=i+1;int dur=ordered[i].duration,top=ordered[i].pitch,vel=ordered[i].velocity;
        while(j<ordered.size()&&ordered[j].tick==ordered[i].tick){dur=std::max(dur,ordered[j].duration);top=std::max(top,ordered[j].pitch);vel=std::max(vel,ordered[j].velocity);++j;}
        g.push_back({i,j,ordered[i].tick,dur,top,vel});i=j;
    }return g;
}
Articulation choose(size_t role,const std::vector<Group>& g,size_t i,int ppq,float tension,float phrasePosition,Settings s){
    const auto& n=g[i];const bool poly=n.end-n.start>1;
    const bool shortNote=n.duration<=ppq/3;
    const bool longNote=n.duration>=ppq;
    if(role==5)return Articulation::Marcato;
    if(i>0&&i+1<g.size()&&!poly&&(role==0||role==2)){
        auto prev=g[i-1],next=g[i+1];
        if(prev.end-prev.start==1&&next.end-next.start==1&&prev.top==next.top&&std::abs(n.top-prev.top)>=1&&std::abs(n.top-prev.top)<=2&&
           n.tick-prev.tick<=ppq/3&&next.tick-n.tick<=ppq/3)return Articulation::Trill;
    }
    if(role==0&&longNote&&tension>.65f&&s.intensity>=65)return Articulation::Tremolo;
    if(role==0&&shortNote&&s.intensity<=35)return Articulation::Pizzicato;
    if(shortNote){if(role==0&&s.intensity>=50)return Articulation::Spiccato;return Articulation::Staccato;}
    if((role==0||role==1||role==3)&&n.velocity>=102&&s.intensity>=65)return Articulation::Marcato;
    if(longNote&&(role==0||role==1||role==2||role==3)&&s.intensity>=40){
        if(phrasePosition>=0.f&&phrasePosition<.38f)return Articulation::Crescendo;
        if(phrasePosition>.72f)return Articulation::Diminuendo;
    }
    if(i>0&&!poly&&role!=6){const auto& prev=g[i-1];int gap=n.tick-(prev.tick+prev.duration);
        if(prev.end-prev.start==1&&gap>=-ppq/8&&gap<=std::max(1,ppq/12)&&std::abs(n.top-prev.top)<=7)return Articulation::Legato;}
    return Articulation::Sustain;
}
int gate(Articulation a){switch(a){case Articulation::Staccato:return 60;case Articulation::Spiccato:return 45;case Articulation::Pizzicato:return 55;case Articulation::Marcato:return 80;default:return 100;}}
int accent(Articulation a){switch(a){case Articulation::Marcato:return 9;case Articulation::Spiccato:return 4;case Articulation::Pizzicato:return -5;default:return 0;}}
}
const char* articulationName(Articulation a,bool fr) noexcept{
    static constexpr const char* names[][2]={{"Sustain","Sustain"},{"Legato","Legato"},{"Staccato","Staccato"},{"Spiccato","Spiccato"},{"Pizzicato","Pizzicato"},{"Marcato","Marcato"},{"Tremolo","Tremolo"},{"Trille","Trill"},{"Crescendo","Crescendo"},{"Diminuendo","Diminuendo"}};
    size_t i=size_t(a);return i<articulationCount?names[i][fr?0:1]:"—";
}
bool setKeyswitch(ArticulationSettings& s,size_t role,Articulation a,int pitch) noexcept{
    size_t ix=size_t(a);if(ix>=articulationCount||!allowedSwitch(role,pitch))return false;
    if(pitch>=0)for(size_t i=0;i<articulationCount;++i)if(i!=ix&&s.keys[role][i]==pitch)return false;
    s.keys[role][ix]=pitch;return true;
}
ArticulatedArrangement articulate(const Piece& p,const Analysis& analysis,const Arrangement& arrangement,Settings s,const ArticulationSettings& cfg,const ArticulationOverrides* overrides){
    ArticulatedArrangement out{};if(!valid(p))return out;const int end=endTick(p);
    s.intensity=std::clamp(s.intensity,0,100);
    for(size_t role=0;role<roles.size();++role){
        auto ordered=arrangement[role];std::vector<int> manual;
        if(overrides&&(*overrides)[role].size()==ordered.size()){
            std::vector<size_t> order(ordered.size());for(size_t i=0;i<order.size();++i)order[i]=i;
            std::stable_sort(order.begin(),order.end(),[&](size_t a,size_t b){return std::tie(ordered[a].tick,ordered[a].pitch)<std::tie(ordered[b].tick,ordered[b].pitch);});
            auto original=ordered;for(size_t i=0;i<order.size();++i){ordered[i]=original[order[i]];manual.push_back((*overrides)[role][order[i]]);}
        }else std::stable_sort(ordered.begin(),ordered.end(),[](auto a,auto b){return std::tie(a.tick,a.pitch)<std::tie(b.tick,b.pitch);});
        auto& dst=out[role];dst.notes.reserve(ordered.size());
        if(!cfg.enabled){for(auto n:ordered)dst.notes.push_back({n,Articulation::Sustain});continue;}
        auto g=groups(ordered);size_t chord=0,phrase=0;int lastSwitch=-1;std::array<bool,128> musical{};
        for(auto n:ordered)if(n.pitch>=0&&n.pitch<128)musical[n.pitch]=true;
        auto mapNote=[&](Articulation a){int note=cfg.keys[role][size_t(a)];return allowedSwitch(role,note)&&note>=0&&!musical[note]?note:-1;};
        // Explicit sustain mapping is mandatory for safe fallback/reset when an articulation is unmapped.
        int sustain=mapNote(Articulation::Sustain);
        // Emit at most one expression curve per onset; future group onsets bound the previous curve.
        auto cc=[&](int t,int v){if(t<0||t>=end||dst.expression.size()>=maxEvents)return;v=std::clamp(v,0,127);if(!dst.expression.empty()&&dst.expression.back().tick==t){dst.expression.back().value=v;return;}if(dst.expression.empty()||dst.expression.back().value!=v)dst.expression.push_back({t,v});};
        for(size_t i=0;i<g.size();++i){auto n=g[i];
            while(chord+1<analysis.chords.size()&&analysis.chords[chord].end<=n.tick)++chord;
            while(phrase+1<analysis.phrases.size()&&analysis.phrases[phrase].end<=n.tick)++phrase;
            float tension=0,position=-1;
            if(!analysis.chords.empty()){auto c=analysis.chords[chord];if(n.tick>=c.start&&n.tick<c.end&&c.root>=0)tension=c.tension;}
            if(!analysis.phrases.empty()){auto ph=analysis.phrases[phrase];if(n.tick>=ph.start&&n.tick<ph.end&&ph.end>ph.start)position=float(n.tick-ph.start)/float(ph.end-ph.start);}
            auto a=choose(role,g,i,p.ppq,tension,position,s);
            if(!manual.empty())for(size_t j=n.start;j<n.end;++j)if(manual[j]>=0&&manual[j]<int(articulationCount)){a=Articulation(manual[j]);break;}
            for(size_t j=n.start;j<n.end;++j){auto value=ordered[j];value.duration=shorten(value.duration,gate(a));value.velocity=std::clamp(value.velocity+accent(a),1,127);dst.notes.push_back({value,a});}
            if(sustain>=0&&role!=5){int key=mapNote(a);if(key<0)key=sustain;
                if(key!=lastSwitch){int t=n.tick;int duration=std::max(1,std::min(p.ppq/32,end-t));if(i+1<g.size())duration=std::min(duration,std::max(1,g[i+1].tick-t));
                    if(t<end&&dst.switches.size()<maxEvents)dst.switches.push_back({t,duration,key});
                    lastSwitch=key;}
            }
            if(cfg.expression&&role!=5){
                int baseline=std::clamp(64+s.intensity/4+int(tension*12),1,120);
                if(a==Articulation::Marcato)baseline+=8;
                if(a==Articulation::Pizzicato)baseline-=10;
                int stop=std::min(end,n.tick+n.duration);if(i+1<g.size())stop=std::min(stop,g[i+1].tick);
                // Crescendo/diminuendo within the sounding group; no CC event extends beyond next onset.
                if((a==Articulation::Crescendo||a==Articulation::Diminuendo)&&stop-n.tick>=4){
                    int delta=a==Articulation::Crescendo?18:-18;
                    int first=baseline-delta/2;
                    for(int step=0;step<4;++step){int t=n.tick+int(std::int64_t(stop-n.tick-1)*step/3);cc(t,first+delta*step/3);}
                }else cc(n.tick,baseline);
            }
        }
    }
    return out;
}
}
