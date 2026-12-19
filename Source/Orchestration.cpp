#include "Orchestration.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <tuple>
namespace maestro {
namespace {
constexpr int maxTicks=100000000;
int pitchRange(int pitch,int lo,int hi) { while(pitch<lo) pitch+=12; while(pitch>hi) pitch-=12; return std::clamp(pitch,lo,hi); }
bool noteOrder(const Note& a,const Note& b) { return std::tie(a.tick,a.pitch)<std::tie(b.tick,b.pitch); }
}
bool valid(const Piece& p) noexcept {
    if(p.ppq<24||p.ppq>32767||p.notes.empty()||p.notes.size()>50000||p.meters.empty()||p.meters.front().tick!=0) return false;
    int previous=-1;
    for(const auto& m:p.meters) {
        if(m.tick<=previous||m.tick>maxTicks||m.numerator<1||m.numerator>32||m.denominator<1||m.denominator>32||(m.denominator&(m.denominator-1)))return false;
        previous=m.tick;
    }
    for(const auto& n:p.notes) if(n.tick<0||n.duration<=0||n.tick>maxTicks-n.duration||n.pitch<0||n.pitch>127||n.velocity<1||n.velocity>127) return false;
    return true;
}
int endTick(const Piece& p) noexcept {
    int end=0;
    for(const auto& n:p.notes) if(n.tick>=0&&n.duration>0&&n.tick<=maxTicks-n.duration) end=std::max(end,n.tick+n.duration);
    return end;
}
std::vector<int> barGrid(const Piece& p) {
    if(!valid(p))return {};
    std::vector<int> grid{0}; auto end=endTick(p); size_t mi=0;
    while(grid.back()<end){
        int t=grid.back();
        while(mi+1<p.meters.size()&&p.meters[mi+1].tick<=t)++mi;
        const auto m=p.meters[mi]; int next=t+std::max(1,p.ppq*4*m.numerator/m.denominator);
        if(mi+1<p.meters.size())next=std::min(next,p.meters[mi+1].tick);
        if(grid.size()>=10000)return {};
        grid.push_back(next);
    }
    return grid;
}
Arrangement generate(const Piece& p, Settings st) {
    Arrangement out{}; auto grid=barGrid(p); if(grid.size()<2)return out;
    st.intensity=std::clamp(st.intensity,0,100); st.density=std::clamp(st.density,0,100);st.variation=std::clamp(st.variation,0,100);
    const int end=endTick(p), ppq=p.ppq;
    if(end/ppq>40000)return out;
    auto source=p.notes;std::stable_sort(source.begin(),source.end(),noteOrder);
    size_t cursor=0;std::vector<Note> active;
    auto add=[&](size_t role,int t,int pitch,int dur,int vel){
        dur=std::min(dur,end-t);
        if(dur>0&&out[role].size()<100000)out[role].push_back({t,dur,std::clamp(pitch,0,127),std::clamp(vel,1,127)});
    };
    for(size_t bar=0;bar+1<grid.size();++bar){
        const int t=grid[bar],e=std::min(grid[bar+1],end),length=e-t;
        active.erase(std::remove_if(active.begin(),active.end(),[&](auto n){return n.tick+n.duration<=t;}),active.end());
        while(cursor<source.size()&&source[cursor].tick<e){auto n=source[cursor++];if(n.tick+n.duration>t)active.push_back(n);}
        if(active.empty())continue;
        int low=127;std::array<int,12> harmony{};harmony.fill(-1);
        for(auto n:active){low=std::min(low,n.pitch);auto& pc=harmony[n.pitch%12];pc=pc<0?n.pitch:std::min(pc,n.pitch);}
        std::vector<int> chord;for(int n:harmony)if(n>=0)chord.push_back(n);std::sort(chord.begin(),chord.end());
        const bool chamber=st.style==Style::Chamber,epic=st.style==Style::Epic,hybrid=st.style==Style::Hybrid;
        int vel=45+st.intensity*40/100+(epic?10:chamber?-10:0);
        const int voices=std::min(int(chord.size()),1+st.density*4/100+(epic?1:0));
        for(int i=0;i<voices;++i)add(0,t,pitchRange(chord[i],55,78),length*96/100,vel);
        add(4,t,pitchRange(low,28,47),length*92/100,vel+4);
        // Keep only the highest onset as the melodic guide, without modifying source notes.
        std::vector<Note> melody;
        for(auto n:active)if(n.tick>=t&&n.pitch>=low+7)melody.push_back(n);
        std::sort(melody.begin(),melody.end(),[](auto a,auto b){return a.tick!=b.tick?a.tick<b.tick:a.pitch>b.pitch;});
        int last=-1;for(auto n:melody)if(n.tick!=last){last=n.tick;add(2,n.tick,pitchRange(n.pitch,60,88),int(std::int64_t(n.duration)*92/100),vel+7);}
        if(!chamber&&(epic||bar%2==0||st.density>65))
            for(int i=0;i<std::min(3,voices);++i)add(1,t,pitchRange(chord[i],48,70),length*(epic?78:42)/100,vel+7);
        if(!chamber&&st.density>28&&(epic||bar%2==1))
            for(int i=0;i<std::min(3,voices);++i)add(3,t,pitchRange(chord[i],55,78),length*97/100,vel-12);
        if(!chamber&&st.intensity>15){int step=std::max(1,ppq/(epic||st.variation>55?2:1));for(int x=0,j=0;x<length;x+=step,++j)if(j%2==0||st.density>65)add(5,t+x,j%4==0?36:epic?47:42,std::max(1,std::min(step*35/100,length-x)),vel+(j==0?12:-9));}
        if(hybrid||(st.style==Style::Cinematic&&st.variation>28)||(epic&&st.density>70)){
            int step=std::max(1,ppq/(hybrid||st.variation>55?4:2));for(int x=0,j=0;x<length;x+=step,++j)add(6,t+x,pitchRange(chord[j%voices],48,72),std::max(1,std::min(step*65/100,length-x)),vel-15);
        }
    }
    for(auto& track:out){
        std::stable_sort(track.begin(),track.end(),noteOrder);std::vector<Note> unique;std::array<int,128> last{};last.fill(-1);
        for(auto n:track){int index=last[n.pitch];if(index>=0){auto& old=unique[index];if(old.tick==n.tick){old.duration=std::max(old.duration,n.duration);old.velocity=std::max(old.velocity,n.velocity);continue;}old.duration=std::min(old.duration,n.tick-old.tick);}
            last[n.pitch]=int(unique.size());unique.push_back(n);}
        track=std::move(unique);
    }
    return out;
}
Piece demo(){
    Piece p; constexpr int chords[8][4]={{48,55,60,63},{44,51,56,60},{51,58,63,67},{46,53,58,62},{48,55,60,63},{44,51,56,60},{43,50,55,59},{48,55,60,63}};
    constexpr int melody[8][4]={{72,75,79,77},{75,72,68,70},{67,70,75,77},{74,72,70,67},{72,75,79,84},{80,79,75,72},{71,74,79,77},{75,72,67,72}};
    for(int i=0;i<8;++i){for(int n:chords[i])p.notes.push_back({i*1920,1850,n,72});for(int j=0;j<4;++j)p.notes.push_back({i*1920+j*480,430,melody[i][j],88});}return p;
}
} // namespace maestro
