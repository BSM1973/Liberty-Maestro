#include "DawTransport.h"
#include <iostream>
#include <stdexcept>
#include <limits>
#include <algorithm>
using namespace maestro;
namespace {
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
bool event(const DawBatch& b,size_t r,int offset,int status,int a,int value=-1){for(size_t i=0;i<b.count[r];++i){auto e=b.events[r][i];if(e.offset==offset&&e.status==status&&e.a==a&&(value<0||e.b==value))return true;}return false;}
size_t count(const DawBatch& b,size_t r,int status,int pitch){size_t n=0;for(size_t i=0;i<b.count[r];++i){auto e=b.events[r][i];if(e.status==status&&e.a==pitch)++n;}return n;}
void ordered(const DawBatch& b,int n){for(size_t r=0;r<roles.size();++r){int prev=-1;for(size_t i=0;i<b.count[r];++i){auto e=b.events[r][i];check(e.offset>=prev&&e.offset>=0&&e.offset<n,"offset order/bounds");prev=e.offset;}}}
}
int main(){try{
 Piece p;p.notes={{0,960,60,90}};ArticulatedArrangement a{};
 a[0].notes={{{0,240,60,90},Articulation::Sustain},{{240,480,62,88},Articulation::Legato},{{720,240,64,80},Articulation::Sustain}};
 a[0].switches={{0,12,24},{240,12,25}};a[0].expression={{0,72},{240,88},{600,100}};a[0].modulation={{0,42},{480,55}};
 a[1].notes={{{0,960,48,80},Articulation::Sustain}};
 EditableTracks edits{};edits[0].cc[3]={{480,127}};edits[0].ccEdited[3]=true;
 auto s=makeDawSchedule(p,a,edits);DawTransport engine;DawBatch b;DawSettings cfg;cfg.route=DawRoute::Both;
 HostBlock h{true,true,false,0.,120.,48000.,0.,0.,12000};
 engine.render(s,cfg,h,1,b);check(event(b,0,0,0x90,24)&&event(b,0,0,0x90,60)&&event(b,0,0,0xb0,11,72)&&event(b,1,0,0x90,48),"initial role events");
 check(!event(b,0,11999,0x80,60)&&count(b,0,0x90,62)==0,"half-open block");ordered(b,h.samples);
 h.ppq=.5;engine.render(s,cfg,h,1,b);check(event(b,0,0,0x80,60)&&event(b,0,0,0x90,25)&&event(b,0,0,0x90,62),"boundary delivery");check(count(b,1,0x90,48)==0,"no duplicate held note");
 size_t ix=0;while(ix<b.count[0]&&b.events[0][ix].status!=0x90)++ix;check(ix<b.count[0]&&b.events[0][ix].a==25,"keyswitch before new note");ordered(b,h.samples);
 h.ppq=1.;h.bpm=60;engine.render(s,cfg,h,1,b);check(event(b,0,0,0xb0,64,127)&&event(b,0,0,0xb0,1,55),"tempo change keeps position");check(count(b,0,0x90,62)==0,"no retrigger tempo change");
 h.ppq=1.25;h.bpm=120;engine.render(s,cfg,h,1,b);check(event(b,0,0,0xb0,11,100)&&event(b,0,6000,0x80,62)&&event(b,0,6000,0x90,64),"new tempo event offsets");ordered(b,h.samples);
 h.playing=false;engine.render(s,cfg,h,1,b);check(event(b,0,0,0x80,64)&&event(b,0,0,0xb0,64,0)&&event(b,1,0,0x80,48),"stop releases generated notes and sustain");engine.render(s,cfg,h,1,b);check(b.count[0]==0&&b.count[1]==0,"no repeated panic");
 h.playing=true;h.ppq=.75;h.samples=1200;engine.render(s,cfg,h,1,b);check(event(b,0,0,0x90,62)&&event(b,0,0,0xb0,11,88)&&event(b,0,0,0x90,25),"seek chases note, CC and keyswitch");
 h.ppq=1.6;engine.render(s,cfg,h,1,b);check(event(b,0,0,0x80,62)&&event(b,0,0,0x90,64)&&event(b,0,0,0xb0,64,127),"forward seek");h.ppq=.2;engine.render(s,cfg,h,1,b);check(event(b,0,0,0x80,64)&&event(b,0,0,0x90,60),"backward seek");
 cfg.chase=false;h.ppq=.75;engine.render(s,cfg,h,2,b);check(!event(b,0,0,0x90,62)&&event(b,0,0,0x80,60),"chase disabled cleanup");
 cfg.chase=true;h.ppq=.75;h.samples=12000;h.looping=true;h.loopStart=.5;h.loopEnd=1.;
 engine.render(s,cfg,h,3,b);check(event(b,0,6000,0x80,62)&&event(b,0,6000,0x90,62)&&event(b,1,6000,0x80,48)&&event(b,1,6000,0x90,48),"in-block loop wrap and chase");ordered(b,h.samples);
 // Loop exactly at block boundary, then wrap in the next callback.
 engine.reset();h.ppq=.5;h.samples=12000;engine.render(s,cfg,h,3,b);check(count(b,0,0x90,62)==1,"loop start once");
 h.ppq=.5;engine.render(s,cfg,h,3,b);check(event(b,0,0,0x80,62)&&event(b,0,0,0x90,62),"exact-boundary loop releases and retriggers");
 // Explicit schedule revision releases old state and chases current arrangement.
 h.looping=false;h.ppq=.75;h.samples=1200;engine.render(s,cfg,h,4,b);check(event(b,0,0,0x80,62)&&event(b,0,0,0x90,62),"revision chase");
 h.looping=false;h.ppq=1.8;h.samples=12000;engine.render(s,cfg,h,4,b);check(event(b,0,4800,0x80,64)&&event(b,0,4800,0xb0,64,0),"end releases sustain");ordered(b,h.samples);
 engine.reset();cfg.origin=4;h.ppq=3.75;h.samples=12000;engine.render(s,cfg,h,5,b);check(event(b,0,6000,0x90,60),"origin shift");
 h.valid=false;engine.render(s,cfg,h,5,b);check(event(b,0,0,0x80,60),"missing transport releases");
 cfg.origin=0;h.valid=true;h.ppq=0;h.samples=12000;engine.render(s,cfg,h,6,b);engine.flush(b);check(event(b,0,0,0x80,60),"route change flush");
 cfg.route=DawRoute::Off;engine.render(s,cfg,h,6,b);check(b.count[0]==0,"off");
 cfg.route=DawRoute::Midi;h.ppq=std::numeric_limits<double>::quiet_NaN();engine.render(s,cfg,h,6,b);check(b.count[0]==0,"invalid PPQ");
 auto dense=s;dense.events[0].clear();for(int i=0;i<5000;++i)dense.events[0].push_back({0,2,0xb0,1,uint8_t(i%128)});
 dense.events[0].insert(dense.events[0].begin(),{0,1,0x90,60,90});h.ppq=0;engine.render(dense,cfg,h,7,b);
 check(b.overflow&&b.count[0]<=dawMaxEvents&&event(b,0,h.samples-1,0x80,60),"bounded overflow releases notes");ordered(b,h.samples);
 std::cout<<"All DAW transport tests passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
