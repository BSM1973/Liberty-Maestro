#include "DawTransport.h"
#include <algorithm>
#include <cmath>
namespace maestro {
namespace {
constexpr double epsilon=1e-7; // MIDI ticks, not samples.
constexpr size_t cleanupReserve=130;
}
DawSettings sanitizeDaw(DawSettings s) noexcept{
    s.route=DawRoute(std::clamp(int(s.route),0,3));s.origin=std::isfinite(s.origin)?std::clamp(s.origin,-100000.,100000.):0.;return s;
}
DawSchedule makeDawSchedule(const Piece& p,const ArticulatedArrangement& a,const EditableTracks& edits){
    DawSchedule s;if(!valid(p))return s;s.ppq=p.ppq;s.end=endTick(p);s.events=makeTickTracks(p,a,edits);
    for(size_t r=0;r<roles.size();++r){
        for(auto n:a[r].notes){auto x=n.note;if(x.pitch>=0&&x.pitch<=127&&x.tick>=0&&x.duration>0&&x.tick<=s.end-x.duration)s.notes[r][size_t(x.pitch)].push_back({x.tick,x.tick+x.duration,x.velocity});}
        for(auto& pitch:s.notes[r])std::stable_sort(pitch.begin(),pitch.end(),[](auto x,auto y){return x.start<y.start;});
        s.switches[r]=a[r].switches;
        std::stable_sort(s.switches[r].begin(),s.switches[r].end(),[](auto x,auto y){return x.tick<y.tick;});
        for(auto e:s.events[r])if(e.status==0xb0)for(size_t lane=0;lane<editorControllers.size();++lane)if(e.a==editorControllers[lane])s.controllers[r][lane].push_back({e.tick,e.b});
    }return s;
}
bool DawTransport::push(DawBatch& b,size_t r,int offset,uint8_t status,uint8_t a,uint8_t v,bool cleanup) noexcept{
    if(b.count[r]>=dawMaxEvents-(cleanup?0:cleanupReserve)){b.overflow=true;return false;}
    b.events[r][b.count[r]++]={offset,status,a,v};
    if(status==0x90&&v)active[r].notes[a]=true;
    else if(status==0x80||(status==0x90&&!v))active[r].notes[a]=false;
    else if(status==0xb0&&a==64)active[r].sustain=v>=64;
    return true;
}
void DawTransport::release(DawBatch& b,int offset) noexcept{
    for(size_t r=0;r<roles.size();++r){
        if(active[r].sustain)push(b,r,offset,0xb0,64,0,true);
        for(size_t p=0;p<128;++p)if(active[r].notes[p])push(b,r,offset,0x80,uint8_t(p),0,true);
    }
}
void DawTransport::reset() noexcept{active={};running=false;expected=0.;previousRevision=0;}
void DawTransport::flush(DawBatch& b,int offset) noexcept{b.clear();release(b,offset);running=false;}
void DawTransport::chase(const DawSchedule& s,double tick,int offset,DawBatch& b) noexcept{
    if(tick<=0||tick>=s.end)return;
    for(size_t r=0;r<roles.size();++r){
        auto& keys=s.switches[r];auto k=std::lower_bound(keys.begin(),keys.end(),tick-epsilon,[](auto x,double t){return x.tick<t;});
        if(k!=keys.begin()){--k;if(k->pitch>=0&&k->pitch<128){push(b,r,offset,0x90,uint8_t(k->pitch),80);if(k->tick+k->duration<=tick+epsilon)push(b,r,offset,0x80,uint8_t(k->pitch),0);}}
        for(size_t lane=0;lane<editorControllers.size();++lane){auto& cc=s.controllers[r][lane];auto c=std::lower_bound(cc.begin(),cc.end(),tick-epsilon,[](auto x,double t){return x.tick<t;});if(c!=cc.begin()){--c;push(b,r,offset,0xb0,uint8_t(editorControllers[lane]),uint8_t(c->value));}}
        for(size_t p=0;p<128;++p){auto& notes=s.notes[r][p];auto n=std::lower_bound(notes.begin(),notes.end(),tick-epsilon,[](auto x,double t){return x.start<t;});
            if(n!=notes.begin()){--n;if(n->end>tick+epsilon&&n->velocity>0&&n->velocity<=127)push(b,r,offset,0x90,uint8_t(p),uint8_t(n->velocity));}}
    }
}
void DawTransport::segment(const DawSchedule& s,double from,double to,double tickStep,int offset,int count,DawBatch& b) noexcept{
    if(count<=0||to<=from)return;
    for(size_t r=0;r<roles.size()&&!b.overflow;++r){
        auto& events=s.events[r];auto it=std::lower_bound(events.begin(),events.end(),from-epsilon,[](auto e,double t){return e.tick<t;});
        for(;it!=events.end()&&it->tick<to-epsilon;++it){int sample=std::clamp(int(std::floor((it->tick-from)/tickStep+epsilon)),0,count-1);
            // Do not emit orphan note-offs after a non-chasing seek.
            if(it->status==0x80&&!active[r].notes[it->a])continue;
            if(!push(b,r,offset+sample,it->status,it->a,it->b))break;}
    }
}
void DawTransport::render(const DawSchedule& s,const DawSettings& input,const HostBlock& h,uint64_t revision,DawBatch& b) noexcept{
    b.clear();const auto cfg=sanitizeDaw(input);
    if(cfg.route==DawRoute::Off||!h.valid||!h.playing||h.samples<=0||h.samples>32768||!std::isfinite(h.ppq)||std::abs(h.ppq)>1e8||!std::isfinite(h.bpm)||h.bpm<1.||h.bpm>1000.||!std::isfinite(h.sampleRate)||h.sampleRate<8000.||h.sampleRate>768000.||s.end<=0){release(b,0);running=false;return;}
    const double step=h.bpm/(60.*h.sampleRate),tickStep=step*s.ppq;
    double pos=h.ppq;
    const bool loop=h.looping&&std::isfinite(h.loopStart)&&std::isfinite(h.loopEnd)&&std::abs(h.loopStart)<1e8&&std::abs(h.loopEnd)<1e8&&h.loopEnd-h.loopStart>=step&&pos>=h.loopStart-step*.001&&pos<h.loopEnd;
    auto seek=[&](int offset){release(b,offset);if(cfg.chase)chase(s,(pos-cfg.origin)*s.ppq,offset,b);};
    if(!running||revision!=previousRevision||std::abs(pos-expected)>std::max(1e-9,step*1.1))seek(0);
    else pos=expected;
    int offset=0;int segments=0;
    while(offset<h.samples&&!b.overflow){
        if(++segments>64){b.overflow=true;break;}
        int count=h.samples-offset;
        bool wraps=false;double stop=pos+step*count;
        if(loop&&stop>=h.loopEnd-1e-12){count=std::clamp(int(std::ceil((h.loopEnd-pos)/step-1e-9)),1,count);stop=h.loopEnd;wraps=true;}
        segment(s,(pos-cfg.origin)*s.ppq,(stop-cfg.origin)*s.ppq,tickStep,offset,count,b);
        const double finish=cfg.origin+double(s.end)/s.ppq;
        if(pos<=finish&&stop>finish&&(!wraps||finish<h.loopEnd)){
            int at=offset+std::clamp(int(std::floor((finish-pos)/step+epsilon)),0,count-1);release(b,at);
        }
        offset+=count;
        if(wraps&&!b.overflow){pos=h.loopStart;if(offset<h.samples)seek(offset);else{running=false;previousRevision=revision;expected=pos;return;}}
        else pos=stop;
    }
    if(b.overflow){release(b,std::max(0,h.samples-1));running=false;}else running=true;
    expected=pos;previousRevision=revision;
}
}
