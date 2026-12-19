#include "ProfessionalOrchestration.h"
#include <algorithm>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
using namespace maestro;
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
void chord(Piece& p,int t,int d,std::initializer_list<int> pitches){for(auto n:pitches)p.notes.push_back({t,d,n,85});}
std::string hash(const Arrangement& r){std::ostringstream s;for(const auto& track:r){for(auto n:track)s<<n.tick<<','<<n.duration<<','<<n.pitch<<','<<n.velocity<<';';s<<'|';}return s.str();}
int main(){try{
    Piece p;chord(p,0,480,{64,67,72});chord(p,480,480,{55,59,62,65});chord(p,960,480,{60,64,67});chord(p,1920,480,{57,60,64});
    auto a=analyzeMidi(p);auto r=generateProfessional(p,a,{Style::Cinematic,65,70,50});
    check(!r[4].empty()&&r[4][0].pitch%12==4,"inversion preserved by bass");
    check(std::any_of(r[0].begin(),r[0].end(),[](auto n){return n.tick==480;}),"beat-level harmonic change");
    std::set<std::string> styles;for(auto style:{Style::Cinematic,Style::Chamber,Style::Epic,Style::Hybrid}){
        auto x=generateProfessional(p,a,{style,65,70,50});check(!x[0].empty()&&!x[2].empty()&&!x[4].empty(),"principal voices");
        for(size_t i=0;i<x.size();++i){std::array<int,128> last{};last.fill(-1);for(auto n:x[i]){
            check(n.tick>=0&&n.duration>0&&n.tick+n.duration<=endTick(p),"event timing");
            check(n.pitch>=professionalRanges[i].low&&n.pitch<=professionalRanges[i].high,"role register");
            check(n.velocity>=1&&n.velocity<=127,"velocity bounds");check(last[n.pitch]<=n.tick,"no same-pitch overlap");last[n.pitch]=n.tick+n.duration;
            check(n.tick+n.duration<=1440||n.tick>=1920,"silent passage preserved");}}
        if(style==Style::Chamber)check(x[1].empty()&&x[3].empty()&&x[5].empty()&&x[6].empty(),"chamber instrumentation");
        styles.insert(hash(x));check(hash(x)==hash(generateProfessional(p,a,{style,65,70,50})),"deterministic");
    }check(styles.size()==4,"style distinctions");
    auto quiet=generateProfessional(p,a,{Style::Cinematic,10,20,0});auto loud=generateProfessional(p,a,{Style::Cinematic,90,90,0});check(loud[0][0].velocity>quiet[0][0].velocity&&loud[0].size()>quiet[0].size(),"intensity/density");
    Piece mono;mono.notes={{0,480,61,75}};auto ma=analyzeMidi(mono);auto mx=generateProfessional(mono,ma,{Style::Chamber,65,60,35});for(size_t i=0;i<mx.size();++i)if(i!=5)for(auto n:mx[i])check(n.pitch%12==1,"no invented harmony in unknown mono");
    Piece line;line.notes={{0,480,60,80},{480,480,62,80},{960,480,127,80}};auto lineAnalysis=analyzeMidi(line);auto lineResult=generateProfessional(line,lineAnalysis,{Style::Chamber,65,60,35});check(lineResult[0].size()==3,"separate unknown note boundaries");for(size_t i=0;i<3;++i)check(lineResult[0][i].pitch%12==line.notes[i].pitch%12,"unknown notes retain original pitch class");
    std::vector<int> one,two;for(auto n:r[0]){if(n.tick==0)one.push_back(n.pitch);if(n.tick==480)two.push_back(n.pitch);}
    check(one.size()==3&&two.size()==3,"three distinct harmony voices");for(size_t i=0;i<one.size();++i)check(std::abs(one[i]-two[i])<=7,"voice-leading common progression");
    Piece longNote;longNote.ppq=32767;longNote.notes={{0,90000000,60,80},{0,90000000,64,80},{0,90000000,67,80}};auto la=analyzeMidi(longNote);
    auto lx=generateProfessional(longNote,la,{Style::Chamber,65,60,35});check(!lx[2].empty()&&lx[2][0].duration==85500000,"long-note safe scaling");
    Piece demoPiece=demo();auto demoAnalysis=analyzeMidi(demoPiece);auto dx=generateProfessional(demoPiece,demoAnalysis,{});check(hash(dx)!=hash(generate(demoPiece,{})),"professional differs from legacy");
    check(generateProfessional(Piece{},Analysis{},{} )[0].empty(),"invalid source rejected");
    std::cout<<"All professional orchestration tests passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
