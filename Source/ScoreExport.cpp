#include "ScoreExport.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <locale>
#include <tuple>
namespace maestro {
namespace {
bool roleValid(int r){return r>=-1&&r<int(roles.size());}
bool chosen(int role,size_t r){return role==-1||role==int(r);}
void add(std::vector<TickEvent>& out,int tick,int order,int status,int a,int b){
    if(tick>=0&&a>=0&&a<=127&&b>=0&&b<=127)out.push_back({tick,order,uint8_t(status),uint8_t(a),uint8_t(b)});
}
template<class T>std::vector<T> metadataSlice(std::vector<T> all,int from,int to,T fallback){
    std::stable_sort(all.begin(),all.end(),[](auto a,auto b){return a.tick<b.tick;});
    std::vector<T> result;fallback.tick=0;result.push_back(fallback);
    for(auto x:all){if(x.tick>=to)break;if(x.tick<=from){x.tick=0;result.front()=x;}else{x.tick-=from;if(result.back().tick==x.tick)result.back()=x;else result.push_back(x);}}return result;
}
using Bytes=std::vector<uint8_t>;
void be(Bytes& b,uint32_t n,int count){for(int i=count-1;i>=0;--i)b.push_back(uint8_t(n>>(i*8)));}
void vlq(Bytes& b,uint32_t n){uint8_t bytes[4];int i=0;bytes[i++]=uint8_t(n&127);while((n>>=7)&&i<4)bytes[i++]=uint8_t((n&127)|128);while(i)b.push_back(bytes[--i]);}
void text(Bytes& b,const std::string& s){b.insert(b.end(),s.begin(),s.end());}
void chunk(Bytes& out,const Bytes& data){text(out,"MTrk");be(out,uint32_t(data.size()),4);out.insert(out.end(),data.begin(),data.end());}
void meta(Bytes& b,uint32_t delta,uint8_t kind,const Bytes& payload){vlq(b,delta);b.push_back(0xff);b.push_back(kind);vlq(b,uint32_t(payload.size()));b.insert(b.end(),payload.begin(),payload.end());}
std::string escaped(const std::string& s){std::string out;for(unsigned char c:s){switch(c){case '&':out+="&amp;";break;case '<':out+="&lt;";break;case '>':out+="&gt;";break;case '"':out+="&quot;";break;case '\'':out+="&apos;";break;default:if(c>=32||c==9||c==10||c==13)out+=char(c);}}return out;}
struct Group {int start,end;std::vector<int> pitches;};
using Voice=std::vector<Group>;
std::vector<Voice> makeVoices(const std::vector<Note>& notes,int start,int end){
    std::vector<Note> clipped;for(auto n:notes)if(n.pitch>=0&&n.pitch<=127&&n.duration>0&&n.tick<end&&int64_t(n.tick)+n.duration>start){
        int from=std::max(n.tick,start),to=int(std::min<int64_t>(int64_t(n.tick)+n.duration,end));n.tick=from;n.duration=to-from;clipped.push_back(n);}
    std::sort(clipped.begin(),clipped.end(),[](auto a,auto b){return std::tie(a.tick,a.duration,a.pitch)<std::tie(b.tick,b.duration,b.pitch);});
    std::vector<Voice> voices;
    for(size_t i=0;i<clipped.size();){auto n=clipped[i];Group g{n.tick,n.tick+n.duration,{}};size_t j=i;
        while(j<clipped.size()&&clipped[j].tick==n.tick&&clipped[j].duration==n.duration){if(g.pitches.empty()||g.pitches.back()!=clipped[j].pitch)g.pitches.push_back(clipped[j].pitch);++j;}
        auto voice=std::find_if(voices.begin(),voices.end(),[&](const auto& v){return v.back().end<=g.start;});
        if(voice==voices.end()){if(voices.size()>=128)return {};voices.push_back({std::move(g)});}else voice->push_back(std::move(g));i=j;
    }if(voices.empty())voices.emplace_back();return voices;
}
void rest(std::ostringstream& xml,int duration,size_t voice){if(duration>0)xml<<"<note><rest/><duration>"<<duration<<"</duration><voice>"<<voice<<"</voice></note>\n";}
void pitched(std::ostringstream& xml,int pitch,int duration,size_t voice,bool chord,bool tieIn,bool tieOut){
    auto p=staffPitch(pitch);const char* steps="CDEFGAB";xml<<"<note>";if(chord)xml<<"<chord/>";
    xml<<"<pitch><step>"<<steps[p.diatonic%7]<<"</step>";if(p.sharp)xml<<"<alter>1</alter>";xml<<"<octave>"<<pitch/12-1<<"</octave></pitch><duration>"<<duration<<"</duration>";
    if(tieIn)xml<<"<tie type=\"stop\"/>";
    if(tieOut)xml<<"<tie type=\"start\"/>";
    xml<<"<voice>"<<voice<<"</voice>";
    if(tieIn||tieOut){xml<<"<notations>";if(tieIn)xml<<"<tied type=\"stop\"/>";if(tieOut)xml<<"<tied type=\"start\"/>";xml<<"</notations>";}xml<<"</note>\n";
}
}
ClipRange resolveRange(const Piece& p,ExportRange range){
    auto grid=barGrid(p);if(grid.size()<2)return {};
    int count=int(grid.size())-1;int first=range.firstBar,last=range.lastBar==0?count:range.lastBar;
    if(first<1||last<first||last>count)return {};
    return {grid[size_t(first-1)],std::min(endTick(p),grid[size_t(last)]),first,last};
}
StaffPitch staffPitch(int midi) noexcept{
    midi=std::clamp(midi,0,127);constexpr int step[]{0,0,1,1,2,3,3,4,4,5,5,6};constexpr bool sharp[]{false,true,false,true,false,false,true,false,true,false,true,false};return {midi/12*7+step[midi%12],sharp[midi%12]};
}
ExportClip makeExportClip(const Piece& p,const ArticulatedArrangement& a,const EditableTracks& edits,std::vector<TempoPoint> tempos,ExportOptions options){
    ExportClip clip;clip.range=resolveRange(p,options.bars);if(!clip.range.valid()||!roleValid(options.role))return {};
    clip.ppq=p.ppq;const int start=clip.range.start,end=clip.range.end,length=end-start;
    tempos.erase(std::remove_if(tempos.begin(),tempos.end(),[](auto t){return t.tick<0||t.microsPerQuarter<1||t.microsPerQuarter>0xffffff;}),tempos.end());
    clip.tempos=metadataSlice(std::move(tempos),start,end,TempoPoint{0,500000});clip.meters=metadataSlice(p.meters,start,end,Meter{0,4,4});
    auto ticks=makeTickTracks(p,a,edits);
    for(size_t r=0;r<roles.size();++r)if(chosen(options.role,r)){
        auto& dst=clip.tracks[r];
        auto note=[&](int t,int d,int pitch,int velocity,int order){int64_t stop=int64_t(t)+d;if(d<=0||t>=end||stop<=start||pitch<0||pitch>127||velocity<1||velocity>127)return;
            add(dst,std::max(start,t)-start,order,0x90,pitch,velocity);add(dst,int(std::min<int64_t>(end,stop))-start,0,0x80,pitch,0);};
        for(auto n:a[r].notes)note(n.note.tick,n.note.duration,n.note.pitch,n.note.velocity,3);
        // Last keyswitch before the clip restores the articulation, unless a new one begins at its start.
        const KeyswitchEvent* previous=nullptr;bool atStart=false;
        for(const auto& k:a[r].switches){if(k.tick<start&&(!previous||k.tick>previous->tick))previous=&k;if(k.tick==start)atStart=true;if(k.tick>=start)note(k.tick,k.duration,k.pitch,80,1);}
        if(previous&&!atStart){int d=int(std::clamp<int64_t>(int64_t(previous->tick)+previous->duration-start,1,length));for(auto k:a[r].switches)if(k.tick>start&&k.tick<end)d=std::min(d,k.tick-start);note(start,d,previous->pitch,80,1);}
        std::array<int,128> last;last.fill(-1);std::array<bool,128> current{};
        for(auto e:ticks[r])if(e.status==0xb0){if(e.tick<start)last[e.a]=e.b;else if(e.tick<end){if(e.tick==start)current[e.a]=true;add(dst,e.tick-start,2,0xb0,e.a,e.b);}}
        int sustain=last[64];
        for(int cc=0;cc<128;++cc)if(last[size_t(cc)]>=0&&!current[size_t(cc)])add(dst,0,2,0xb0,cc,last[size_t(cc)]);
        for(auto e:ticks[r])if(e.status==0xb0&&e.a==64&&e.tick>=start&&e.tick<end)sustain=e.b;
        if(sustain>=64)add(dst,length,2,0xb0,64,0);
        std::stable_sort(dst.begin(),dst.end(),[](auto x,auto y){return std::tie(x.tick,x.order)<std::tie(y.tick,y.order);});
    }
    return clip;
}
std::vector<uint8_t> writeMidi(const ExportClip& clip,ExportOptions options){
    if(!clip.range.valid()||clip.ppq<24||clip.ppq>32767||!roleValid(options.role))return {};
    const int length=clip.range.end-clip.range.start;
    Bytes out;text(out,"MThd");be(out,6,4);be(out,1,2);be(out,options.role<0?8:2,2);be(out,uint32_t(clip.ppq),2);
    struct Meta{int tick;uint8_t kind;Bytes payload;};std::vector<Meta> conductor;
    for(auto t:clip.tempos)if(t.tick>=0&&t.tick<=length&&t.microsPerQuarter>0&&t.microsPerQuarter<=0xffffff){Bytes b;be(b,uint32_t(t.microsPerQuarter),3);conductor.push_back({t.tick,0x51,std::move(b)});}
    for(auto m:clip.meters)if(m.tick>=0&&m.tick<=length&&m.numerator>0&&m.numerator<=32&&m.denominator>0&&m.denominator<=32){int exponent=0;for(int d=m.denominator;d>1;d>>=1)++exponent;conductor.push_back({m.tick,0x58,{uint8_t(m.numerator),uint8_t(exponent),24,8}});}
    std::stable_sort(conductor.begin(),conductor.end(),[](const auto& x,const auto& y){return x.tick<y.tick;});
    Bytes track;int cursor=0;for(const auto& m:conductor){meta(track,uint32_t(m.tick-cursor),m.kind,m.payload);cursor=m.tick;}meta(track,uint32_t(length-cursor),0x2f,{});chunk(out,track);
    for(size_t r=0;r<roles.size();++r)if(chosen(options.role,r)){
        track.clear();auto name=std::string(roles[r].english);meta(track,0,3,Bytes(name.begin(),name.end()));uint8_t channel=uint8_t(roles[r].channel-1);
        if(options.programChanges&&roles[r].channel!=10){vlq(track,0);track.push_back(uint8_t(0xc0|channel));track.push_back(uint8_t(roles[r].program));}
        cursor=0;for(auto e:clip.tracks[r])if(e.tick>=cursor&&e.tick<=length){vlq(track,uint32_t(e.tick-cursor));track.push_back(uint8_t(e.status|channel));track.push_back(e.a);track.push_back(e.b);cursor=e.tick;}
        meta(track,uint32_t(length-cursor),0x2f,{});chunk(out,track);
    }return out;
}
std::string writeMusicXml(const Piece& p,const Arrangement& notes,ExportOptions options,const std::string& title,bool french,std::vector<TempoPoint> tempos){
    const auto range=resolveRange(p,options.bars);if(!range.valid()||!roleValid(options.role))return {};
    const auto grid=barGrid(p);tempos.erase(std::remove_if(tempos.begin(),tempos.end(),[](auto t){return t.tick<0||t.microsPerQuarter<1||t.microsPerQuarter>0xffffff;}),tempos.end());
    auto slicedTempos=metadataSlice(std::move(tempos),range.start,range.end,TempoPoint{0,500000});
    std::ostringstream xml;xml.imbue(std::locale::classic());xml<<"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<score-partwise version=\"4.0\">\n<work><work-title>"<<escaped(title)<<"</work-title></work>\n<part-list>\n";
    for(size_t r=0;r<roles.size();++r)if(chosen(options.role,r))xml<<"<score-part id=\"P"<<r+1<<"\"><part-name>"<<escaped(french?roles[r].french:roles[r].english)<<"</part-name></score-part>\n";
    xml<<"</part-list>\n";bool tempoWritten=false;
    for(size_t r=0;r<roles.size();++r)if(chosen(options.role,r)){
        auto voices=makeVoices(notes[r],range.start,range.end);if(voices.empty())return {};
        xml<<"<part id=\"P"<<r+1<<"\">\n";std::vector<size_t> positions(voices.size());size_t mi=0,ti=0;
        for(int bar=range.firstBar;bar<=range.lastBar;++bar){
            int start=grid[size_t(bar-1)],end=std::min(range.end,grid[size_t(bar)]);if(end<=start)continue;
            while(mi+1<p.meters.size()&&p.meters[mi+1].tick<=start)++mi;
            auto m=p.meters[mi];bool partial=end-start!=std::max(1,p.ppq*4*m.numerator/m.denominator);
            xml<<"<measure number=\""<<bar<<"\""<<(partial?" implicit=\"yes\"":"")<<">\n<attributes><divisions>"<<p.ppq<<"</divisions><time><beats>"<<m.numerator<<"</beats><beat-type>"<<m.denominator<<"</beat-type></time><clef><sign>"<<(r==4||r==5?'F':'G')<<"</sign><line>"<<(r==4||r==5?4:2)<<"</line></clef></attributes>\n";
            if(!tempoWritten){while(ti<slicedTempos.size()&&slicedTempos[ti].tick+range.start<end){auto t=slicedTempos[ti++];int offset=t.tick+range.start-start;if(offset>=0){double bpm=60000000./t.microsPerQuarter;xml<<"<direction><direction-type><metronome><beat-unit>quarter</beat-unit><per-minute>"<<bpm<<"</per-minute></metronome></direction-type><offset>"<<offset<<"</offset><sound tempo=\""<<bpm<<"\"/></direction>\n";}}}
            for(size_t v=0;v<voices.size();++v){if(v)xml<<"<backup><duration>"<<end-start<<"</duration></backup>\n";const auto& voice=voices[v];auto& pos=positions[v];while(pos<voice.size()&&voice[pos].end<=start)++pos;
                int cursor=start;for(size_t i=pos;i<voice.size()&&voice[i].start<end;++i){const auto& g=voice[i];int from=std::max(start,g.start),to=std::min(end,g.end);if(to<=from)continue;
                    rest(xml,from-cursor,v+1);for(size_t n=0;n<g.pitches.size();++n)pitched(xml,g.pitches[n],to-from,v+1,n>0,g.start<start,g.end>end);cursor=to;
                }rest(xml,end-cursor,v+1);
            }xml<<"</measure>\n";if(xml.tellp()>std::streamoff(64*1024*1024))return {};
        }xml<<"</part>\n";tempoWritten=true;
    }xml<<"</score-partwise>\n";return xml.str();
}
}
