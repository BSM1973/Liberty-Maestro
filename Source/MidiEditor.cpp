#include "MidiEditor.h"
#include <algorithm>
#include <array>
#include <limits>
#include <tuple>
namespace maestro {
namespace {
constexpr size_t maxNotes=100000,maxCC=4096,maxHistory=20,maxHistoryItems=500000;
bool noteOrder(const EditableNote&a,const EditableNote&b){return std::tie(a.note.tick,a.note.pitch)<std::tie(b.note.tick,b.note.pitch);}
size_t cost(const EditableTrack& t){size_t n=t.notes.size();for(auto& x:t.cc)n+=x.size();return n;}
int snap(int t,int grid){return int((std::int64_t(t)+grid/2)/grid*grid);}
uint32_t rand32(uint32_t& s){if(!s)s=1;s^=s<<13;s^=s>>17;s^=s<<5;return s;}
}
void MidiEditorDocument::reset(const Arrangement& a,int end,bool keepLocked){
    endTick=std::max(0,end);for(size_t r=0;r<data.size();++r){if(keepLocked&&data[r].locked)continue;EditableTrack fresh;fresh.notes.reserve(a[r].size());for(auto n:a[r])fresh.notes.push_back({n,-1});data[r]=std::move(fresh);}
    past.clear();future.clear();
}
Arrangement MidiEditorDocument::arrangement()const{Arrangement a;for(size_t r=0;r<data.size();++r){a[r].reserve(data[r].notes.size());for(auto n:data[r].notes)a[r].push_back(n.note);}return a;}
ArticulationOverrides MidiEditorDocument::overrides()const{ArticulationOverrides o;for(size_t r=0;r<data.size();++r){o[r].reserve(data[r].notes.size());for(auto n:data[r].notes)o[r].push_back(n.articulation);}return o;}
bool MidiEditorDocument::usable(size_t r)const noexcept{return r<data.size()&&!data[r].locked&&endTick>0;}
bool MidiEditorDocument::indices(const EditableTrack&t,const NoteIndices& ids){if(ids.empty())return false;for(size_t i=0;i<ids.size();++i)if(ids[i]>=t.notes.size()||(i&&ids[i]<=ids[i-1]))return false;return true;}
bool MidiEditorDocument::validate(size_t r,EditableTrack& t)const{
    if(r>=data.size()||t.notes.size()>maxNotes)return false;
    std::stable_sort(t.notes.begin(),t.notes.end(),noteOrder);
    std::array<int,128> last{};last.fill(-1);auto range=editorRanges[r];
    for(auto x:t.notes){auto n=x.note;if(n.tick<0||n.duration<=0||n.duration>endTick||n.tick>endTick-n.duration||n.pitch<range.low||n.pitch>range.high||n.velocity<1||n.velocity>127||x.articulation<-1||x.articulation>=int(articulationCount)||last[n.pitch]>n.tick)return false;last[n.pitch]=n.tick+n.duration;}
    // A keyswitch is channel-wide: explicit choices must agree for simultaneous notes.
    for(size_t i=0;i<t.notes.size();){size_t j=i+1;while(j<t.notes.size()&&t.notes[j].note.tick==t.notes[i].note.tick)++j;int type=-1;for(size_t k=i;k<j;++k){int a=t.notes[k].articulation;if(a>=0&&type>=0&&a!=type)return false;if(a>=0)type=a;}if(type>=0)for(size_t k=i;k<j;++k)t.notes[k].articulation=type;i=j;}
    for(size_t lane=0;lane<t.cc.size();++lane){if(t.cc[lane].size()>maxCC)return false;int tick=-1;for(auto p:t.cc[lane]){if(p.tick<=tick||p.tick<0||p.tick>=endTick||p.value<0||p.value>127)return false;tick=p.tick;}if(!t.ccEdited[lane]&&!t.cc[lane].empty())return false;}return true;
}
void MidiEditorDocument::prune(){size_t total=0;for(auto& x:past)total+=cost(x.before)+cost(x.after);while(past.size()>1&&(past.size()>maxHistory||total>maxHistoryItems)){total-=cost(past.front().before)+cost(past.front().after);past.pop_front();}}
bool MidiEditorDocument::commit(size_t r,EditableTrack next,bool markDirty){if(r>=data.size()||!validate(r,next))return false;if(markDirty)next.dirty=true;past.push_back({r,data[r],next});data[r]=std::move(next);future.clear();prune();return true;}
bool MidiEditorDocument::insert(size_t r,Note n){if(!usable(r))return false;auto next=data[r];next.notes.push_back({n,-1});return commit(r,std::move(next));}
bool MidiEditorDocument::erase(size_t r,const NoteIndices& ids){if(!usable(r)||!indices(data[r],ids))return false;auto next=data[r];for(auto i=ids.rbegin();i!=ids.rend();++i)next.notes.erase(next.notes.begin()+*i);return commit(r,std::move(next));}
bool MidiEditorDocument::split(size_t r,size_t i,int tick){if(!usable(r)||i>=data[r].notes.size())return false;auto next=data[r];auto n=next.notes[i];if(tick<=n.note.tick||tick>=n.note.tick+n.note.duration)return false;next.notes[i].note.duration=tick-n.note.tick;n.note.duration-=next.notes[i].note.duration;n.note.tick=tick;next.notes.push_back(n);return commit(r,std::move(next));}
bool MidiEditorDocument::move(size_t r,const NoteIndices& ids,int dt,int dp){if(!usable(r)||!indices(data[r],ids))return false;auto next=data[r];auto range=editorRanges[r];int minT=std::numeric_limits<int>::max(),maxT=0,minP=127,maxP=0;for(auto i:ids){auto n=next.notes[i].note;minT=std::min(minT,n.tick);maxT=std::max(maxT,n.tick+n.duration);minP=std::min(minP,n.pitch);maxP=std::max(maxP,n.pitch);}dt=std::clamp(dt,-minT,endTick-maxT);dp=std::clamp(dp,range.low-minP,range.high-maxP);if(!dt&&!dp)return false;for(auto i:ids){next.notes[i].note.tick+=dt;next.notes[i].note.pitch+=dp;}return commit(r,std::move(next));}
bool MidiEditorDocument::resize(size_t r,const NoteIndices& ids,int delta){if(!usable(r)||!indices(data[r],ids)||!delta)return false;auto next=data[r];for(auto i:ids){auto& n=next.notes[i].note;n.duration=int(std::clamp(std::int64_t(n.duration)+delta,std::int64_t(1),std::int64_t(endTick-n.tick)));}return commit(r,std::move(next));}
bool MidiEditorDocument::velocity(size_t r,const NoteIndices& ids,int v){if(!usable(r)||!indices(data[r],ids)||v<1||v>127)return false;auto next=data[r];for(auto i:ids)next.notes[i].note.velocity=v;return commit(r,std::move(next));}
bool MidiEditorDocument::articulation(size_t r,const NoteIndices& ids,int a){if(!usable(r)||!indices(data[r],ids)||a<-1||a>=int(articulationCount))return false;auto next=data[r];std::vector<int> ticks;for(auto i:ids)ticks.push_back(next.notes[i].note.tick);for(auto& n:next.notes)if(std::binary_search(ticks.begin(),ticks.end(),n.note.tick))n.articulation=a;return commit(r,std::move(next));}
bool MidiEditorDocument::quantize(size_t r,const NoteIndices& ids,int grid){if(!usable(r)||!indices(data[r],ids)||grid<=0||grid>endTick)return false;auto next=data[r];for(auto i:ids){auto& n=next.notes[i].note;n.tick=std::clamp(snap(n.tick,grid),0,endTick-n.duration);}return commit(r,std::move(next));}
bool MidiEditorDocument::humanize(size_t r,const NoteIndices& ids,int maxTicks,uint32_t seed){if(!usable(r)||!indices(data[r],ids)||maxTicks<0||maxTicks>10000)return false;auto next=data[r];for(auto i:ids){auto& n=next.notes[i].note;int dt=int(rand32(seed)%uint32_t(maxTicks*2+1))-maxTicks;int dv=int(rand32(seed)%13)-6;n.tick=std::clamp(n.tick+dt,0,endTick-n.duration);n.velocity=std::clamp(n.velocity+dv,1,127);}return commit(r,std::move(next));}
bool MidiEditorDocument::controller(size_t r,size_t lane,int tick,int v,const std::vector<ControllerPoint>& baseline){if(!usable(r)||lane>=4||tick<0||tick>=endTick||v<0||v>127)return false;auto next=data[r];auto& points=next.cc[lane];if(!next.ccEdited[lane])points=baseline;auto it=std::lower_bound(points.begin(),points.end(),tick,[](auto x,int t){return x.tick<t;});if(it!=points.end()&&it->tick==tick)it->value=v;else points.insert(it,{tick,v});next.ccEdited[lane]=true;return commit(r,std::move(next));}
bool MidiEditorDocument::removeController(size_t r,size_t lane,int tick,int tolerance,const std::vector<ControllerPoint>& baseline){if(!usable(r)||lane>=4||tick<0||tick>=endTick||tolerance<0)return false;auto next=data[r];auto& points=next.cc[lane];if(!next.ccEdited[lane])points=baseline;if(points.empty())return false;auto it=std::min_element(points.begin(),points.end(),[&](auto a,auto b){return std::abs(a.tick-tick)<std::abs(b.tick-tick);});if(std::abs(it->tick-tick)>tolerance)return false;points.erase(it);next.ccEdited[lane]=true;return commit(r,std::move(next));}
bool MidiEditorDocument::resetController(size_t r,size_t lane){if(!usable(r)||lane>=4||!data[r].ccEdited[lane])return false;auto next=data[r];next.ccEdited[lane]=false;next.cc[lane].clear();return commit(r,std::move(next));}
bool MidiEditorDocument::lock(size_t r,bool locked){if(r>=data.size()||data[r].locked==locked)return false;auto n=data[r];n.locked=locked;return commit(r,std::move(n),false);}
bool MidiEditorDocument::undo(){if(past.empty())return false;auto x=std::move(past.back());past.pop_back();data[x.role]=x.before;future.push_back(std::move(x));return true;}
bool MidiEditorDocument::redo(){if(future.empty())return false;auto x=std::move(future.back());future.pop_back();data[x.role]=x.after;past.push_back(std::move(x));prune();return true;}
std::vector<uint8_t> MidiEditorDocument::encode()const{
    std::vector<uint8_t> b{'M','E','D',1};auto put=[&](uint32_t n){for(int i=0;i<4;++i)b.push_back(uint8_t(n>>(8*i)));};
    for(size_t r=0;r<data.size();++r){const auto& t=data[r];b.push_back(uint8_t((t.dirty?1:0)|(t.locked?2:0)));if(!t.dirty&&!t.locked)continue;put(uint32_t(t.notes.size()));for(auto x:t.notes){put(uint32_t(x.note.tick));put(uint32_t(x.note.duration));b.push_back(uint8_t(x.note.pitch));b.push_back(uint8_t(x.note.velocity));b.push_back(uint8_t(x.articulation+1));}
        for(size_t i=0;i<4;++i){b.push_back(t.ccEdited[i]?1:0);if(t.ccEdited[i]){put(uint32_t(t.cc[i].size()));for(auto c:t.cc[i]){put(uint32_t(c.tick));b.push_back(uint8_t(c.value));}}}}
    return b;
}
bool MidiEditorDocument::restore(const void* ptr,size_t size){
    if(!ptr||size<4||size>16*1024*1024)return false;
    auto b=static_cast<const uint8_t*>(ptr);size_t pos=0;auto read=[&](uint32_t& out,int n){if(size-pos<size_t(n))return false;out=0;for(int i=0;i<n;++i)out|=uint32_t(b[pos++])<<(8*i);return true;};
    if(b[0]!='M'||b[1]!='E'||b[2]!='D'||b[3]!=1)return false;
    pos=4;auto copy=data;
    for(size_t r=0;r<data.size();++r){uint32_t flags;if(!read(flags,1)||flags>3)return false;if(!flags)continue;EditableTrack t;t.dirty=(flags&1)!=0;t.locked=(flags&2)!=0;uint32_t count;if(!read(count,4)||count>maxNotes)return false;t.notes.reserve(count);
        for(uint32_t i=0;i<count;++i){uint32_t a,d,p,v,k;if(!read(a,4)||!read(d,4)||!read(p,1)||!read(v,1)||!read(k,1)||a>uint32_t(endTick)||d>uint32_t(endTick)||k>articulationCount)return false;t.notes.push_back({{int(a),int(d),int(p),int(v)},int(k)-1});}
        for(size_t lane=0;lane<4;++lane){uint32_t edited;if(!read(edited,1)||edited>1)return false;t.ccEdited[lane]=edited!=0;if(edited){uint32_t n;if(!read(n,4)||n>maxCC)return false;for(uint32_t i=0;i<n;++i){uint32_t tick,v;if(!read(tick,4)||!read(v,1)||tick>=uint32_t(endTick)||v>127)return false;t.cc[lane].push_back({int(tick),int(v)});}}}
        if(!validate(r,t))return false;
        copy[r]=std::move(t);
    }if(pos!=size)return false;data=std::move(copy);past.clear();future.clear();return true;
}
}
