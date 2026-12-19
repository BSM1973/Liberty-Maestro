#include "DawPanel.h"
#include <cmath>
#include <algorithm>
namespace {
const auto background=juce::Colour(0xff10151d),line=juce::Colour(0xff354453),copper=juce::Colour(0xffe7ad72),dim=juce::Colour(0xffa4b3c3);
}
DawPanel::DawPanel(MaestroProcessor& p):processor(p){
    addAndMakeVisible(destination);addAndMakeVisible(origin);addAndMakeVisible(chase);addAndMakeVisible(capture);addAndMakeVisible(apply);
    for(auto* l:{&routeLabel,&originLabel,&transport,&status,&help}){addAndMakeVisible(*l);l->setColour(juce::Label::textColourId,dim);l->setFont(juce::FontOptions(12.f));}
    origin.setInputRestrictions(16,"0123456789.-");apply.setColour(juce::TextButton::buttonColourId,copper);apply.setColour(juce::TextButton::textColourOffId,background);
    apply.onClick=[this]{commit();};
    capture.onClick=[this]{auto h=processor.dawStatus();if(h.valid)origin.setText(juce::String(h.ppq,6),false);};
    translate();origin.setText("0",false);startTimerHz(5);
}
juce::String DawPanel::tr(const char* fr,const char* en)const{return juce::String::fromUTF8(french?fr:en);}
void DawPanel::translate(){
    routeLabel.setText(tr("Destination","Destination"),juce::dontSendNotification);originLabel.setText(tr("Départ (PPQ)","Start (PPQ)"),juce::dontSendNotification);
    destination.clear(juce::dontSendNotification);destination.addItem(tr("Désactivé / préécoute","Off / preview"),1);destination.addItem(tr("Rack interne","Internal rack"),2);destination.addItem(tr("MIDI vers DAW","MIDI to DAW"),3);destination.addItem(tr("Rack + MIDI DAW","Rack + DAW MIDI"),4);destination.setSelectedId(int(cfg.route)+1,juce::dontSendNotification);
    chase.setButtonText(tr("Reprise des notes et CC","Chase notes and CC"));capture.setButtonText(tr("Position DAW","DAW position"));apply.setButtonText(tr("Appliquer","Apply"));
    help.setText(tr("Le DAW fournit le tempo et la position. La mesure 1 commence à PPQ 0.","The DAW supplies tempo and position. Bar 1 starts at PPQ 0."),juce::dontSendNotification);
}
void DawPanel::update(const MaestroProcessor::Snapshot& v){french=v.french;cfg=v.daw;translate();origin.setText(juce::String(cfg.origin,6),false);chase.setToggleState(cfg.chase,juce::dontSendNotification);timerCallback();repaint();}
void DawPanel::commit(){
    cfg.route=maestro::DawRoute(std::max(0,destination.getSelectedId()-1));cfg.origin=origin.getText().getDoubleValue();cfg.chase=chase.getToggleState();processor.configureDaw(cfg);if(changed)changed();else update(processor.snapshot());
}
void DawPanel::timerCallback(){
    if(!isVisible())return;auto h=processor.dawStatus();capture.setEnabled(h.valid);
    transport.setText(!h.valid?tr("Transport DAW indisponible","DAW transport unavailable"):tr(h.playing?"Lecture":"Arrêt",h.playing?"Playing":"Stopped")+"  •  "+juce::String(h.bpm,1)+" BPM  •  PPQ "+juce::String(h.ppq,3)+(h.looping?tr("  •  Boucle","  •  Loop"):juce::String()),juce::dontSendNotification);
    status.setText(h.overflow?tr("Densité MIDI excessive : notes relâchées","Excess MIDI density: notes released"):cfg.route==maestro::DawRoute::Off?tr("Préécoute libre","Free preview"):tr("Synchronisation armée","Sync armed"),juce::dontSendNotification);
}
void DawPanel::resized(){
    auto area=getLocalBounds().reduced(5);auto row=area.removeFromTop(34);routeLabel.setBounds(row.removeFromLeft(100));destination.setBounds(row.removeFromLeft(190).reduced(2,2));apply.setBounds(row.removeFromRight(85).reduced(2,2));
    row=area.removeFromTop(33);originLabel.setBounds(row.removeFromLeft(100));origin.setBounds(row.removeFromLeft(100).reduced(2,3));capture.setBounds(row.removeFromLeft(120).reduced(2,2));
    row=area.removeFromTop(30);chase.setBounds(row.removeFromLeft(250));transport.setBounds(area.removeFromTop(25));status.setBounds(area.removeFromTop(23));help.setBounds(area.removeFromTop(26));table=area.reduced(0,4);
}
void DawPanel::paint(juce::Graphics& g){
    auto r=table;g.setColour(background);g.fillRoundedRectangle(r.toFloat(),5);auto header=r.removeFromTop(22);g.setColour(dim);g.setFont(juce::FontOptions(12.f));g.drawText(tr("Pupitre","Family"),header.removeFromLeft(125).reduced(7,0),juce::Justification::centredLeft);g.drawText(tr("Canal MIDI externe","External MIDI channel"),header.reduced(6,0),juce::Justification::centredLeft);
    for(size_t i=0;i<maestro::roles.size();++i){auto row=r.removeFromTop(r.getHeight()/int(maestro::roles.size()-i));g.setColour(line);g.drawHorizontalLine(row.getY(),float(row.getX()),float(row.getRight()));g.setColour(copper);g.drawFittedText(tr(maestro::roles[i].french,maestro::roles[i].english),row.removeFromLeft(125).reduced(7,0),juce::Justification::centredLeft,1);g.setColour(dim);g.drawText(juce::String(maestro::roles[i].channel),row.reduced(6,0),juce::Justification::centredLeft);}
}
