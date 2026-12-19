#include "Orchestration.h"
#include <array>
#include <iostream>
#include <set>
#include <stdexcept>
#include <sstream>
using namespace maestro;
void check(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
int main(){
 try {
    auto p=demo();check(valid(p),"valid demo");check(p.notes.size()==64,"source notes");check(barGrid(p).size()==9,"8 bars");
    std::set<std::string> results;
    for(auto style:{Style::Cinematic,Style::Chamber,Style::Epic,Style::Hybrid}){
        auto a=generate(p,{style,65,60,35});std::ostringstream repr;size_t total=0;
        for(const auto& track:a){std::array<int,128> last{};last.fill(-1);for(auto n:track){check(n.tick>=0&&n.duration>0&&n.tick+n.duration<=endTick(p),"timing");check(n.pitch>=0&&n.pitch<=127&&n.velocity>=1&&n.velocity<=127,"MIDI bounds");check(last[n.pitch]<=n.tick,"no overlapping identical note");last[n.pitch]=n.tick+n.duration;++total;repr<<n.tick<<','<<n.duration<<','<<n.pitch<<','<<n.velocity<<';';}repr<<'|';}
        check(total>0,"generated notes");results.insert(repr.str());std::cout<<"style "<<int(style)<<": "<<total<<" notes\n";
        if(style==Style::Chamber)check(a[1].empty()&&a[3].empty()&&a[5].empty()&&a[6].empty(),"chamber roles");
    }
    check(results.size()==4,"four distinct styles");check(p.notes.size()==64,"source unmodified");
    Piece invalid=p;invalid.notes[0].pitch=128;check(!valid(invalid),"invalid pitch");check(generate(invalid,{} )[0].empty(),"invalid source rejected");
    Piece odd=p;odd.meters={{0,3,4},{1440,5,4}};auto g=barGrid(odd);check(g[1]==1440&&g[2]==3840,"meter transition");
    Piece rest;rest.notes={{1920,480,60,90}};auto a=generate(rest,{});check(!a[0].empty()&&a[0][0].tick==1920,"rest preserved");
    Piece longNote;longNote.ppq=32767;longNote.notes={{0,90000000,48,70},{0,90000000,72,90}};auto longResult=generate(longNote,{Style::Chamber,65,20,0});check(!longResult[2].empty()&&longResult[2][0].duration==82800000,"long-note duration uses 64-bit arithmetic");
    std::cout<<"All core tests passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
