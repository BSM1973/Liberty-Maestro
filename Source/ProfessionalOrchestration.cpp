#include "ProfessionalOrchestration.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <tuple>
namespace maestro {
namespace {
struct Span{int start,end;};
constexpr size_t noteLimit=100000;
int fold(int p,PitchRange r,int target){
    int best=r.low,dist=1000;
    for(int q=r.low;q<=r.high;++q)if(q%12==p%12){int d=std::abs(q-target);if(d<dist){dist=d;best=q;}}
    return best;
}
std::vector<int> chordTones(const ChordSpan& c){
    if(c.root<0)return {};
    std::vector<int> intervals;
    switch(c.quality){
        case ChordQuality::Major: intervals={0,4,7};break;
        case ChordQuality::Minor: intervals={0,3,7};break;
        case ChordQuality::Diminished: intervals={0,3,6};break;
        case ChordQuality::Augmented: intervals={0,4,8};break;
        case ChordQuality::Sus2: intervals={0,2,7};break;
        case ChordQuality::Sus4: intervals={0,5,7};break;
        case ChordQuality::Dominant7: intervals={0,4,10,7};break;
        case ChordQuality::Major7: intervals={0,4,11,7};break;
        case ChordQuality::Minor7: intervals={0,3,10,7};break;
        case ChordQuality::HalfDiminished7: intervals={0,3,6,10};break;
        case ChordQuality::Diminished7: intervals={0,3,6,9};break;
        default:break;
    }
    for(auto& n:intervals)n=(n+c.root)%12;
    return intervals;
}
// Enumerate ascending, distinct pitch classes within the role's register. Score voice movement,
// spacing, and register centering. Each selected chord tone must occur exactly once.
std::vector<int> voice(const std::vector<int>& tones,int requested,PitchRange range,
                       const std::vector<int>& previous,int centre){
    const int count=std::min(requested,int(tones.size()));
    if(count<=0)return {};
    std::vector<int> candidates;for(int n=range.low;n<=range.high;++n)
        if(std::find(tones.begin(),tones.begin()+count,n%12)!=tones.begin()+count)candidates.push_back(n);
    std::vector<int> chosen,best;double bestCost=std::numeric_limits<double>::max();
    auto search=[&](auto&& self,size_t begin,unsigned mask,double cost)->void{
        int lane=int(chosen.size());if(lane==count){if(cost<bestCost){bestCost=cost;best=chosen;}return;}
        for(size_t i=begin;i<candidates.size();++i){int n=candidates[i];auto it=std::find(tones.begin(),tones.begin()+count,n%12);unsigned bit=1U<<unsigned(it-tones.begin());if(mask&bit)continue;
            int target=centre+(2*lane-count+1)*3;double c=cost+.24*std::abs(n-target);
            if(!previous.empty()){size_t p=std::min(previous.size()-1,size_t(lane)*previous.size()/size_t(count));int jump=std::abs(n-previous[p]);c+=jump+std::max(0,jump-7)*.8;}
            if(!chosen.empty()){int space=n-chosen.back();if(space<3)c+=5*(3-space);if(space>12)c+=.8*(space-12);}
            if(c>=bestCost)continue;
            chosen.push_back(n);self(self,i+1,mask|bit,c);chosen.pop_back();
        }
    };
    search(search,0,0,0.);
    return best;
}
void normalize(std::vector<Note>& track){
    std::stable_sort(track.begin(),track.end(),[](auto a,auto b){return std::tie(a.tick,a.pitch)<std::tie(b.tick,b.pitch);});
    std::array<int,128> last{};last.fill(-1);std::vector<Note> out;out.reserve(track.size());
    for(auto n:track){int index=last[n.pitch];if(index>=0){auto& old=out[size_t(index)];if(old.tick==n.tick){old.duration=std::max(old.duration,n.duration);old.velocity=std::max(old.velocity,n.velocity);continue;}old.duration=std::min(old.duration,n.tick-old.tick);}
        last[n.pitch]=int(out.size());out.push_back(n);}
    track=std::move(out);
}
int scaled(int duration,int percent){return std::max(1,int(std::int64_t(duration)*percent/100));}
}
Arrangement generateProfessional(const Piece& p,const Analysis& analysis,Settings s){
    Arrangement out{};if(!valid(p)||!analysis.usable||analysis.end!=endTick(p)||analysis.chords.empty())return out;
    auto bars=barGrid(p);if(bars.size()<2)return out;
    const int end=endTick(p),ppq=p.ppq;
    s.intensity=std::clamp(s.intensity,0,100);s.density=std::clamp(s.density,0,100);s.variation=std::clamp(s.variation,0,100);
    const bool chamber=s.style==Style::Chamber,epic=s.style==Style::Epic,hybrid=s.style==Style::Hybrid;
    auto source=p.notes;std::stable_sort(source.begin(),source.end(),[](auto a,auto b){return std::tie(a.tick,a.pitch)<std::tie(b.tick,b.pitch);});
    // Intersect harmonic and bar boundaries with the union of actual source note activity.
    std::vector<Span> active;std::vector<int> sourceBoundaries;sourceBoundaries.reserve(source.size()*2);
    for(auto n:source){sourceBoundaries.push_back(n.tick);sourceBoundaries.push_back(n.tick+n.duration);if(active.empty()||n.tick>active.back().end)active.push_back({n.tick,n.tick+n.duration});else active.back().end=std::max(active.back().end,n.tick+n.duration);}
    std::sort(sourceBoundaries.begin(),sourceBoundaries.end());sourceBoundaries.erase(std::unique(sourceBoundaries.begin(),sourceBoundaries.end()),sourceBoundaries.end());
    auto add=[&](size_t role,int t,int pitch,int dur,int vel){
        auto r=professionalRanges[role];dur=std::min(dur,end-t);
        if(t>=0&&dur>0&&pitch>=r.low&&pitch<=r.high&&out[role].size()<noteLimit)out[role].push_back({t,dur,pitch,std::clamp(vel,1,127)});
    };
    std::array<std::vector<int>,7> previous;
    size_t ci=0,bi=0,si=0,pi=0,next=0;std::vector<Note> sounding;
    int previousBass=40,lastStop=-ppq;
    for(const auto& region:active){
        if(region.start-lastStop>=ppq){for(auto& v:previous)v.clear();previousBass=40;}
        for(int t=region.start;t<region.end;){
            while(ci+1<analysis.chords.size()&&analysis.chords[ci].end<=t)++ci;
            while(bi+1<bars.size()&&bars[bi+1]<=t)++bi;
            while(si+1<analysis.sections.size()&&analysis.sections[si].end<=t)++si;
            while(pi+1<analysis.phrases.size()&&analysis.phrases[pi].end<=t)++pi;
            const auto& chord=analysis.chords[ci];int stop=std::min(region.end,std::min(bars[std::min(bi+1,bars.size()-1)],chord.end));
            if(chord.root<0){auto change=std::upper_bound(sourceBoundaries.begin(),sourceBoundaries.end(),t);if(change!=sourceBoundaries.end())stop=std::min(stop,*change);}
            if(stop<=t){stop=std::min(region.end,t+std::max(1,ppq));}
            const int length=stop-t;
            sounding.erase(std::remove_if(sounding.begin(),sounding.end(),[&](auto n){return n.tick+n.duration<=t;}),sounding.end());
            while(next<source.size()&&source[next].tick<stop){auto n=source[next++];if(n.tick+n.duration>t)sounding.push_back(n);}
            if(sounding.empty()){t=stop;continue;}
            int low=127;std::array<double,12> weights{};double velTotal=0,weightTotal=0;
            for(auto n:sounding){auto overlap=std::max(0,std::min(stop,n.tick+n.duration)-std::max(t,n.tick));if(overlap>0){low=std::min(low,n.pitch);weights[n.pitch%12]+=overlap;velTotal+=double(n.velocity)*overlap;weightTotal+=overlap;}}
            if(weightTotal==0){t=stop;continue;}
            auto tones=chordTones(chord);
            if(tones.empty()){
                // No harmonic guess: only pitch classes actually present in the source segment.
                for(int pc=0;pc<12;++pc)if(weights[pc]>0)tones.push_back(pc);
                std::stable_sort(tones.begin(),tones.end(),[&](int a,int b){return weights[a]>weights[b];});
                if(tones.size()>4)tones.resize(4);
            }
            if(tones.empty()){t=stop;continue;}
            const int bassClass=chord.bass>=0?chord.bass:low%12;
            const float tension=chord.root>=0?chord.tension:0.f;
            const float sectionDensity=analysis.sections.empty()?0.f:analysis.sections[si].density;
            float phraseArc=0.f;
            if(!analysis.phrases.empty()){auto phrase=analysis.phrases[pi];if(t>=phrase.start&&t<phrase.end&&phrase.end>phrase.start){float x=float(t-phrase.start)/float(phrase.end-phrase.start);phraseArc=4.f*x*(1.f-x);}}
            int vel=std::clamp(int(35+s.intensity*.35+(velTotal/weightTotal)*.22+tension*15+phraseArc*8+(epic?9:chamber?-7:0)),1,120);
            const int voices=std::clamp(1+s.density/28+(epic?1:0),1,4);
            auto sustain=[&](size_t role,int voiceCount,int centre,int percentage,int offset){
                auto v=voice(tones,voiceCount,professionalRanges[role],previous[role],centre);
                for(int pitch:v)add(role,t,pitch,scaled(length,percentage),vel+offset);
                previous[role]=std::move(v);
            };
            sustain(0,voices,69,96,0);
            int bass=fold(bassClass,professionalRanges[4],previousBass);
            add(4,t,bass,scaled(length,chamber?92:96),vel+3);previousBass=bass;
            // Orchestral doubling is sparse in chamber/cinematic styles and purposeful in epic.
            if(!chamber&&(epic||tension>.5f||(bi%2==0&&s.density>=45)))
                sustain(1,std::min(3,voices),57,epic?82:55,epic?8:1);
            if(!chamber&&s.density>=35&&(epic||sectionDensity>.65f||tension>.4f))
                sustain(3,std::min(2,voices),62,98,-12);
            if(!chamber&&s.intensity>=25){
                int step=std::max(1,ppq/(epic||s.variation>70?2:1));
                const int barStart=bars[bi];
                int first=barStart+((t-barStart+step-1)/step)*step;
                for(int tick=first;tick<stop;tick+=step){int beat=(tick-barStart)/step; if(beat%2==0||epic||s.density>=75)add(5,tick,beat%4==0?36:epic?47:42,std::min(scaled(step,35),stop-tick),vel+(beat%4==0?10:-12));}
            }
            if(hybrid||(!chamber&&s.variation>=50)){
                const int step=std::max(1,ppq/(hybrid||s.variation>=80?4:2));int first=bars[bi]+((t-bars[bi]+step-1)/step)*step;
                for(int tick=first;tick<stop;tick+=step){size_t index=size_t((tick-bars[bi])/step)%tones.size();int pitch=fold(tones[index],professionalRanges[6],60+(index%2)*7);add(6,tick,pitch,std::min(scaled(step,68),stop-tick),vel-14);}
            }
            t=stop;
        }
        lastStop=region.end;
    }
    // Preserve onset and near-original duration of the detected upper voice.
    int lastMelody=76;
    for(auto n:analysis.melody){int pitch=fold(n.pitch,professionalRanges[2],std::clamp(n.pitch,professionalRanges[2].low,professionalRanges[2].high));if(std::abs(pitch-lastMelody)>19)pitch=fold(n.pitch,professionalRanges[2],lastMelody);add(2,n.tick,pitch,scaled(n.duration,95),std::clamp(n.velocity+s.intensity/5-8,1,127));lastMelody=pitch;}
    if(!chamber&&s.density>=50){
        // A separate choir counter-line is used only when there is no sustained choir at that time,
        // keeping a distinct register and preventing overlap with chord pads of the same role.
        auto& choir=out[3];std::stable_sort(choir.begin(),choir.end(),[](auto a,auto b){return a.tick<b.tick;});
        const auto pads=choir;size_t pad=0;
        for(auto n:analysis.counterMelody){while(pad<pads.size()&&pads[pad].tick+pads[pad].duration<=n.tick)++pad;
            if(pad<pads.size()&&pads[pad].tick<n.tick+n.duration)continue;
            int pitch=fold(n.pitch,professionalRanges[3],58);add(3,n.tick,pitch,scaled(n.duration,88),n.velocity-15);}
    }
    for(auto& track:out)normalize(track);
    return out;
}
}
