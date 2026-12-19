#include "PerformancePanel.h"
#include <algorithm>
namespace {
const auto background=juce::Colour(0xff10151d),line=juce::Colour(0xff354453),copper=juce::Colour(0xffe7ad72),dim=juce::Colour(0xffa4b3c3),blue=juce::Colour(0xff83b5df);
}
PerformancePanel::PerformancePanel(MaestroProcessor& p):processor(p){
    for(auto* c:{&enabled,&modulation})addAndMakeVisible(*c);
    for(auto* c:{&profile,&role})addAndMakeVisible(*c);
    for(auto* b:{&apply,&reset})addAndMakeVisible(*b);
    apply.setColour(juce::TextButton::buttonColourId,copper);apply.setColour(juce::TextButton::textColourOffId,background);
    for(auto* l:{&dynLabel,&timingLabel,&phraseLabel,&seedLabel}){addAndMakeVisible(*l);l->setColour(juce::Label::textColourId,dim);l->setFont(juce::FontOptions(12.f));}
    for(auto* s:{&dynamics,&timing,&phrasing,&seed}){addAndMakeVisible(*s);s->setSliderStyle(juce::Slider::LinearHorizontal);s->setTextBoxStyle(juce::Slider::TextBoxRight,false,48,22);s->setRange(0,100,1);s->setTextValueSuffix("%");}
    seed.setRange(1,1000000,1);seed.setTextBoxStyle(juce::Slider::TextBoxRight,false,70,22);seed.setTextValueSuffix("");
    role.onChange=[this]{loadRole();repaint();};
    for(auto* s:{&dynamics,&timing,&phrasing})s->onValueChange=[this]{if(!updating)storeRole();};
    enabled.onClick=[this]{draft.enabled=enabled.getToggleState();};
    modulation.onClick=[this]{draft.modulation=modulation.getToggleState();};
    profile.onChange=[this]{if(!updating)draft.profile=maestro::PerformanceProfile(std::max(0,profile.getSelectedId()-1));};
    seed.onValueChange=[this]{if(!updating)draft.seed=uint32_t(seed.getValue());};
    apply.onClick=[this]{commit();};
    reset.onClick=[this]{draft=maestro::PerformanceSettings{};commit();};
    translate();loadRole();
}
juce::String PerformancePanel::tr(const char* fr,const char* en)const{return juce::String::fromUTF8(french?fr:en);}
size_t PerformancePanel::selectedRole()const{return size_t(std::clamp(role.getSelectedId()-1,0,int(maestro::roles.size())-1));}
void PerformancePanel::translate(){
    enabled.setButtonText(tr("Interprétation","Performance"));modulation.setButtonText(tr("CC1 automatique","Automatic CC1"));
    dynLabel.setText(tr("Dynamique","Dynamics"),juce::dontSendNotification);timingLabel.setText(tr("Micro-timing","Micro-timing"),juce::dontSendNotification);phraseLabel.setText(tr("Phrasé","Phrasing"),juce::dontSendNotification);seedLabel.setText(tr("Variation (seed)","Variation (seed)"),juce::dontSendNotification);
    apply.setButtonText(tr("Appliquer","Apply"));reset.setButtonText(tr("Réinitialiser","Reset"));
    profile.clear(juce::dontSendNotification);profile.addItem(tr("Intime","Intimate"),1);profile.addItem(tr("Cinématique","Cinematic"),2);profile.addItem(tr("Épique","Epic"),3);profile.setSelectedId(int(draft.profile)+1,juce::dontSendNotification);
    int current=role.getSelectedId();role.clear(juce::dontSendNotification);for(size_t r=0;r<maestro::roles.size();++r)role.addItem(tr(maestro::roles[r].french,maestro::roles[r].english),int(r)+1);role.setSelectedId(current>0?current:1,juce::dontSendNotification);
}
void PerformancePanel::loadRole(){
    updating=true;auto r=draft.role[selectedRole()];dynamics.setValue(r.dynamics,juce::dontSendNotification);timing.setValue(r.timing,juce::dontSendNotification);phrasing.setValue(r.phrasing,juce::dontSendNotification);updating=false;
}
void PerformancePanel::storeRole(){draft.role[selectedRole()]={int(dynamics.getValue()),int(timing.getValue()),int(phrasing.getValue())};}
void PerformancePanel::commit(){processor.configurePerformance(draft);if(changed)changed();else update(processor.snapshot());}
void PerformancePanel::update(const MaestroProcessor::Snapshot& v){
    draft=v.performance;end=maestro::endTick(v.piece);french=v.french;
    for(size_t r=0;r<maestro::roles.size();++r){cc11[r]=v.articulated[r].expression;cc1[r]=v.articulated[r].modulation;locked[r]=v.edits[r].locked;manual[r]=v.edits[r].ccEdited[0]||v.edits[r].ccEdited[2];}
    translate();enabled.setToggleState(draft.enabled,juce::dontSendNotification);modulation.setToggleState(draft.modulation,juce::dontSendNotification);seed.setValue(draft.seed,juce::dontSendNotification);loadRole();repaint();
}
void PerformancePanel::resized(){
    auto area=getLocalBounds().reduced(5);auto row=area.removeFromTop(31);
    enabled.setBounds(row.removeFromLeft(135).reduced(2,1));modulation.setBounds(row.removeFromLeft(145).reduced(2,1));profile.setBounds(row.removeFromLeft(125).reduced(2,2));
    row=area.removeFromTop(33);role.setBounds(row.removeFromLeft(135).reduced(2,2));apply.setBounds(row.removeFromRight(85).reduced(2,2));reset.setBounds(row.removeFromRight(100).reduced(2,2));
    auto pair=[&](juce::Rectangle<int> box,juce::Label& l,juce::Slider& s){l.setBounds(box.removeFromLeft(88));s.setBounds(box.reduced(3,1));};
    row=area.removeFromTop(29);auto left=row.removeFromLeft(row.getWidth()/2);pair(left,dynLabel,dynamics);pair(row,timingLabel,timing);
    row=area.removeFromTop(29);left=row.removeFromLeft(row.getWidth()/2);pair(left,phraseLabel,phrasing);pair(row,seedLabel,seed);
    plot=area.reduced(1,4);
}
void PerformancePanel::paint(juce::Graphics& g){
    auto r=plot;g.setColour(background);g.fillRoundedRectangle(r.toFloat(),5.f);
    auto legend=r.removeFromTop(24).reduced(7,0);g.setFont(juce::FontOptions(11.f));g.setColour(copper);g.drawText("CC11",legend.removeFromLeft(50),juce::Justification::centredLeft);g.setColour(blue);g.drawText("CC1",legend.removeFromLeft(47),juce::Justification::centredLeft);g.setColour(dim);g.drawFittedText(tr("Courbes appliquées • 0–127","Applied curves • 0–127"),legend,juce::Justification::centredLeft,1);
    if(end<=0)return;
    for(size_t i=0;i<cc11.size();++i){
        auto row=r.removeFromTop(r.getHeight()/int(cc11.size()-i));if(i==selectedRole()){g.setColour(copper.withAlpha(.10f));g.fillRect(row);}
        g.setColour(line);g.drawHorizontalLine(row.getY(),float(row.getX()),float(row.getRight()));
        auto label=row.removeFromLeft(105).reduced(5,1);g.setColour(dim);g.setFont(juce::FontOptions(11.f));
        auto name=tr(maestro::roles[i].french,maestro::roles[i].english);
        if(locked[i])name+=tr(" • Verrou"," • Lock");else if(manual[i])name+=tr(" • Manuel"," • Manual");
        g.drawFittedText(name,label,juce::Justification::centredLeft,2);
        auto draw=[&](const std::vector<maestro::ControllerPoint>& points,juce::Colour c){if(points.empty()||row.getHeight()<3)return;juce::Path path;
            auto x=[&](int t){return row.getX()+float(t)/end*std::max(1,row.getWidth()-2);};auto y=[&](int v){return row.getBottom()-2.f-float(v)/127.f*std::max(1,row.getHeight()-4);};
            path.startNewSubPath(x(points.front().tick),y(points.front().value));for(size_t j=1;j<points.size();++j)path.lineTo(x(points[j].tick),y(points[j].value));
            if(points.size()==1)path.lineTo(x(end),y(points.front().value));g.setColour(c);g.strokePath(path,juce::PathStrokeType(1.3f));};
        draw(cc11[i],copper);draw(cc1[i],blue);
    }
}
