#include "PresetEngine.h"
#include <iostream>
#include <stdexcept>
#include <set>
using namespace maestro;
namespace {
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
}
int main(){try{
 auto& factory=factoryPresets();check(factory.size()==17,"factory count");std::set<std::string> ids;std::set<std::vector<uint8_t>> unique;
 for(const auto& f:factory){check(ids.insert(f.id).second&&validPreset(f.config),"factory identities and config");auto encoded=encodePreset(f.config);check(!encoded.empty()&&unique.insert(encoded).second,"factory distinct settings");
  PresetConfig round;check(decodePreset(encoded.data(),encoded.size(),round)&&encodePreset(round)==encoded,"factory lossless roundtrip");
  check(!(f.config.scope&PresetKeys)&&!(f.config.scope&PresetRack),"factory never overwrites keys or rack");
 }
 PresetConfig user;user.scope=presetMusical|PresetRack;user.settings={Style::Hybrid,81,73,55};user.professional=false;user.performance.seed=67890;user.performance.modulation=true;user.performance.role[2]={42,77,66};
 check(setKeyswitch(user.articulation,0,Articulation::Sustain,24)&&setKeyswitch(user.articulation,0,Articulation::Spiccato,25),"map setup");
 auto data=encodePreset(user);PresetConfig decoded;check(decodePreset(data.data(),data.size(),decoded)&&encodePreset(decoded)==data,"complete preset roundtrip");
 for(size_t n=0;n<data.size();++n)check(!decodePreset(data.data(),n,decoded)&&encodePreset(decoded)==data,"truncated payload transactional rejection");
 auto malformed=data;malformed.push_back(0);check(!decodePreset(malformed.data(),malformed.size(),decoded),"trailing bytes");
 for(auto offset:{size_t(0),size_t(3),size_t(4),size_t(5),size_t(6),size_t(9),size_t(14),size_t(19),data.size()-1}){malformed=data;malformed[offset]=255;check(!decodePreset(malformed.data(),malformed.size(),decoded),"invalid field rejected");}
 malformed=data;malformed[19+size_t(Articulation::Spiccato)]=malformed[19];check(!decodePreset(malformed.data(),malformed.size(),decoded),"duplicate keys rejected");
 auto merged=user;mergePreset(merged,factory[0].config);check(merged.articulation.keys==user.articulation.keys,"factory retains custom keys");check(merged.settings.style==Style::Cinematic&&merged.professional,"factory orchestration applied");
 auto edited=merged;mergePreset(edited,factory[13].config);check(edited.settings.style==merged.settings.style&&edited.articulation.keys==merged.articulation.keys&&!edited.articulation.enabled&&!edited.performance.enabled,"art profile scope");
 auto rack=user;rack.scope=PresetRack;auto prior=encodePreset(edited);mergePreset(edited,rack);check(encodePreset(edited)==prior,"rack only preserves music");
 auto art=user;art.scope=PresetArticulation|PresetKeys;auto base=merged;mergePreset(base,art);check(base.articulation.keys==art.articulation.keys&&base.settings.style==merged.settings.style,"user mapping scope");
 auto bad=user;bad.articulation.keys[5][0]=24;check(!validPreset(bad)&&encodePreset(bad).empty(),"percussion map rejected");
 bad=user;bad.articulation.keys[0][0]=60;check(!validPreset(bad),"musical range keys rejected");
 bad=user;bad.scope=0;check(!validPreset(bad),"empty scope rejected");
 auto piece=demo();auto analysis=analyzeMidi(piece);auto arr=generateProfessional(piece,analysis,user.settings);
 MidiEditorDocument document;document.reset(arr,endTick(piece));check(document.lock(0,true),"lock track");auto locked=document.tracks()[0].notes;
 auto before=document.encode();auto next=merged;mergePreset(next,factory[8].config);check(document.encode()==before,"merge cannot mutate edit document");
 document.reset(generateProfessional(piece,analysis,next.settings),endTick(piece),true);check(document.tracks()[0].locked&&document.tracks()[0].notes.size()==locked.size(),"locked track survives regeneration");
 for(size_t i=0;i<locked.size();++i){auto n=locked[i].note,m=document.tracks()[0].notes[i].note;check(n.tick==m.tick&&n.pitch==m.pitch&&n.duration==m.duration&&n.velocity==m.velocity,"locked note exact");}
 std::cout<<"All orchestral preset tests passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
