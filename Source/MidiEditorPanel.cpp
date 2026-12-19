#include "MidiEditorPanel.h"
#include <algorithm>
#include <cmath>
namespace {
const auto bg=juce::Colour(0xff10151d),line=juce::Colour(0xff354453),gold=juce::Colour(0xffe7ad72),dim=juce::Colour(0xffa4b3c3),blue=juce::Colour(0xff83b5df);
bool blackKey(int p){int pc=p%12;return pc==1||pc==3||pc==6||pc==8||pc==10;}
}
MidiEditorPanel::MidiEditorPanel(MaestroProcessor& p):processor(p){
    setWantsKeyboardFocus(true);
    for(auto* c:{&role,&tool,&grid,&manualArt,&controller,&zoom})addAndMakeVisible(*c);
    for(auto* b:{&undo,&redo,&applyVel,&quantize,&humanize,&resetCC})addAndMakeVisible(*b);
    addAndMakeVisible(lock);addAndMakeVisible(velocity);addAndMakeVisible(position);addAndMakeVisible(message);
    velocity.setSliderStyle(juce::Slider::LinearHorizontal);velocity.setTextBoxStyle(juce::Slider::TextBoxRight,false,38,23);velocity.setRange(1,127,1);velocity.setValue(90);
    position.setSliderStyle(juce::Slider::LinearHorizontal);position.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
    message.setColour(juce::Label::textColourId,dim);message.setFont(juce::FontOptions(11.f));
    role.onChange=[this]{selected.clear();updateControls();repaint();};zoom.onChange=[this]{updateWindow();repaint();};position.onValueChange=[this]{updateWindow();repaint();};
    controller.onChange=[this]{repaint();};
    undo.onClick=[this]{perform([](auto& d){return d.undo();});};redo.onClick=[this]{perform([](auto& d){return d.redo();});};
    lock.onClick=[this]{perform([&](auto& d){return d.lock(roleIndex(),lock.getToggleState());});};
    applyVel.onClick=[this]{perform([&](auto& d){return d.velocity(roleIndex(),selected,int(velocity.getValue()));},false);};
    quantize.onClick=[this]{perform([&](auto& d){return d.quantize(roleIndex(),selected,gridTicks());});};
    humanize.onClick=[this]{perform([&](auto& d){return d.humanize(roleIndex(),selected,std::max(1,ppq/32),uint32_t(juce::Random::getSystemRandom().nextInt()));});};
    manualArt.onChange=[this]{if(!selected.empty())perform([&](auto& d){return d.articulation(roleIndex(),selected,manualArt.getSelectedId()-2);},false);};
    resetCC.onClick=[this]{perform([&](auto& d){return d.resetController(roleIndex(),laneIndex());},false);};
    translate();
}
juce::String MidiEditorPanel::tr(const char* fr,const char* en)const{return juce::String::fromUTF8(french?fr:en);}
void MidiEditorPanel::translate(){
    auto rebuild=[](juce::ComboBox& c,int fallback,const auto& fn){int old=c.getSelectedId();c.clear(juce::dontSendNotification);fn();c.setSelectedId(old>0?old:fallback,juce::dontSendNotification);};
    rebuild(role,1,[&]{for(size_t i=0;i<maestro::roles.size();++i)role.addItem(tr(maestro::roles[i].french,maestro::roles[i].english),int(i)+1);});
    rebuild(tool,1,[&]{tool.addItem(tr("Sélection","Select"),1);tool.addItem(tr("Crayon","Pencil"),2);tool.addItem(tr("Gomme","Erase"),3);tool.addItem(tr("Ciseaux","Split"),4);});
    rebuild(grid,3,[&]{grid.addItem("1/4",1);grid.addItem("1/8",2);grid.addItem("1/16",3);grid.addItem("1/32",4);grid.addItem(tr("Libre","Free"),5);});
    rebuild(manualArt,1,[&]{manualArt.addItem(tr("Auto","Auto"),1);for(size_t i=0;i<maestro::articulationCount;++i)manualArt.addItem(juce::String::fromUTF8(maestro::articulationName(maestro::Articulation(i),french)),int(i)+2);});
    rebuild(controller,3,[&]{for(size_t i=0;i<maestro::editorControllers.size();++i)controller.addItem("CC"+juce::String(maestro::editorControllers[i]),int(i)+1);});
    rebuild(zoom,3,[&]{for(int i=0;i<4;++i)zoom.addItem(juce::String(2<<i)+tr(" mes."," bars"),i+1);zoom.addItem(tr("Tout","All"),5);});
    undo.setButtonText(tr("Annuler","Undo"));redo.setButtonText(tr("Rétablir","Redo"));applyVel.setButtonText(tr("Vélocité","Velocity"));quantize.setButtonText(tr("Quantifier","Quantize"));humanize.setButtonText(tr("Humaniser","Humanize"));resetCC.setButtonText(tr("CC auto","Reset CC"));lock.setButtonText(tr("Verrou","Lock"));
}
size_t MidiEditorPanel::roleIndex()const{return size_t(std::clamp(role.getSelectedId()-1,0,int(maestro::roles.size()-1)));}
size_t MidiEditorPanel::laneIndex()const{return size_t(std::clamp(controller.getSelectedId()-1,0,3));}
int MidiEditorPanel::gridTicks()const{int id=grid.getSelectedId();return id==5?1:std::max(1,ppq/(1<<std::clamp(id-1,0,3)));}
void MidiEditorPanel::update(const MaestroProcessor::Snapshot& v){
    bool languageChanged=french!=v.french;french=v.french;
    const auto& old=tracks[roleIndex()].notes;const auto& next=v.edits[roleIndex()].notes;
    if(old.size()!=next.size()||!std::equal(old.begin(),old.end(),next.begin(),[](auto a,auto b){return a.note.tick==b.note.tick&&a.note.pitch==b.note.pitch&&a.note.duration==b.note.duration;}))selected.clear();
    tracks=v.edits;ppq=v.piece.ppq;end=maestro::endTick(v.piece);bars=maestro::barGrid(v.piece);
    for(size_t r=0;r<tracks.size();++r){autoCC[r]=v.articulated[r].expression;autoMod[r]=v.articulated[r].modulation;}
    canUndo=v.canUndo;canRedo=v.canRedo;if(languageChanged)translate();
    selected.erase(std::remove_if(selected.begin(),selected.end(),[&](size_t i){return i>=tracks[roleIndex()].notes.size();}),selected.end());
    updateWindow();updateControls();repaint();
}
void MidiEditorPanel::updateWindow(){
    if(updatingWindow)return;updatingWindow=true;
    const int count=std::max(1,int(bars.size())-1),visible=zoom.getSelectedId()==5?count:std::min(count,2<<std::clamp(zoom.getSelectedId()-1,0,3));
    int maxStart=std::max(0,count-visible),start=std::clamp(int(position.getValue()),0,maxStart);
    position.setRange(0,std::max(1,maxStart),1);position.setValue(start,juce::dontSendNotification);position.setEnabled(maxStart>0);
    windowStart=bars.empty()?0:bars[size_t(start)];windowEnd=bars.size()>1?std::min(end,bars[size_t(std::min(count,start+visible))]):std::max(1,end);windowEnd=std::max(windowStart+1,windowEnd);updatingWindow=false;
}
void MidiEditorPanel::updateControls(){
    bool locked=tracks[roleIndex()].locked;lock.setToggleState(locked,juce::dontSendNotification);
    undo.setEnabled(canUndo);redo.setEnabled(canRedo);for(auto* b:{&applyVel,&quantize,&humanize})b->setEnabled(!locked&&!selected.empty());
    manualArt.setEnabled(!locked&&!selected.empty());resetCC.setEnabled(!locked);message.setText(locked?tr("Piste verrouillée — modifications conservées à la régénération","Locked — edits preserved on regeneration"):tr("Maj-clic : sélection multiple • glisser : déplacer • bord droit : durée","Shift-click: multi-select • drag: move • right edge: resize"),juce::dontSendNotification);
}
bool MidiEditorPanel::perform(const std::function<bool(maestro::MidiEditorDocument&)>& f,bool clear){
    if(!processor.editMidi(f)){message.setText(tr("Édition refusée : chevauchement, limite ou verrouillage","Edit rejected: overlap, limit or locked track"),juce::dontSendNotification);return false;}
    if(clear)selected.clear();
    if(changed)changed();else update(processor.snapshot());
    return true;
}
void MidiEditorPanel::resized(){
    auto area=getLocalBounds().reduced(3);auto row=area.removeFromTop(30);
    auto place=[&](juce::Component& c,int w){c.setBounds(row.removeFromLeft(w).reduced(2,2));};
    place(role,106);place(tool,86);place(grid,63);place(undo,70);place(redo,70);place(lock,75);
    row=area.removeFromTop(30);place(velocity,106);place(applyVel,70);place(manualArt,108);place(quantize,85);place(humanize,88);
    row=area.removeFromTop(30);place(controller,76);place(resetCC,84);place(zoom,94);position.setBounds(row.reduced(3,3));
    message.setBounds(area.removeFromBottom(21));auto cc=area.removeFromBottom(66);ccLane=cc.withTrimmedLeft(48).reduced(1);area.removeFromBottom(4);keys=area.removeFromLeft(48);roll=area.reduced(1);
}
int MidiEditorPanel::tickAt(int x)const{double ratio=double(x-roll.getX())/std::max(1,roll.getWidth());return std::clamp(windowStart+int(std::lround(ratio*(windowEnd-windowStart))),0,std::max(0,end-1));}
int MidiEditorPanel::pitchAt(int y)const{auto range=maestro::editorRanges[roleIndex()];int count=range.high-range.low+1;int p=range.high-int(double(y-roll.getY())*count/std::max(1,roll.getHeight()));return std::clamp(p,range.low,range.high);}
int MidiEditorPanel::snapped(int tick)const{int g=gridTicks();return int(std::clamp((std::int64_t(tick)+g/2)/g*g,std::int64_t(0),std::int64_t(std::max(0,end-1))));}
juce::Rectangle<float> MidiEditorPanel::noteBox(const maestro::Note& n)const{
    auto range=maestro::editorRanges[roleIndex()];float h=float(roll.getHeight())/(range.high-range.low+1),scale=float(roll.getWidth())/std::max(1,windowEnd-windowStart);
    return {roll.getX()+(n.tick-windowStart)*scale,roll.getY()+(range.high-n.pitch)*h+0.5f,std::max(1.f,n.duration*scale-0.8f),std::max(1.f,h-1.f)};
}
int MidiEditorPanel::hit(juce::Point<int> p)const{const auto& ns=tracks[roleIndex()].notes;for(size_t i=ns.size();i>0;--i)if(noteBox(ns[i-1].note).contains(p.toFloat()))return int(i-1);return -1;}
const std::vector<maestro::ControllerPoint>& MidiEditorPanel::ccPoints()const{const auto& t=tracks[roleIndex()];auto l=laneIndex();if(!t.ccEdited[l]){if(l==2)return autoCC[roleIndex()];if(l==0)return autoMod[roleIndex()];}return t.cc[l];}
void MidiEditorPanel::paint(juce::Graphics& g){
    g.setColour(bg);g.fillRect(roll);g.fillRect(ccLane);
    auto range=maestro::editorRanges[roleIndex()];const int count=range.high-range.low+1;float h=float(roll.getHeight())/count;
    g.setFont(juce::FontOptions(9.f));
    for(int p=range.high;p>=range.low;--p){float y=roll.getY()+(range.high-p)*h;g.setColour(blackKey(p)?juce::Colour(0xff1b2633):juce::Colour(0xff24303d));g.fillRect(float(keys.getX()),y,float(keys.getWidth()-2),h);g.setColour(line.withAlpha(.6f));g.drawHorizontalLine(int(y),float(roll.getX()),float(roll.getRight()));if(p%12==0){g.setColour(dim);g.drawText("C"+juce::String(p/12-1),keys.getX()+3,int(y)-1,keys.getWidth()-5,std::max(8,int(h)),juce::Justification::centredLeft);}}
    auto x=[&](int t){return roll.getX()+float(t-windowStart)*roll.getWidth()/std::max(1,windowEnd-windowStart);};
    {juce::Graphics::ScopedSaveState save(g);g.reduceClipRegion(roll);int step=std::max(gridTicks(),std::max(1,(windowEnd-windowStart)/180));for(int t=windowStart/step*step;t<windowEnd;t+=step){g.setColour(line.withAlpha(.45f));g.drawVerticalLine(int(x(t)),float(roll.getY()),float(roll.getBottom()));}
    for(size_t b=0;b+1<bars.size();++b)if(bars[b]>=windowStart&&bars[b]<windowEnd){g.setColour(gold.withAlpha(.45f));g.drawVerticalLine(int(x(bars[b])),float(roll.getY()),float(roll.getBottom()));}
    for(size_t r=0;r<tracks.size();++r)if(r!=roleIndex())for(auto item:tracks[r].notes){auto n=item.note;if(n.pitch<range.low||n.pitch>range.high||n.tick+n.duration<=windowStart||n.tick>=windowEnd)continue;g.setColour(dim.withAlpha(.12f));g.fillRect(noteBox(n));}
    const auto& notes=tracks[roleIndex()].notes;for(size_t i=0;i<notes.size();++i){auto n=notes[i].note;if(n.tick+n.duration<=windowStart||n.tick>=windowEnd)continue;bool sel=std::binary_search(selected.begin(),selected.end(),i);auto rect=noteBox(n);g.setColour(sel?gold:blue.withAlpha(.4f+.55f*n.velocity/127.f));g.fillRoundedRectangle(rect,1.8f);if(sel){g.setColour(juce::Colours::white);g.drawRoundedRectangle(rect,1.8f,1.f);}
        if(sel&&dragging){auto ghost=n;if(resizingNote)ghost.duration=std::max(1,ghost.duration+dragTick);else{ghost.tick+=dragTick;ghost.pitch+=dragPitch;}g.setColour(gold.withAlpha(.50f));g.fillRect(noteBox(ghost));}}
    }
    g.setColour(dim);g.setFont(juce::FontOptions(11.f));g.drawText("CC"+juce::String(maestro::editorControllers[laneIndex()]),keys.getX()+2,ccLane.getY(),44,24,juce::Justification::centredLeft);
    {juce::Graphics::ScopedSaveState save(g);g.reduceClipRegion(ccLane);const auto& points=ccPoints();juce::Path path;bool first=true;float previousY=0;for(auto c:points){float px=x(c.tick),py=ccLane.getBottom()-2.f-float(c.value)/127.f*(ccLane.getHeight()-4.f);if(first){path.startNewSubPath(px,py);first=false;}else{if(laneIndex()==3)path.lineTo(px,previousY);path.lineTo(px,py);}previousY=py;g.setColour(gold);g.fillEllipse(px-2,py-2,4,4);}g.setColour(gold);g.strokePath(path,juce::PathStrokeType(1.f));}
}
void MidiEditorPanel::mouseDown(const juce::MouseEvent& e){
    if(end<=0)return;grabKeyboardFocus();auto pt=e.getPosition();auto r=roleIndex();if(tracks[r].locked)return;
    if(ccLane.contains(pt)){ccDrag=true;ccErase=e.mods.isRightButtonDown();dragPoint=pt;return;}
    if(!roll.contains(pt))return;int i=hit(pt),t=snapped(tickAt(pt.x));int mode=tool.getSelectedId();
    if(mode==2){int duration=std::min(gridTicks()==1?ppq/4:gridTicks(),end-t);perform([&](auto& d){return d.insert(r,{t,std::max(1,duration),pitchAt(pt.y),int(velocity.getValue())});});return;}
    if(mode==3&&i>=0){perform([&](auto& d){return d.erase(r,{size_t(i)});});return;}
    if(mode==4&&i>=0){const auto& n=tracks[r].notes[size_t(i)].note;if(t<=n.tick||t>=n.tick+n.duration)t=tickAt(pt.x);perform([&](auto& d){return d.split(r,size_t(i),t);});return;}
    if(mode!=1)return;
    if(i<0){if(!e.mods.isShiftDown())selected.clear();updateControls();repaint();return;}
    auto idx=size_t(i);auto it=std::lower_bound(selected.begin(),selected.end(),idx);bool contains=it!=selected.end()&&*it==idx;
    if(e.mods.isShiftDown()){if(contains)selected.erase(it);else selected.insert(it,idx);}else if(!contains)selected={idx};
    updateControls();repaint();if(selected.empty()||!std::binary_search(selected.begin(),selected.end(),idx))return;
    auto b=noteBox(tracks[r].notes[idx].note);resizingNote=b.getWidth()>5.f&&pt.x>=b.getRight()-5.f;dragging=true;dragOrigin=pt;dragTick=0;dragPitch=0;
}
void MidiEditorPanel::mouseDrag(const juce::MouseEvent& e){
    if(ccDrag){dragPoint=e.getPosition();return;}if(!dragging)return;auto pt=e.getPosition();int delta=tickAt(pt.x)-tickAt(dragOrigin.x),g=gridTicks();dragTick=int(std::lround(double(delta)/g))*g;dragPitch=pitchAt(pt.y)-pitchAt(dragOrigin.y);repaint();
}
void MidiEditorPanel::mouseUp(const juce::MouseEvent& e){
    auto r=roleIndex();if(ccDrag){ccDrag=false;auto pt=e.getPosition();int tick=snapped(tickAt(pt.x));int value=std::clamp(int(std::lround(127.0*(ccLane.getBottom()-pt.y)/std::max(1,ccLane.getHeight()))),0,127);auto baseline=ccPoints();
        if(ccErase)perform([&](auto& d){return d.removeController(r,laneIndex(),tick,std::max(1,gridTicks()/2),baseline);},false);else perform([&](auto& d){return d.controller(r,laneIndex(),tick,value,baseline);},false);return;}
    if(!dragging)return;dragging=false;if(resizingNote&&dragTick)perform([&](auto& d){return d.resize(r,selected,dragTick);});else if(!resizingNote&&(dragTick||dragPitch))perform([&](auto& d){return d.move(r,selected,dragTick,dragPitch);});dragTick=dragPitch=0;repaint();
}
bool MidiEditorPanel::keyPressed(const juce::KeyPress& key){
    if(key.getKeyCode()==juce::KeyPress::deleteKey||key.getKeyCode()==juce::KeyPress::backspaceKey)return perform([&](auto& d){return d.erase(roleIndex(),selected);});
    if(key.getModifiers().isCommandDown()&&(key.getTextCharacter()=='a'||key.getTextCharacter()=='A')){selected.clear();for(size_t i=0;i<tracks[roleIndex()].notes.size();++i)selected.push_back(i);updateControls();repaint();return true;}
    if(key.getModifiers().isCommandDown()&&(key.getTextCharacter()=='z'||key.getTextCharacter()=='Z')){if(key.getModifiers().isShiftDown())return perform([](auto& d){return d.redo();});return perform([](auto& d){return d.undo();});}
    return false;
}
