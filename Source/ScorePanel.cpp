#include "ScorePanel.h"
#include <algorithm>
#include <cmath>
namespace {
const auto background=juce::Colour(0xff10151d),line=juce::Colour(0xff354453),copper=juce::Colour(0xffe7ad72),dim=juce::Colour(0xffa4b3c3);
}
ScorePanel::ScorePanel(MaestroProcessor& p):processor(p){
    for(auto* c:{&role,&section})addAndMakeVisible(*c);
    for(auto* b:{&midi,&xml,&previous,&next})addAndMakeVisible(*b);
    addAndMakeVisible(drag);addAndMakeVisible(program);
    for(auto* s:{&first,&last}){addAndMakeVisible(*s);s->setSliderStyle(juce::Slider::LinearHorizontal);s->setRange(1,2,1);s->setTextBoxStyle(juce::Slider::TextBoxRight,false,48,22);}
    for(auto* l:{&firstLabel,&lastLabel,&barLabel,&status}){addAndMakeVisible(*l);l->setColour(juce::Label::textColourId,dim);l->setFont(juce::FontOptions(12.f));}
    midi.onClick=[this]{choose(false);};xml.onClick=[this]{choose(true);};drag.drag=[this]{dragFile();};section.onChange=[this]{chooseSection();};role.onChange=[this]{repaint();};
    first.onValueChange=[this]{if(first.getValue()>last.getValue())last.setValue(first.getValue(),juce::dontSendNotification);section.setSelectedId(0,juce::dontSendNotification);shownBar=int(first.getValue());updateRange();};
    last.onValueChange=[this]{if(last.getValue()<first.getValue())first.setValue(last.getValue(),juce::dontSendNotification);section.setSelectedId(0,juce::dontSendNotification);updateRange();};
    previous.onClick=[this]{--shownBar;updateRange();};next.onClick=[this]{++shownBar;updateRange();};translate();
}
juce::String ScorePanel::tr(const char* fr,const char* en)const{return juce::String::fromUTF8(french?fr:en);}
void ScorePanel::translate(){
    int r=role.getSelectedId();role.clear(juce::dontSendNotification);role.addItem(tr("Tous les pupitres","All families"),1);for(size_t i=0;i<maestro::roles.size();++i)role.addItem(tr(maestro::roles[i].french,maestro::roles[i].english),int(i)+2);role.setSelectedId(r?r:1,juce::dontSendNotification);
    int sec=section.getSelectedId();section.clear(juce::dontSendNotification);section.addItem(tr("Toute la composition","Whole composition"),1);
    for(size_t i=0;i<sections.size();++i){auto label=tr("Section ","Section ")+juce::String(sectionLabels[i]+1)+"  •  "+juce::String(sections[i].firstBar)+"–"+juce::String(sections[i].lastBar);section.addItem(label,int(i)+2);}
    section.setTextWhenNothingSelected(tr("Mesures choisies","Selected bars"));section.setSelectedId(sec,juce::dontSendNotification);
    midi.setButtonText(tr("Exporter MIDI","Export MIDI"));xml.setButtonText("MusicXML");drag.setButtonText(tr("Glisser MIDI","Drag MIDI"));program.setButtonText(tr("Programmes GM","GM programs"));previous.setButtonText("<");next.setButtonText(">");
    firstLabel.setText(tr("Début","First"),juce::dontSendNotification);lastLabel.setText(tr("Fin","Last"),juce::dontSendNotification);
}
void ScorePanel::update(const MaestroProcessor::Snapshot& v){
    auto newGrid=maestro::barGrid(v.piece);bool reset=sourceName!=v.name||newGrid!=grid||end!=maestro::endTick(v.piece);sourceName=v.name;grid=std::move(newGrid);end=maestro::endTick(v.piece);ppq=v.piece.ppq;notes=v.arrangement;french=v.french;sections.clear();sectionLabels.clear();
    if(grid.size()>1)for(auto s:v.analysis.sections){if(s.end<=s.start)continue;int a=int(std::upper_bound(grid.begin(),grid.end(),s.start)-grid.begin());int b=int(std::lower_bound(grid.begin(),grid.end(),s.end)-grid.begin());a=std::clamp(a,1,int(grid.size())-1);b=std::clamp(b,a,int(grid.size())-1);sections.push_back({a,b});sectionLabels.push_back(s.label);}
    int count=std::max(1,int(grid.size())-1);int oldFirst=int(first.getValue()),oldLast=int(last.getValue());first.setRange(1,std::max(2,count),1);last.setRange(1,std::max(2,count),1);
    first.setEnabled(count>1);last.setEnabled(count>1);first.setValue(reset?1:std::clamp(oldFirst,1,count),juce::dontSendNotification);last.setValue(reset?count:std::clamp(oldLast,int(first.getValue()),count),juce::dontSendNotification);
    if(reset){shownBar=1;section.setSelectedId(1,juce::dontSendNotification);}
    translate();if(reset)section.setSelectedId(1,juce::dontSendNotification);updateRange();
}
void ScorePanel::chooseSection(){int i=section.getSelectedId();if(i<=0)return;auto s=i==1?maestro::ExportRange{1,std::max(1,int(grid.size())-1)}:sections[size_t(i-2)];first.setValue(s.firstBar,juce::dontSendNotification);last.setValue(s.lastBar,juce::dontSendNotification);shownBar=s.firstBar;updateRange();}
maestro::ExportOptions ScorePanel::options()const{return {std::clamp(role.getSelectedId()-2,-1,int(maestro::roles.size())-1),{int(first.getValue()),int(last.getValue())},program.getToggleState()};}
void ScorePanel::updateRange(){shownBar=std::clamp(shownBar,int(first.getValue()),int(last.getValue()));barLabel.setText(tr("Mesure ","Bar ")+juce::String(shownBar),juce::dontSendNotification);previous.setEnabled(shownBar>first.getValue());next.setEnabled(shownBar<last.getValue());bool ready=grid.size()>1;midi.setEnabled(ready);xml.setEnabled(ready);drag.setEnabled(ready);repaint();}
void ScorePanel::choose(bool notation){
    if(chooser)return;auto opts=options();auto suffix=notation?".musicxml":".mid";auto name=juce::String("Liberty-Maestro")+(opts.role<0?juce::String("-Orchestra"):juce::String("-")+juce::String(maestro::roles[size_t(opts.role)].english))+suffix;
    chooser=std::make_unique<juce::FileChooser>(notation?"MusicXML":tr("Exporter MIDI","Export MIDI"),juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(name),notation?"*.musicxml":"*.mid");
    juce::Component::SafePointer<ScorePanel> safe(this);chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe,opts,notation](const juce::FileChooser& f){if(!safe)return;auto file=f.getResult();if(file!=juce::File()){file=file.withFileExtension(notation?".musicxml":".mid");bool ok=notation?safe->processor.exportScore(file,opts):safe->processor.exportMidi(file,opts);safe->status.setText(ok?safe->tr("Export enregistré","Export saved"):safe->tr("Échec de l’export","Export failed"),juce::dontSendNotification);}safe->chooser.reset();});
}
void ScorePanel::dragFile(){
    auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Liberty-Maestro-Drag");if(!dir.createDirectory().wasOk())return;
    // Keep copies available for hosts that import after the native drag returns.
    for(auto f:dir.findChildFiles(juce::File::findFiles,false,"Maestro-*.mid"))if(juce::Time::getCurrentTime().toMilliseconds()-f.getLastModificationTime().toMilliseconds()>7LL*24*60*60*1000)f.deleteFile();
    auto opts=options();auto name=juce::String("Maestro-")+(opts.role<0?juce::String("Orchestra"):juce::String(maestro::roles[size_t(opts.role)].english));auto file=dir.getNonexistentChildFile(name,".mid",false);
    if(!processor.exportMidi(file,opts)){status.setText(tr("Échec de la création MIDI","MIDI creation failed"),juce::dontSendNotification);return;}
    bool ok=juce::DragAndDropContainer::performExternalDragDropOfFiles(juce::StringArray{file.getFullPathName()},false,&drag);
    status.setText(ok?tr("Glisser vers une piste du DAW","Drag onto a DAW track"):tr("Glisser indisponible : utiliser Exporter MIDI","Drag unavailable: use Export MIDI"),juce::dontSendNotification);
}
void ScorePanel::resized(){
    auto a=getLocalBounds().reduced(5);auto row=a.removeFromTop(31);role.setBounds(row.removeFromLeft(135).reduced(2,2));section.setBounds(row.removeFromLeft(175).reduced(2,2));program.setBounds(row.reduced(2,1));
    row=a.removeFromTop(31);auto left=row.removeFromLeft(row.getWidth()/2);firstLabel.setBounds(left.removeFromLeft(53));first.setBounds(left.reduced(2,1));lastLabel.setBounds(row.removeFromLeft(45));last.setBounds(row.reduced(2,1));
    row=a.removeFromTop(33);midi.setBounds(row.removeFromLeft(108).reduced(2,2));xml.setBounds(row.removeFromLeft(95).reduced(2,2));drag.setBounds(row.removeFromLeft(112).reduced(2,2));
    status.setBounds(a.removeFromTop(23));row=a.removeFromTop(27);previous.setBounds(row.removeFromLeft(32).reduced(1));next.setBounds(row.removeFromLeft(32).reduced(1));barLabel.setBounds(row.reduced(6,1));plot=a.reduced(0,3);
}
void ScorePanel::paint(juce::Graphics& g){
    auto r=plot;g.setColour(background);g.fillRoundedRectangle(r.toFloat(),5);if(grid.size()<2||shownBar<1||shownBar>=int(grid.size()))return;
    int start=grid[size_t(shownBar-1)],stop=std::min(end,grid[size_t(shownBar)]);if(stop<=start)return;
    const int selected=options().role;int remaining=selected<0?int(maestro::roles.size()):1;
    for(size_t i=0;i<maestro::roles.size();++i){if(selected>=0&&selected!=int(i))continue;
        auto row=r.removeFromTop(r.getHeight()/remaining--);auto label=row.removeFromLeft(93).reduced(3);g.setColour(dim);g.setFont(juce::FontOptions(11.f));g.drawFittedText(tr(maestro::roles[i].french,maestro::roles[i].english),label,juce::Justification::centredLeft,1);
        auto staff=row.reduced(9,1);if(staff.getWidth()<8)continue;float center=float(staff.getCentreY());float spacing=std::clamp(float(staff.getHeight())/9.f,3.f,10.f);float middle=center;int bottom=(i==4||i==5)?25:37; // G2 / E4 (MIDI diatonic index)
        g.setColour(line);for(int l=0;l<5;++l){float y=middle+(2-l)*spacing;g.drawHorizontalLine(int(y),float(staff.getX()),float(staff.getRight()));}
        g.setColour(dim);g.drawText((i==4||i==5)?"F":"G",staff.removeFromLeft(16),juce::Justification::centredLeft);g.setColour(line);g.drawVerticalLine(staff.getRight()-1,middle-2*spacing,middle+2*spacing);
        auto clip=staff.expanded(0,int(spacing));juce::Graphics::ScopedSaveState saved(g);g.reduceClipRegion(row);
        for(auto n:notes[i]){if(n.tick>=stop||n.tick+n.duration<=start)continue;auto p=maestro::staffPitch(n.pitch);int degree=p.diatonic-bottom;float x=staff.getX()+5.f+float(std::max(start,n.tick)-start)/(stop-start)*std::max(1.f,float(staff.getWidth()-15));float y=middle+(2.f-degree*.5f)*spacing;
            // Keep highly extended pitches inside the lane; octave detail remains in MusicXML.
            y=std::clamp(y,float(clip.getY()+3),float(clip.getBottom()-3));
            g.setColour(copper);for(int d=-2;d>=degree;d-=2){float yy=middle+(2.f-d*.5f)*spacing;if(yy>row.getBottom()-2)break;g.drawLine(x-6,yy,x+6,yy,1.f);}for(int d=10;d<=degree;d+=2){float yy=middle+(2.f-d*.5f)*spacing;if(yy<row.getY()+2)break;g.drawLine(x-6,yy,x+6,yy,1.f);}
            juce::Rectangle<float> head(x-4,y-2.8f,8.f,5.6f);if(n.duration>=2*ppq)g.drawEllipse(head,1.3f);else g.fillEllipse(head);if(n.duration<4*ppq){float stem=std::min(16.f,spacing*3);g.drawLine(x+3,y,x+3,std::max(float(row.getY()+1),y-stem),1.f);}
            if(p.sharp){g.setFont(juce::FontOptions(10.f));g.drawText("#",int(x)-13,int(y)-7,9,13,juce::Justification::centred);}
            if(n.tick<start)g.drawLine(x-8,y+3,x-3,y+3,1.f);
        }
    }
}
