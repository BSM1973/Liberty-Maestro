#include "Performance.h"
#include "PreviewSchedule.h"
#include <iostream>
#include <stdexcept>
#include <array>
using namespace maestro;
namespace {
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
bool same(const std::vector<ControllerPoint>& a,const std::vector<ControllerPoint>& b){if(a.size()!=b.size())return false;for(size_t i=0;i<a.size();++i)if(a[i].tick!=b[i].tick||a[i].value!=b[i].value)return false;return true;}
bool same(const ArticulationTrack& a,const ArticulationTrack& b){if(a.notes.size()!=b.notes.size()||a.switches.size()!=b.switches.size()||!same(a.expression,b.expression)||!same(a.modulation,b.modulation))return false;
 for(size_t i=0;i<a.notes.size();++i){auto n=a.notes[i],m=b.notes[i];if(n.articulation!=m.articulation||n.note.tick!=m.note.tick||n.note.duration!=m.note.duration||n.note.velocity!=m.note.velocity||n.note.pitch!=m.note.pitch)return false;}
 for(size_t i=0;i<a.switches.size();++i){auto k=a.switches[i],l=b.switches[i];if(k.tick!=l.tick||k.duration!=l.duration||k.pitch!=l.pitch)return false;}return true;}
void bounds(const ArticulationTrack& t,int end){
 std::array<int,128> last{};last.fill(-1);int tick=-1;
 for(auto x:t.notes){auto n=x.note;check(n.tick>=tick&&n.tick>=0&&n.tick+n.duration<=end&&n.duration>0&&n.velocity>=1&&n.velocity<=127,"note bounds");check(last[n.pitch]<=n.tick,"same pitch overlap");last[n.pitch]=n.tick+n.duration;tick=n.tick;}
 for(auto* c:{&t.expression,&t.modulation}){tick=-1;check(c->size()<=4096,"curve maximum");for(auto p:*c){check(p.tick>tick&&p.tick<end&&p.value>=0&&p.value<=127,"CC bounds/order");tick=p.tick;}}
 tick=-1;for(auto k:t.switches){check(k.tick>tick&&k.duration>0&&k.tick+k.duration<=end,"keyswitch order/bounds");tick=k.tick;}
}
}
int main(){try{
 Piece p;p.notes={{0,3840,60,90}};Analysis a;a.phrases={{0,3840,16}};a.chords={{0,1920,0,0,0,ChordQuality::Major,1,.2f},{1920,3840,7,7,0,ChordQuality::Dominant7,1,.9f}};
 ArticulatedArrangement base{};for(size_t r=0;r<roles.size();++r)for(int tick=0;tick<3840;tick+=240){auto art=tick<1920?Articulation::Crescendo:Articulation::Diminuendo;base[r].notes.push_back({{tick,240,60,82},art});base[r].notes.push_back({{tick,240,64,82},art});base[r].switches.push_back({tick,10,24});base[r].expression.push_back({tick,80});}
 EditableTracks edits{};PerformanceSettings cfg;for(auto& r:cfg.role)r={100,100,100};cfg.modulation=true;
 auto disabled=base;auto off=cfg;off.enabled=false;applyPerformance(p,a,off,true,edits,disabled);check(same(disabled[0],base[0]),"disabled exact legacy");
 auto zero=base;auto zeroCfg=cfg;for(auto& r:zeroCfg.role)r={0,0,0};applyPerformance(p,a,zeroCfg,true,edits,zero);check(same(zero[0],base[0]),"zero sliders exact");
 auto rendered=base;applyPerformance(p,a,cfg,true,edits,rendered);auto again=base;applyPerformance(p,a,cfg,true,edits,again);
 for(size_t r=0;r<roles.size();++r){check(same(rendered[r],again[r]),"deterministic");bounds(rendered[r],3840);for(size_t i=0;i<base[r].notes.size();++i){const auto& n=rendered[r].notes[i];check(n.note.pitch==base[r].notes[i].note.pitch&&n.articulation==base[r].notes[i].articulation,"pitch/articulation preserved");check(n.note.tick==rendered[r].notes[i/2*2].note.tick,"common onset retained");check(rendered[r].switches[i/2].tick==n.note.tick,"keyswitch follows onset");}}
 check(!same(rendered[0],base[0]),"changes rendered");check(rendered[0].expression.size()>base[0].expression.size()&&!rendered[0].modulation.empty(),"CC11/1 generated");check(rendered[5].modulation.empty(),"no drum modulation");
 auto alternate=base;cfg.seed=1999;applyPerformance(p,a,cfg,true,edits,alternate);check(!same(alternate[0],rendered[0]),"seed changes rendition");
 auto epic=base;cfg.seed=1973;cfg.profile=PerformanceProfile::Epic;applyPerformance(p,a,cfg,true,edits,epic);check(!same(epic[0],rendered[0]),"profile changes rendition");
 auto locked=base;edits[0].locked=true;edits[1].ccEdited[0]=edits[1].ccEdited[2]=true;edits[1].cc[0]={{15,101}};edits[1].cc[2]={{20,42}};applyPerformance(p,a,cfg,true,edits,locked);check(same(locked[0],base[0]),"locked exact");check(same(locked[1].expression,base[1].expression)&&locked[1].modulation.empty(),"manual CC excluded from generation");
 auto noCC=base;applyPerformance(p,a,cfg,false,EditableTracks{},noCC);check(noCC[0].modulation.empty(),"expression off disables new controllers");
 auto schedule=makePreviewSchedule(p,rendered,edits,{},48000);int cc1=0,manual=0;for(auto e:schedule.tracks[0])if(e.status==0xb0&&e.data1==1)++cc1;for(auto e:schedule.tracks[1])if(e.status==0xb0&&e.data1==1&&e.data2==101)++manual;
 check(cc1==int(rendered[0].modulation.size())&&manual==1,"preview generated and manual CC1");
 edits[0].ccEdited[0]=true;auto emptyManual=makePreviewSchedule(p,rendered,edits,{},48000);for(auto e:emptyManual.tracks[0])check(!(e.status==0xb0&&e.data1==1),"empty manual CC1 mutes automation");
 auto invalid=cfg;invalid.role[0]={-5,500,700};invalid.profile=PerformanceProfile(100);invalid.seed=0;auto sane=sanitizePerformance(invalid);check(sane.seed==1&&sane.role[0].dynamics==0&&sane.role[0].timing==100&&sane.profile==PerformanceProfile::Epic,"sanitize");
 Piece dense;dense.notes={{0,120000,60,90}};ArticulatedArrangement large{};for(int tick=0;tick<120000;tick+=2)large[0].notes.push_back({{tick,2,60,85},Articulation::Sustain});Analysis denseAnalysis;denseAnalysis.phrases={{0,120000,60000}};applyPerformance(dense,denseAnalysis,cfg,true,EditableTracks{},large);bounds(large[0],120000);check(large[0].notes.size()==60000,"dense polyphony count");
 std::cout<<"All cinematic performance tests passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
