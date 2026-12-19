#include "Performance.h"
#include <algorithm>
#include <cmath>
#include <tuple>
namespace maestro {
namespace {
constexpr int maxCurve=4096;
constexpr double pi=3.14159265358979323846;
struct Group {size_t begin,end;int tick,renderTick;};
struct Character {double timing,velocity,phrase;int centre;};
constexpr std::array<Character,7> characters{{
    {1.,1.,1.,78},{.7,1.1,.9,83},{1.15,.85,1.05,74},{.8,.7,1.1,74},
    {.55,.7,.65,79},{.45,1.25,0.,85},{.85,.85,.85,78}
}};
uint32_t mix(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
double noise(uint32_t seed,size_t role,int tick,uint32_t salt){
    return double(mix(seed^uint32_t(role*0x9e3779b9u)^uint32_t(tick)^salt))/2147483647.5-1.;
}
double finiteUnit(float v){return std::isfinite(v)?std::clamp(double(v),0.,1.):0.;}
double phraseEnvelope(const Analysis& a,int tick){
    auto it=std::upper_bound(a.phrases.begin(),a.phrases.end(),tick,[](int t,const Phrase& p){return t<p.start;});
    if(it==a.phrases.begin())return 0.;
    --it;
    if(tick>=it->end||it->end<=it->start)return 0.;
    const double x=double(tick-it->start)/(it->end-it->start);
    // arcs peak slightly late, leave room for the phrase ending.
    return std::sin(pi*std::pow(x,1.2))*1.65-.55;
}
double tensionAt(const Analysis& a,int tick){
    auto it=std::upper_bound(a.chords.begin(),a.chords.end(),tick,[](int t,const ChordSpan& c){return t<c.start;});
    if(it==a.chords.begin())return 0.;
    --it;
    return tick<it->end&&it->root>=0?finiteUnit(it->tension):0.;
}
void point(std::vector<ControllerPoint>& curve,int tick,int value){
    value=std::clamp(value,0,127);
    if(!curve.empty()&&curve.back().tick==tick){curve.back().value=value;return;}
    if(curve.empty()||curve.back().value!=value)curve.push_back({tick,value});
}
void limitCurve(std::vector<ControllerPoint>& curve){
    if(curve.size()<=maxCurve)return;
    std::vector<ControllerPoint> compact;compact.reserve(maxCurve);
    for(size_t i=0;i<maxCurve;++i)compact.push_back(curve[i*(curve.size()-1)/(maxCurve-1)]);
    curve.swap(compact);
}
}
PerformanceSettings sanitizePerformance(PerformanceSettings s) noexcept{
    s.profile=PerformanceProfile(std::clamp(int(s.profile),0,2));s.seed=std::clamp(s.seed,1u,1000000u);
    for(auto& r:s.role){r.dynamics=std::clamp(r.dynamics,0,100);r.timing=std::clamp(r.timing,0,100);r.phrasing=std::clamp(r.phrasing,0,100);}return s;
}
void applyPerformance(const Piece& p,const Analysis& a,const PerformanceSettings& input,bool expressionEnabled,
                      const EditableTracks& edits,ArticulatedArrangement& out){
    if(!input.enabled||!valid(p))return;
    const auto cfg=sanitizePerformance(input);const int end=endTick(p);
    const double scale=cfg.profile==PerformanceProfile::Intimate?.65:cfg.profile==PerformanceProfile::Epic?1.35:1.;
    for(size_t role=0;role<roles.size();++role){
        auto& t=out[role];const auto& s=cfg.role[role];const auto& ch=characters[role];
        if(edits[role].locked||t.notes.empty()||(!s.dynamics&&!s.timing&&!s.phrasing))continue;
        // The articulation engine emits ordered, valid, common-onset note groups.
        std::vector<Group> groups;groups.reserve(t.notes.size());
        for(size_t i=0;i<t.notes.size();){size_t j=i+1;int tick=t.notes[i].note.tick;while(j<t.notes.size()&&t.notes[j].note.tick==tick)++j;groups.push_back({i,j,tick,tick});i=j;}
        for(size_t i=0;i<groups.size();++i){
            auto& g=groups[i];int maxShift=int(std::lround(p.ppq/32.0*ch.timing*s.timing/100.));
            int low=i?groups[i-1].tick+(g.tick-groups[i-1].tick)/2+1:0;
            int high=i+1<groups.size()?g.tick+(groups[i+1].tick-g.tick)/2:end-1;
            // Keep at least one tick between adjacent groups even on dense material.
            low=std::min(low,g.tick);high=std::max(g.tick,std::min(high,end-1));
            const int jitter=int(std::lround(noise(cfg.seed,role,g.tick,0x145eu)*maxShift));
            g.renderTick=std::clamp(g.tick+jitter,low,high);
            const double arc=phraseEnvelope(a,g.tick), tension=tensionAt(a,g.tick);
            double dyn=scale*ch.velocity*s.dynamics/100.;
            for(size_t n=g.begin;n<g.end;++n){
                auto& note=t.notes[n].note;note.tick=g.renderTick;
                if(s.dynamics){double accent=(g.tick%p.ppq==0?2.:0.)+(tension*5.)+arc*4.*s.phrasing/100.;
                    double random=noise(cfg.seed,role,g.tick,0x4921u)*4.+noise(cfg.seed,role,g.tick,uint32_t(note.pitch)+0x6510u)*2.;
                    note.velocity=std::clamp(note.velocity+int(std::lround(dyn*(accent+random))),1,127);}
            }
        }
        // MIDI note-off pairing: do not overlap same pitches, and never exceed source duration.
        std::array<int,128> next;next.fill(end);
        for(auto it=t.notes.rbegin();it!=t.notes.rend();++it){auto& n=it->note;
            if(n.pitch<0||n.pitch>127)continue;
            n.duration=std::clamp(n.duration,1,std::max(1,next[size_t(n.pitch)]-n.tick));next[size_t(n.pitch)]=n.tick;
        }
        auto shifted=[&](int tick){auto g=std::lower_bound(groups.begin(),groups.end(),tick,[](const Group& x,int v){return x.tick<v;});return g!=groups.end()&&g->tick==tick?g->renderTick:tick;};
        for(auto& k:t.switches)k.tick=shifted(k.tick);
        for(size_t i=0;i<t.switches.size();++i){auto& k=t.switches[i];k.duration=std::max(1,std::min(k.duration,(i+1<t.switches.size()?t.switches[i+1].tick:end)-k.tick));}
        // Retiming existing CC11 events follows their original onset group. Do not shift manual curves.
        if(!edits[role].ccEdited[2]&&s.timing){
            std::vector<ControllerPoint> moved;size_t i=0;
            for(auto c:t.expression){while(i+1<groups.size()&&groups[i+1].tick<=c.tick)++i;auto g=groups[i];
                auto cap=i+1<groups.size()?groups[i+1].renderTick-1:end-1;
                point(moved,std::clamp(c.tick+g.renderTick-g.tick,g.renderTick,std::max(g.renderTick,cap)),c.value);}
            t.expression.swap(moved);
        }
        if(!expressionEnabled||role==5||!s.phrasing)continue;
        std::vector<ControllerPoint> cc11,cc1;
        cc11.reserve(groups.size()*3);if(cfg.modulation)cc1.reserve(groups.size()*3);
        size_t baselineIdx=0;
        for(size_t i=0;i<groups.size();++i){
            auto g=groups[i];int stop=g.renderTick+1;
            for(size_t j=g.begin;j<g.end;++j)stop=std::max(stop,t.notes[j].note.tick+t.notes[j].note.duration);
            stop=std::min(stop,i+1<groups.size()?groups[i+1].renderTick:end);
            int steps=std::clamp((stop-g.renderTick)/std::max(1,p.ppq/8)+1,1,16);
            for(int j=0;j<steps;++j){
                int tick=g.renderTick+(steps==1?0:int(int64_t(stop-g.renderTick-1)*j/(steps-1)));
                while(baselineIdx+1<t.expression.size()&&t.expression[baselineIdx+1].tick<=tick)++baselineIdx;
                double baseline=t.expression.empty()?ch.centre:t.expression[baselineIdx].value;
                double x=steps==1?0.:double(j)/(steps-1);
                const auto art=t.notes[g.begin].articulation;
                double local=art==Articulation::Crescendo?x*2.-1.:art==Articulation::Diminuendo?1.-2.*x:std::sin(pi*x)*.45;
                double arc=phraseEnvelope(a,tick);
                double amount=scale*ch.phrase*s.phrasing/100.;
                double value=baseline+amount*(16.*arc+9.*local+6.*tensionAt(a,tick));
                if(!edits[role].ccEdited[2])point(cc11,tick,int(std::lround(value)));
                if(cfg.modulation&&!edits[role].ccEdited[0])point(cc1,tick,int(std::lround(45.+amount*(30.*arc+18.*local+14.*tensionAt(a,tick)))));
            }
        }
        if(!edits[role].ccEdited[2]){limitCurve(cc11);t.expression.swap(cc11);}
        if(cfg.modulation&&!edits[role].ccEdited[0]){limitCurve(cc1);t.modulation.swap(cc1);}
    }
}
}
