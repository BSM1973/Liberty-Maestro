#include "Articulation.h"
#include <stdexcept>
#include <iostream>
using namespace maestro;
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
int main(){try{
    Piece p;p.notes={{0,480,60,90},{480,480,62,90},{960,480,64,90},{1440,480,65,90},{1920,480,67,90}};
    auto a=analyzeMidi(p);Arrangement in{};in[0]={{0,120,60,80},{0,120,64,80},{480,900,60,80},{1440,120,64,80}};
    in[2]={{0,480,72,80},{480,480,74,80},{960,80,74,80},{1040,80,75,80},{1120,80,74,80}};
    in[5]={{0,100,36,90}};
    ArticulationSettings cfg;
    auto r=articulate(p,a,in,{Style::Cinematic,70,60,35},cfg);
    check(r[0].notes[0].articulation==Articulation::Spiccato&&r[0].notes[0].note.duration==54,"spiccato gate");
    check(r[0].notes[1].articulation==r[0].notes[0].articulation,"simultaneous notes agree");
    check(r[2].notes[1].articulation==Articulation::Legato||r[2].notes[1].articulation==Articulation::Crescendo,"connected melodic note");
    check(r[2].notes[3].articulation==Articulation::Trill,"trill pattern");
    check(r[5].expression.empty()&&r[5].switches.empty(),"no drum CC/switch");
    check(r[0].switches.empty(),"no implicit bank-specific switch");
    check(setKeyswitch(cfg,0,Articulation::Spiccato,24),"custom key");
    auto noDefault=articulate(p,a,in,{Style::Cinematic,70,60,35},cfg);check(noDefault[0].switches.empty(),"sustain mapping required");
    check(setKeyswitch(cfg,0,Articulation::Sustain,25),"sustain reset");
    check(!setKeyswitch(cfg,0,Articulation::Marcato,25),"duplicate rejected");
    check(!setKeyswitch(cfg,0,Articulation::Tremolo,60),"musical range rejected");
    check(!setKeyswitch(cfg,5,Articulation::Sustain,24),"drums rejected");
    auto keyed=articulate(p,a,in,{Style::Cinematic,70,60,35},cfg);
    check(keyed[0].switches.size()>=2&&keyed[0].switches.front().pitch==24&&keyed[0].switches.front().tick==0&&keyed[0].switches[1].pitch==25,"mapped switch and sustain fallback");
    for(size_t role=0;role<roles.size();++role){int last=-1;for(auto cc:keyed[role].expression){check(cc.tick>last&&cc.value>=0&&cc.value<=127,"ordered CC bounds");last=cc.tick;}for(auto n:keyed[role].notes)check(n.note.duration>0&&n.note.tick+n.note.duration<=endTick(p),"note timing");}
    cfg.expression=false;auto noCC=articulate(p,a,in,{},cfg);check(noCC[0].expression.empty(),"CC optional");
    cfg.enabled=false;auto dry=articulate(p,a,in,{},cfg);check(dry[0].notes[0].note.duration==120&&dry[0].notes[0].note.velocity==80&&dry[0].switches.empty(),"bypass preserves original");
    check(in[0][0].duration==120,"source arrangement preserved");
    Piece phr;phr.notes={{0,4800,60,80},{0,4800,64,80},{0,4800,67,80}};auto ph=analyzeMidi(phr);ph.phrases={{0,4800,1}};
    Arrangement dyn{};dyn[0]={{0,960,60,80},{3840,960,64,80}};dyn[1]={{0,100,60,80},{1440,480,60,110}};dyn[4]={{0,480,40,70}};
    auto expressive=articulate(phr,ph,dyn,{Style::Cinematic,75,60,35},ArticulationSettings{});
    check(expressive[0].notes[0].articulation==Articulation::Crescendo&&expressive[0].notes[1].articulation==Articulation::Diminuendo,"phrase curves");
    const auto& points=expressive[0].expression;check(points.size()>=7&&points[0].value<points[3].value&&points[3].value>points.back().value&&points.back().tick>=3840,"CC11 rising/falling ramps");
    check(expressive[1].notes[0].articulation==Articulation::Staccato&&expressive[1].notes[1].articulation==Articulation::Marcato,"brass gates");
    check(expressive[4].notes[0].articulation==Articulation::Sustain,"bass sustain");
    Arrangement shortStrings{};shortStrings[0]={{0,100,60,75}};auto pizz=articulate(phr,ph,shortStrings,{Style::Chamber,20,60,35},ArticulationSettings{});check(pizz[0].notes[0].articulation==Articulation::Pizzicato,"quiet string pizzicato");
    Piece dom;dom.notes={{0,960,55,80},{0,960,59,80},{0,960,62,80},{0,960,65,80}};auto da=analyzeMidi(dom);Arrangement trem{};trem[0]={{0,960,67,90}};auto tr=articulate(dom,da,trem,{Style::Epic,85,60,35},ArticulationSettings{});check(tr[0].notes[0].articulation==Articulation::Tremolo,"high tension tremolo");
    Piece longP;longP.ppq=32767;longP.notes={{0,90000000,60,80},{0,90000000,64,80},{0,90000000,67,80}};Arrangement lng{};lng[0]={{0,90000000,60,80}};auto lngA=analyzeMidi(longP);auto lngOut=articulate(longP,lngA,lng,{},ArticulationSettings{});
    check(lngOut[0].notes[0].note.duration==90000000,"long sustain safe");
    check(!lngOut[0].expression.empty(),"long expression");
    std::cout<<"All articulation tests passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
