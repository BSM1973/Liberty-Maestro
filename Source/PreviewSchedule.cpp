#include "PreviewSchedule.h"
#include <algorithm>
#include <cmath>
#include <tuple>
namespace maestro {
TickTracks makeTickTracks(const Piece& p,const ArticulatedArrangement& arranged,const EditableTracks& edits){
    TickTracks result;if(!valid(p))return result;const int end=endTick(p);
    for(size_t r=0;r<roles.size();++r){auto& ticks=result[r];const auto& track=arranged[r];
        auto add=[&](int t,int order,int status,int a,int b){if(t>=0&&t<=end&&a>=0&&a<=127&&b>=0&&b<=127)ticks.push_back({t,order,uint8_t(status),uint8_t(a),uint8_t(b)});};
        for(auto n:track.notes){add(n.note.tick,3,0x90,n.note.pitch,n.note.velocity);add(n.note.tick+n.note.duration,0,0x80,n.note.pitch,0);}
        for(auto k:track.switches){add(k.tick,1,0x90,k.pitch,80);add(k.tick+k.duration,0,0x80,k.pitch,0);}
        for(auto c:track.expression)add(c.tick,2,0xb0,11,c.value);
        for(auto c:(edits[r].ccEdited[0]||!edits[r].cc[0].empty()?edits[r].cc[0]:track.modulation))add(c.tick,2,0xb0,1,c.value);
        for(size_t lane:{size_t(1),size_t(3)})for(auto c:edits[r].cc[lane])add(c.tick,2,0xb0,editorControllers[lane],c.value);
        std::stable_sort(ticks.begin(),ticks.end(),[](auto a,auto b){return std::tie(a.tick,a.order)<std::tie(b.tick,b.order);});
    }return result;
}
PreviewSchedule makePreviewSchedule(const Piece& p,const ArticulatedArrangement& arranged,const EditableTracks& edits,std::vector<TempoPoint> tempo,double sr){
    PreviewSchedule result;if(!valid(p)||!std::isfinite(sr)||sr<8000||sr>768000)return result;
    tempo.erase(std::remove_if(tempo.begin(),tempo.end(),[](auto t){return t.tick<0||t.microsPerQuarter<1||t.microsPerQuarter>0xffffff;}),tempo.end());
    std::stable_sort(tempo.begin(),tempo.end(),[](auto a,auto b){return a.tick<b.tick;});
    if(tempo.empty()||tempo.front().tick>0)tempo.insert(tempo.begin(),{0,500000});
    int end=endTick(p);auto convert=[&](int tick,size_t& pos,double& seconds,int& previous){while(pos+1<tempo.size()&&tempo[pos+1].tick<=tick){int t=tempo[pos+1].tick;seconds+=double(t-previous)*tempo[pos].microsPerQuarter/(double(p.ppq)*1e6);previous=t;++pos;}return int64_t(std::llround((seconds+double(tick-previous)*tempo[pos].microsPerQuarter/(double(p.ppq)*1e6))*sr));};
    size_t i=0;double seconds=0;int last=0;result.endSample=std::max<int64_t>(1,convert(end,i,seconds,last)+1);
    auto tracks=makeTickTracks(p,arranged,edits);
    for(size_t r=0;r<roles.size();++r){
        size_t pos=0;double sec=0;int prev=0;auto& out=result.tracks[r];out.reserve(tracks[r].size());
        for(auto e:tracks[r]){auto sample=convert(e.tick,pos,sec,prev);out.push_back({sample,e.status,e.a,e.b});}
    }return result;
}
}
