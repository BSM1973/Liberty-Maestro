#include "PreviewSchedule.h"
#include <iostream>
#include <stdexcept>
using namespace maestro;
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
int main(){try{
 Piece p;p.notes={{0,960,60,90}};ArticulatedArrangement a{};a[0].notes={{{0,480,60,90},Articulation::Sustain},{{480,480,60,90},Articulation::Legato}};a[0].switches={{0,10,24}};a[0].expression={{0,100},{480,90}};
 EditableTracks edits{};edits[0].cc[0]={{240,64}};
 auto s=makePreviewSchedule(p,a,edits,{{0,500000},{480,1000000}},48000);
 check(s.endSample==72001,"tempo change");
 auto& e=s.tracks[0];check(e.size()==9&&e[0].status==0x90&&e[0].data1==24&&e[1].status==0xb0&&e[2].data1==60,"switch before musical note");
 bool ordered=false;for(size_t i=0;i+1<e.size();++i)if(e[i].sample==24000&&e[i].status==0x80&&e[i+1].sample==24000&&e[i+1].status==0xb0)ordered=true;check(ordered,"note-off precedes next onset");
 check(e.back().sample==72000&&e.back().status==0x80,"last note-off");
 check(s.tracks[1].empty(),"role isolation");check(makePreviewSchedule(p,a,edits,{},0).endSample==0,"invalid sample rate");
 std::cout<<"All preview scheduling tests passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
