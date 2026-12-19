#include "ScoreExport.h"
#include <iostream>
#include <stdexcept>
#include <fstream>
#include <cstring>
using namespace maestro;
namespace {
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
struct MidiEvent{int tick,status,a,b;};
struct Parsed{int ppq;std::vector<std::vector<MidiEvent>> tracks;std::vector<int> lengths;};
Parsed parse(const std::vector<uint8_t>& data){
 size_t i=0;auto read=[&](){check(i<data.size(),"truncated byte");return int(data[i++]);};
 auto integer=[&](int n){unsigned v=0;while(n--)v=(v<<8)|unsigned(read());return v;};
 auto tag=[&](const char* s){for(int j=0;j<4;++j)check(read()==s[j],"chunk name");};
 auto delta=[&](){unsigned v=0;for(int j=0;j<4;++j){int x=read();v=(v<<7)|(x&127);if(!(x&128))return int(v);}throw std::runtime_error("invalid VLQ");};
 tag("MThd");check(integer(4)==6&&integer(2)==1,"SMF format 1");unsigned tracks=integer(2);Parsed result{int(integer(2)),{},{}};
 for(unsigned t=0;t<tracks;++t){tag("MTrk");auto length=integer(4);size_t stop=i+length;check(stop<=data.size(),"track size");int time=0;std::vector<MidiEvent> events;bool ended=false;
  while(i<stop){time+=delta();int s=read(),a=read();if(s==0xff){int n=delta();check(n>=0&&i+size_t(n)<=stop,"metadata size");int b=0;for(int j=0;j<n;++j){int x=read();if(j<3)b=(b<<8)|x;}events.push_back({time,s,a,b});if(a==0x2f){ended=true;check(n==0&&i==stop,"end of track final");}}
   else{int b=((s&0xf0)==0xc0||(s&0xf0)==0xd0)?0:read();check((s&0x80)&&a<128&&b<128,"channel event");events.push_back({time,s,a,b});}}
  check(ended&&i==stop,"EOT");result.tracks.push_back(std::move(events));result.lengths.push_back(time);
 }check(i==data.size(),"trailing data");return result;
}
bool event(const std::vector<MidiEvent>& t,int tick,int status,int a,int b=-1){for(auto e:t)if(e.tick==tick&&e.status==status&&e.a==a&&(b<0||b==e.b))return true;return false;}
}
int main(int argc,char** argv){try{
 Piece p;p.notes={{0,3000,60,90}};p.meters={{0,4,4},{1920,3,4}};
 ArticulatedArrangement a{};a[0].notes={{{1800,300,60,91},Articulation::Legato},{{2100,900,60,82},Articulation::Sustain}};
 a[0].switches={{1800,5,24},{2100,5,25}};a[0].expression={{1800,70},{1920,90},{2500,100}};a[0].modulation={{1820,43}};
 a[5].notes={{{1920,240,36,100},Articulation::Marcato}};
 EditableTracks edits{};edits[0].cc[3]={{1810,127}};edits[0].ccEdited[3]=true;
 ExportOptions opts;opts.role=0;opts.bars={2,2};
 auto clip=makeExportClip(p,a,edits,{{0,500000},{1800,600000},{2200,400000}},opts);
 check(clip.range.start==1920&&clip.range.end==3000,"bar range clips partial last measure");
 auto data=writeMidi(clip,opts);auto parsed=parse(data);check(parsed.ppq==480&&parsed.tracks.size()==2,"single role track + conductor");
 check(event(parsed.tracks[0],0,0xff,0x51,600000)&&event(parsed.tracks[0],280,0xff,0x51,400000),"tempo chase and change");
 check(event(parsed.tracks[0],0,0xff,0x58,0x030218),"meter change");
 auto& t=parsed.tracks[1];check(event(t,0,0x90,60,91)&&event(t,180,0x80,60,0)&&event(t,180,0x90,60,82),"cross-boundary note clip and reattack");
 check(event(t,0,0x90,24,80)&&event(t,1,0x80,24,0)&&event(t,180,0x90,25,80),"keyswitch chase");
 check(event(t,0,0xb0,11,90)&&event(t,0,0xb0,1,43)&&event(t,0,0xb0,64,127),"controller chase");
 check(event(t,1080,0x80,60,0)&&event(t,1080,0xb0,64,0),"final release");
 check(!event(t,0,0xc0,48),"GM off");opts.programChanges=true;check(event(parse(writeMidi(clip,opts)).tracks[1],0,0xc0,48),"GM option");
 ExportOptions full;full.programChanges=true;auto all=makeExportClip(p,a,edits,{},full);auto allParsed=parse(writeMidi(all,full));
 check(allParsed.tracks.size()==8&&event(allParsed.tracks[6],1920,0x99,36,100),"seven tracks and drum channel");
 for(int n:allParsed.lengths)check(n==3000,"consistent clip length across tracks");
 ExportOptions invalid;invalid.bars={3,2};check(writeMidi(makeExportClip(p,a,edits,{},invalid),invalid).empty(),"invalid range rejected");
 Arrangement notation{};notation[0]={{0,2400,60,90},{0,2400,64,90},{480,240,67,80},{2500,300,61,80}};
 auto xml=writeMusicXml(p,notation,full,"A & <B>",true,{{0,500000},{2200,600000}});
 check(xml.find("A &amp; &lt;B&gt;")!=std::string::npos,"XML escaping");
 check(xml.find("<chord/>")!=std::string::npos&&xml.find("<backup>")!=std::string::npos,"polyphonic voices and chords");
 check(xml.find("<tie type=\"start\"/>")!=std::string::npos&&xml.find("<tie type=\"stop\"/>")!=std::string::npos,"cross-measure ties");
 check(xml.find("<alter>1</alter>")!=std::string::npos&&xml.find("<beats>3</beats>")!=std::string::npos,"pitch and meter");
 check(xml.find("<sound tempo=\"100\"/>")!=std::string::npos,"MusicXML tempo");
 check(xml.find("<measure number=\"2\" implicit=\"yes\">")!=std::string::npos,"partial measure");
 check(writeMusicXml(p,notation,invalid,"bad",false).empty(),"invalid XML range rejected");
 check(staffPitch(60).diatonic==35&&staffPitch(61).sharp&&!staffPitch(62).sharp,"staff mapping");
 if(argc>1){std::ofstream f(argv[1]);f<<xml;}
 std::cout<<"All score and MIDI export tests passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
