#include "MidiAnalysis.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>
#include <set>
#include <tuple>
namespace maestro {
namespace {
using Chroma=std::array<double,12>;
struct Event {int tick,pitch,delta;};
struct Frame {int start,end;Chroma chroma{},bass{};double sounding=0;};
struct Template {ChordQuality quality;std::array<int,4> intervals;int count;float tension;};
constexpr Template templates[]{
    {ChordQuality::Major,{0,4,7,0},3,.09f}, {ChordQuality::Minor,{0,3,7,0},3,.17f},
    {ChordQuality::Diminished,{0,3,6,0},3,.68f}, {ChordQuality::Augmented,{0,4,8,0},3,.58f},
    {ChordQuality::Sus2,{0,2,7,0},3,.34f}, {ChordQuality::Sus4,{0,5,7,0},3,.38f},
    {ChordQuality::Dominant7,{0,4,7,10},4,.72f}, {ChordQuality::Major7,{0,4,7,11},4,.32f},
    {ChordQuality::Minor7,{0,3,7,10},4,.27f}, {ChordQuality::HalfDiminished7,{0,3,6,10},4,.78f},
    {ChordQuality::Diminished7,{0,3,6,9},4,.90f}
};
constexpr std::array<double,12> major{{6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88}};
constexpr std::array<double,12> minor{{6.33,2.68,3.52,5.38,2.6,3.53,2.54,4.75,3.98,2.69,3.34,3.17}};
double sum(const Chroma& c){return std::accumulate(c.begin(),c.end(),0.0);}
int distinct(const Chroma& c,double threshold){return int(std::count_if(c.begin(),c.end(),[&](double v){return v>threshold;}));}
KeyEstimate estimate(const Chroma& c){
    const auto total=sum(c);if(total<=0||distinct(c,total*.025)<3)return {};
    const double mean=total/12.;double norm=0;for(auto v:c)norm+=(v-mean)*(v-mean);
    if(norm<1e-12)return {};
    double best=-2,second=-2;KeyEstimate out;
    for(int mode=0;mode<2;++mode){const auto& profile=mode?minor:major;double avg=sum(profile)/12.,pn=0;for(auto v:profile)pn+=(v-avg)*(v-avg);
        for(int root=0;root<12;++root){double dot=0;for(int i=0;i<12;++i)dot+=(c[(root+i)%12]-mean)*(profile[i]-avg);
            double score=dot/std::sqrt(norm*pn);
            if(score>best){second=best;best=score;out.root=root;out.mode=mode?Mode::Minor:Mode::Major;}else second=std::max(second,score);
        }
    }
    out.confidence=float(std::clamp(.65*std::max(0.,best)+.35*std::clamp((best-second)*4.,0.,1.),0.,1.));
    if(best<.4||best-second<.025)return {};
    return out;
}
ChordSpan recognize(const Frame& f){
    ChordSpan out;out.start=f.start;out.end=f.end;
    const auto total=sum(f.chroma);if(total<=0||distinct(f.chroma,total*.055)<3)return out;
    int bass=int(std::max_element(f.bass.begin(),f.bass.end())-f.bass.begin());double best=-1,second=-1;const Template* winner=nullptr;
    for(int root=0;root<12;++root)for(const auto& t:templates){
        double covered=0,recall=0;
        for(int i=0;i<t.count;++i){auto amount=f.chroma[(root+t.intervals[i])%12];covered+=amount;recall+=std::min(1.,amount/(total*.10));}
        double score=.67*covered/total+.33*recall/t.count;
        if(root==bass)score+=.045;
        score-=.01*(t.count-3);
        if(score>best){second=best;best=score;winner=&t;out.root=root;}else second=std::max(second,score);
    }
    if(!winner||best<.78){out.root=-1;return out;}
    out.quality=winner->quality;out.bass=bass;out.confidence=float(std::clamp(.8*best+.2*std::clamp((best-second)*5.,0.,1.),0.,1.));
    for(int i=0;i<winner->count;++i)if((out.root+winner->intervals[i])%12==bass)out.inversion=i;
    out.tension=std::clamp(winner->tension+float(std::max(0.,1.-best))*.45f,0.f,1.f);
    return out;
}
bool sameChord(const ChordSpan& a,const ChordSpan& b){return a.root==b.root&&a.quality==b.quality&&a.bass==b.bass;}
bool sameKey(const KeyEstimate&a,const KeyEstimate&b){return a.root==b.root&&a.mode==b.mode;}
std::vector<Frame> framesFor(const Piece& p,const std::vector<int>& grid){
    std::vector<Event> events;events.reserve(p.notes.size()*2);
    for(auto n:p.notes){events.push_back({n.tick,n.pitch,1});events.push_back({n.tick+n.duration,n.pitch,-1});}
    std::sort(events.begin(),events.end(),[](auto a,auto b){return std::tie(a.tick,a.delta,a.pitch)<std::tie(b.tick,b.delta,b.pitch);});
    std::array<int,128> count{};std::array<int,12> pcs{};std::set<int> active;size_t cursor=0,meter=0;const int end=endTick(p);std::vector<Frame> frames;
    auto apply=[&](Event e){auto& c=count[e.pitch];if(e.delta>0){if(c++==0){++pcs[e.pitch%12];active.insert(e.pitch);}}else if(c>0&&--c==0){--pcs[e.pitch%12];active.erase(e.pitch);}};
    for(size_t bar=0;bar+1<grid.size();++bar){
        const int start=grid[bar],stop=std::min(grid[bar+1],end);
        while(meter+1<p.meters.size()&&p.meters[meter+1].tick<=start)++meter;
        const int beat=std::max(p.ppq/2,p.ppq*4/p.meters[meter].denominator);
        for(int t=start;t<stop;){int e=std::min(stop,t+std::max(1,beat));Frame f{};f.start=t;f.end=e;int now=t;
            while(cursor<events.size()&&events[cursor].tick<=now)apply(events[cursor++]);
            while(now<e){int next=cursor<events.size()?std::min(e,events[cursor].tick):e;int d=next-now;
                if(d>0&&!active.empty()){for(int i=0;i<12;++i)f.chroma[i]+=double(d)*(pcs[i]>0);f.bass[*active.begin()%12]+=d;f.sounding+=d;}
                now=next;while(cursor<events.size()&&events[cursor].tick<=now)apply(events[cursor++]);
            }
            frames.push_back(f);t=e;
        }
    }
    return frames;
}
void extractVoices(const Piece& p,Analysis& a){
    auto notes=p.notes;std::stable_sort(notes.begin(),notes.end(),[](auto x,auto y){return x.tick!=y.tick?x.tick<y.tick:x.pitch>y.pitch;});
    // Register-based candidate voices, not a reconstruction of original instrument tracks.
    const int tolerance=std::max(1,p.ppq/32);
    for(size_t i=0;i<notes.size();){size_t j=i+1;while(j<notes.size()&&notes[j].tick-notes[i].tick<=tolerance)++j;
        auto high=std::max_element(notes.begin()+i,notes.begin()+j,[](auto x,auto y){return x.pitch<y.pitch;});
        a.melody.push_back(*high);const Note* second=nullptr;
        for(size_t k=i;k<j;++k){const auto& n=notes[k];if(n.pitch<=high->pitch-3&&n.pitch>=high->pitch-19&&(!second||n.pitch>second->pitch))second=&n;}
        if(second)a.counterMelody.push_back(*second);
        i=j;
    }
    for(auto n:a.melody){if(a.phrases.empty()||n.tick-a.phrases.back().end>=p.ppq){a.phrases.push_back({n.tick,n.tick+n.duration,1});}
        else {auto& f=a.phrases.back();f.end=std::max(f.end,n.tick+n.duration);++f.noteCount;}}
}
}
Analysis analyzeMidi(const Piece& p){
    Analysis a;if(!valid(p)||endTick(p)/p.ppq>40000)return a;
    auto grid=barGrid(p);if(grid.size()<2)return a;
    a.usable=true;a.end=endTick(p);auto frames=framesFor(p,grid);
    Chroma global{};for(const auto& f:frames)for(int k=0;k<12;++k)global[k]+=f.chroma[k];a.globalKey=estimate(global);
    for(const auto& f:frames){auto ch=recognize(f);
        if(!a.chords.empty()&&sameChord(a.chords.back(),ch)){auto& old=a.chords.back();const float x=float(old.end-old.start),y=float(ch.end-ch.start);old.confidence=(old.confidence*x+ch.confidence*y)/(x+y);old.tension=(old.tension*x+ch.tension*y)/(x+y);old.end=ch.end;}
        else a.chords.push_back(ch);
    }
    // Local non-overlapping two-bar windows, merging equal estimates. Uncertain windows are retained as unknown.
    size_t fi=0;for(size_t b=0;b+1<grid.size();b+=2){int start=grid[b],end=std::min(a.end,grid[std::min(b+2,grid.size()-1)]);Chroma c{};
        while(fi<frames.size()&&frames[fi].start<end){for(int k=0;k<12;++k)c[k]+=frames[fi].chroma[k];++fi;}
        auto key=estimate(c);if(!a.keys.empty()&&sameKey(a.keys.back().key,key)){auto& prev=a.keys.back();prev.end=end;prev.key.confidence=std::min(prev.key.confidence,key.confidence);}else a.keys.push_back({start,end,key});
    }
    extractVoices(p,a);
    // Four-bar sections are compared by normalized pitch-class distribution and sounding density.
    struct Fingerprint{Chroma c{};float density=0;};
    std::vector<Fingerprint> fingerprints;size_t frameIdx=0,chordIdx=0;
    for(size_t b=0;b+1<grid.size();b+=4){int start=grid[b],end=std::min(a.end,grid[std::min(b+4,grid.size()-1)]);if(end<=start)continue;
        Fingerprint fp;double sounding=0,tension=0;while(frameIdx<frames.size()&&frames[frameIdx].start<end){const auto& f=frames[frameIdx++];for(int k=0;k<12;++k)fp.c[k]+=f.chroma[k];sounding+=f.sounding;}
        fp.density=float(sounding/(end-start));const double total=sum(fp.c);if(total>0)for(auto& x:fp.c)x/=total;
        while(chordIdx<a.chords.size()&&a.chords[chordIdx].end<=start)++chordIdx;
        for(size_t k=chordIdx;k<a.chords.size()&&a.chords[k].start<end;++k){const auto& ch=a.chords[k];tension+=ch.tension*std::max(0,std::min(end,ch.end)-std::max(start,ch.start));}
        int label=-1;for(size_t k=0;k<fingerprints.size();++k){double distance=0;for(int pc=0;pc<12;++pc)distance+=std::abs(fp.c[pc]-fingerprints[k].c[pc]);if(distance<.36&&std::abs(fp.density-fingerprints[k].density)<.2f){label=int(k);break;}}
        if(label<0){label=int(fingerprints.size());fingerprints.push_back(fp);}a.sections.push_back({start,end,label,fp.density,float(tension/(end-start))});
    }
    return a;
}
const char* pitchName(int root) noexcept {static constexpr const char* names[]{"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};return root>=0&&root<12?names[root]:"—";}
const char* chordSuffix(ChordQuality q) noexcept {switch(q){case ChordQuality::Major:return "";case ChordQuality::Minor:return "m";case ChordQuality::Diminished:return "dim";case ChordQuality::Augmented:return "aug";case ChordQuality::Sus2:return "sus2";case ChordQuality::Sus4:return "sus4";case ChordQuality::Dominant7:return "7";case ChordQuality::Major7:return "maj7";case ChordQuality::Minor7:return "m7";case ChordQuality::HalfDiminished7:return "m7b5";case ChordQuality::Diminished7:return "dim7";default:return "";}}
}
