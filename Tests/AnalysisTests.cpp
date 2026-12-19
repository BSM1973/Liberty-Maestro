#include "MidiAnalysis.h"
#include <iostream>
#include <stdexcept>
#include <cmath>
using namespace maestro;
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
void chord(Piece& p,int t,int d,std::initializer_list<int> pitches){for(auto n:pitches)p.notes.push_back({t,d,n,85});}
int main(){try{
    Piece p;chord(p,0,480,{64,67,72});chord(p,480,480,{55,59,62,65});chord(p,960,480,{60,64,67});chord(p,1440,480,{57,60,64});
    auto a=analyzeMidi(p);check(a.usable,"analysis available");check(a.chords.size()==4,"four distinct chord spans");auto c=a.chords[0];check(c.root==0&&c.quality==ChordQuality::Major&&c.bass==4&&c.inversion==1,"C/E first inversion");check(a.chords[1].root==7&&a.chords[1].quality==ChordQuality::Dominant7,"G7 recognition");check(a.chords[1].tension>a.chords[2].tension,"dominant tension");check(a.chords[3].root==9&&a.chords[3].quality==ChordQuality::Minor,"Am recognition");
    check(a.melody.size()==4&&a.melody[0].pitch==72,"upper voice");check(a.counterMelody.size()==4&&a.counterMelody[0].pitch==67,"counter-voice");check(a.phrases.size()==1,"connected phrase");
    Piece key;for(int bar=0;bar<4;++bar){int t=bar*1920;chord(key,t,480,{60,64,67});chord(key,t+480,480,{65,69,72});chord(key,t+960,480,{55,59,62,65});chord(key,t+1440,480,{60,64,67});}
    auto k=analyzeMidi(key);std::cout<<"global key "<<pitchName(k.globalKey.root)<<" confidence "<<k.globalKey.confidence<<"\n";check(k.globalKey.root==0&&k.globalKey.mode==Mode::Major,"C major");check(k.sections.size()==1,"four-bar structure");
    Piece mod=key;for(auto n:key.notes){n.tick+=7680;n.pitch+=6;mod.notes.push_back(n);}auto m=analyzeMidi(mod);
    check(m.keys.size()>=2&&m.keys.front().key.root==0&&m.keys.back().key.root==6,"C to F# region change");check(m.sections.size()==2&&m.sections[0].label!=m.sections[1].label,"contrasting sections");
    Piece repeated=key;for(auto n:key.notes){n.tick+=7680;repeated.notes.push_back(n);}auto r=analyzeMidi(repeated);check(r.sections.size()==2&&r.sections[0].label==r.sections[1].label,"similar section");
    Piece rests;chord(rests,960,480,{60,64,67});chord(rests,2880,480,{62,65,69});auto s=analyzeMidi(rests);check(s.chords.front().root==-1&&s.chords.front().start==0&&s.chords.front().end==960,"initial silence");check(s.phrases.size()==2,"phrase gap");
    Piece mono;mono.notes={{0,480,60,80}};auto n=analyzeMidi(mono);check(n.usable&&n.globalKey.mode==Mode::Unknown&&n.chords.front().root==-1&&n.counterMelody.empty(),"monophonic ambiguity");
    Piece meter;meter.meters={{0,3,4},{1440,5,4}};chord(meter,0,1440,{60,64,67});chord(meter,1440,2400,{62,65,69});auto x=analyzeMidi(meter);check(x.chords[0].end==1440&&x.chords.back().end==3840,"meter transition");
    Piece bad;check(!analyzeMidi(bad).usable,"invalid rejected");
    Piece dense;dense.notes={{0,90000000,60,80},{0,90000000,64,80},{0,90000000,67,80}};dense.ppq=32767;auto d=analyzeMidi(dense);check(d.usable&&d.chords.size()==1&&d.chords[0].end==90000000,"long sustain");
    check(p.notes.size()==12+1,"source unchanged");std::cout<<"All MIDI analysis tests passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
