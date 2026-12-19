#include "MidiEditor.h"
#include <iostream>
#include <stdexcept>
using namespace maestro;
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
int main(){try{
    Arrangement a{};a[0]={{0,240,60,80},{480,240,64,90}};MidiEditorDocument d;d.reset(a,1920);
    check(d.insert(0,{960,240,67,90}),"insert");check(!d.insert(0,{100,100,60,80}),"reject identical overlap");
    check(d.move(0,{0},120,2),"move");check(d.tracks()[0].notes[0].note.pitch==62,"pitch");check(d.resize(0,{0},120),"resize");check(d.split(0,0,240),"split");check(d.tracks()[0].notes.size()==4,"split count");
    check(d.velocity(0,{0,1},110),"velocity");check(d.articulation(0,{0},int(Articulation::Legato)),"manual art");
    check(d.erase(0,{1}),"erase");check(d.undo()&&d.tracks()[0].notes.size()==4,"undo");check(d.redo()&&d.tracks()[0].notes.size()==3,"redo");
    check(d.quantize(0,{0},240),"quantize");check(d.humanize(0,{2},5,123),"humanize");
    check(d.controller(0,2,240,100,{{0,80},{480,90}}),"CC override");check(d.tracks()[0].cc[2].size()==3,"CC baseline retained");check(d.removeController(0,2,240,10),"CC erase");
    check(d.lock(0,true)&&!d.erase(0,{0}),"track lock");auto locked=d.encode();MidiEditorDocument restored;restored.reset(a,1920);check(restored.restore(locked.data(),locked.size()),"state reload");check(restored.encode()==locked,"state roundtrip");
    Arrangement fresh{};fresh[0]={{0,100,72,80}};restored.reset(fresh,1920,true);check(restored.tracks()[0].locked&&restored.tracks()[0].notes.size()==3,"locked regeneration");
    check(!restored.restore(locked.data(),locked.size()-1),"truncation rejected");check(restored.lock(0,false)&&restored.resetController(0,2),"CC revert");
    restored.reset(fresh,1920,false);check(!restored.tracks()[0].locked&&restored.tracks()[0].notes.size()==1,"new import reset");
    Piece musical;musical.notes={{0,480,60,80},{0,480,64,80},{0,480,67,80}};Arrangement arr{};arr[0]={{0,480,60,80},{0,480,64,80}};MidiEditorDocument manual;manual.reset(arr,480);check(manual.articulation(0,{1},int(Articulation::Pizzicato)),"manual articulation group");auto override=manual.overrides();check(override[0][0]==int(Articulation::Pizzicato),"onset group synchronized");auto rendered=articulate(musical,analyzeMidi(musical),manual.arrangement(),{},ArticulationSettings{},&override);check(rendered[0].notes[0].articulation==Articulation::Pizzicato&&rendered[0].notes[0].note.duration==264,"manual articulation reaches export engine");
    check(a[0].size()==2&&a[0][0].pitch==60,"source untouched");std::cout<<"All MIDI editor tests passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
