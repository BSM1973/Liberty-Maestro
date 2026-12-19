#include "UiLayout.h"
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace maestro::ui;
void check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
void validate(Rect outer,const std::vector<Rect>& controls){
 for(auto r:controls)check(r.w>0&&r.h>0&&outer.contains(r),"clipped or empty control");
 for(size_t i=0;i<controls.size();++i)for(size_t j=i+1;j<controls.size();++j)check(!controls[i].overlaps(controls[j]),"overlapping controls");
}
int main(){try{
 int cases=0;
 for(int w:{850,900,1024,1120,1280,1440,1920,2560,3840})for(int h:{600,640,700,768,900,1080,1600,2160})for(bool standalone:{false,true})for(bool inspector:{false,true}){
  auto m=mainLayout(w,h,inspector,standalone);Rect outer{0,0,w,h};validate(outer,{m.header,m.navigation,m.workspace,m.footer});
  std::vector<Rect> headers{m.brand,m.source,m.language,m.importMidi,m.demo,m.exportMidi};headers.push_back(m.fullScreen);check(m.fullScreen.w>=(standalone?120:85),"fullscreen/enlarge button clipped");validate(m.header,headers);
  validate(m.navigation,{m.tabs.begin(),m.tabs.end()});for(auto t:m.tabs)check(t.w>=78&&t.h>=30,"tab too small");
  validate(m.footer,{m.play,m.stop,m.transport,m.status});
  validate(m.content,{m.title,m.body});check(m.body.h>=350,"workspace too short");
  if(inspector){validate(m.workspace,{m.inspector,m.content});validate(m.inspector,{m.inspectorControls.begin(),m.inspectorControls.end()});check(m.inspectorControls.back().h>=34,"generate button clipped");}
  else {check(m.body.w>=800,"editor width below target");auto p=pianoLayout(m.body.w,m.body.h);
   std::vector<Rect> controls(p.controls.begin(),p.controls.begin()+17);controls.insert(controls.end(),{p.ruler,p.keys,p.roll,p.ccLabel,p.cc,p.message});validate({0,0,m.body.w,m.body.h},controls);check(p.roll.h>=150&&p.roll.w>=650,"piano canvas too small");
   auto r=rackLayout(m.body.w,m.body.h);validate({0,0,m.body.w,m.body.h},{r.header,r.search,r.actions,r.mix,r.status,r.table});validate(r.table,{r.rows.begin(),r.rows.end()});for(size_t i=0;i<r.rows.size();++i){validate(r.rows[i],{r.mute[i],r.solo[i]});check(r.rows[i].h>=24,"rack row too short");}
  }
  ++cases;
 }
 std::cout<<"UI layout: "<<cases<<" responsive configurations passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
