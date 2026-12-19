#include "InstrumentPanel.h"
#include <algorithm>
namespace {const auto bg=juce::Colour(0xff10151d),line=juce::Colour(0xff354453),gold=juce::Colour(0xffe7ad72),dim=juce::Colour(0xffa4b3c3);}
InstrumentPanel::HostedWindow::HostedWindow(std::shared_ptr<juce::AudioPluginInstance> p,juce::AudioProcessorEditor* editor):DocumentWindow(p->getName(),bg,DocumentWindow::closeButton),plugin(std::move(p)){
    setUsingNativeTitleBar(true);setContentOwned(editor,true);setResizable(true,true);centreWithSize(std::max(320,editor->getWidth()),std::max(240,editor->getHeight()));setVisible(true);
}
InstrumentPanel::InstrumentPanel(MaestroProcessor& p):processor(p){
    for(auto* b:{&scan,&add,&stopScan,&retry,&load,&restore,&open,&remove,&play,&stop})addAndMakeVisible(*b);
    for(auto* c:{&role,&catalog,&channel})addAndMakeVisible(*c);
    addAndMakeVisible(search);addAndMakeVisible(gain);addAndMakeVisible(pan);addAndMakeVisible(mute);addAndMakeVisible(solo);addAndMakeVisible(status);addAndMakeVisible(slotStatus);
    for(auto* l:{&status,&slotStatus}){l->setColour(juce::Label::textColourId,dim);l->setFont(juce::FontOptions(11.f));}
    gain.setSliderStyle(juce::Slider::LinearHorizontal);gain.setRange(0,100,1);gain.setTextBoxStyle(juce::Slider::TextBoxRight,false,40,22);gain.setTextValueSuffix("%");
    pan.setSliderStyle(juce::Slider::LinearHorizontal);pan.setRange(-100,100,1);pan.setTextBoxStyle(juce::Slider::TextBoxRight,false,40,22);
    for(int i=1;i<=16;++i)channel.addItem("Ch "+juce::String(i),i);
    scan.onClick=[this]{processor.scanner.start();};stopScan.onClick=[this]{processor.scanner.cancel();};retry.onClick=[this]{if(processor.scanner.clearQuarantine())status.setText(tr("Quarantaine vidée — relancer le scan","Quarantine cleared — scan again"),juce::dontSendNotification);};
    add.onClick=[this]{if(chooser)return;chooser=std::make_unique<juce::FileChooser>(tr("Choisir un instrument VST3","Choose VST3 instrument"),juce::File(),"*.vst3");juce::Component::SafePointer<InstrumentPanel> safe(this);chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::canSelectDirectories,[safe](const juce::FileChooser& f){if(!safe)return;auto file=f.getResult();if(file!=juce::File())safe->processor.scanner.start(file);safe->chooser.reset();});};
    search.onTextChange=[this]{updateCatalog();};role.onChange=[this]{processor.rack->audition(selectedRole());updateSlot();};
    load.onClick=[this]{int i=catalog.getSelectedId()-1;if(i>=0&&i<int(shown.size())){auto r=selectedRole();windows[r].reset();processor.rack->load(r,shown[size_t(i)]);updateSlot();}};
    restore.onClick=[this]{windows[selectedRole()].reset();processor.rack->restore(selectedRole());updateSlot();};
    open.onClick=[this]{auto r=selectedRole();if(windows[r]){windows[r]->setVisible(true);windows[r]->toFront(true);return;}auto instance=processor.rack->instance(r);if(instance&&instance->hasEditor())if(auto* e=instance->createEditorIfNeeded())windows[r]=std::make_unique<HostedWindow>(instance,e);};
    remove.onClick=[this]{auto r=selectedRole();windows[r].reset();processor.rack->unload(r);updateSlot();};
    play.onClick=[this]{if(!processor.startPreview())slotStatus.setText(tr("Préécoute : charger un instrument et désactiver la synchro DAW","Preview: load an instrument and disable DAW sync"),juce::dontSendNotification);};stop.onClick=[this]{processor.rack->stop();};
    gain.onValueChange=[this]{applyMix();};pan.onValueChange=[this]{applyMix();};mute.onClick=[this]{applyMix();};solo.onClick=[this]{applyMix();};channel.onChange=[this]{applyMix();};
    translate();updateCatalog();updateSlot();startTimerHz(3);
}
InstrumentPanel::~InstrumentPanel(){stopTimer();chooser.reset();for(auto& w:windows)w.reset();}
juce::String InstrumentPanel::tr(const char* fr,const char* en)const{return juce::String::fromUTF8(french?fr:en);}
size_t InstrumentPanel::selectedRole()const{return size_t(std::clamp(role.getSelectedId()-1,0,int(maestro::roles.size())-1));}
void InstrumentPanel::updateLanguage(bool f){if(french!=f){french=f;translate();updateSlot();repaint();}}
void InstrumentPanel::translate(){
    scan.setButtonText(tr("Scanner","Scan"));add.setButtonText("+ VST3");stopScan.setButtonText(tr("Annuler","Cancel"));retry.setButtonText(tr("Réessayer","Retry skipped"));
    load.setButtonText(tr("Charger","Load"));restore.setButtonText(tr("Restaurer","Restore"));open.setButtonText(tr("Ouvrir","Open"));remove.setButtonText(tr("Retirer","Remove"));play.setButtonText(tr("Écouter","Preview"));stop.setButtonText(tr("Arrêt","Stop"));mute.setButtonText("M");solo.setButtonText("S");
    search.setTextToShowWhenEmpty(tr("Recherche instrument…","Search instrument…"),dim);
    int current=role.getSelectedId();role.clear(juce::dontSendNotification);for(size_t i=0;i<maestro::roles.size();++i)role.addItem(tr(maestro::roles[i].french,maestro::roles[i].english),int(i)+1);role.setSelectedId(current>0?current:1,juce::dontSendNotification);
}
void InstrumentPanel::updateCatalog(){
    juce::String keep;int old=catalog.getSelectedId()-1;if(old>=0&&old<int(shown.size()))keep=shown[size_t(old)].createIdentifierString();
    shown.clear();auto needle=search.getText();for(auto d:processor.scanner.catalogue())if((d.name+" "+d.manufacturerName+" "+d.category).containsIgnoreCase(needle)||needle.isEmpty())shown.push_back(d);
    std::sort(shown.begin(),shown.end(),[](auto a,auto b){return a.name.compareIgnoreCase(b.name)<0;});catalog.clear(juce::dontSendNotification);int selection=0;
    for(size_t i=0;i<shown.size();++i){auto d=shown[i];catalog.addItem(d.name+"  ["+d.pluginFormatName+"]",int(i)+1);if(d.createIdentifierString()==keep)selection=int(i)+1;}
    catalog.setTextWhenNothingSelected(tr("Instrument","Instrument"));catalog.setSelectedId(selection>0?selection:shown.empty()?0:1,juce::dontSendNotification);
}
void InstrumentPanel::applyMix(){processor.rack->mix(selectedRole(),float(gain.getValue()/100),float(pan.getValue()/100),mute.getToggleState(),solo.getToggleState(),std::max(1,channel.getSelectedId()));}
void InstrumentPanel::updateSlot(){
    info=processor.rack->info();auto r=selectedRole();auto s=info[r];gain.setValue(s.gain*100,juce::dontSendNotification);pan.setValue(s.pan*100,juce::dontSendNotification);mute.setToggleState(s.mute,juce::dontSendNotification);solo.setToggleState(s.solo,juce::dontSendNotification);channel.setSelectedId(s.channel,juce::dontSendNotification);
    slotStatus.setText(s.name+"   "+s.status,juce::dontSendNotification);load.setEnabled(!s.loading&&!shown.empty());restore.setEnabled(s.pending&&!s.loading);open.setEnabled(s.loaded);remove.setEnabled(s.loaded||s.pending||s.loading);
}
void InstrumentPanel::timerCallback(){
    bool busy=processor.scanner.isBusy();scan.setEnabled(!busy);add.setEnabled(!busy);retry.setEnabled(!busy);stopScan.setEnabled(busy);
    if(hadScan&&!busy)updateCatalog();hadScan=busy;auto text=processor.scanner.status();if(text.isNotEmpty())status.setText(text,juce::dontSendNotification);
    for(size_t r=0;r<windows.size();++r)if(windows[r]&&windows[r]->plugin!=processor.rack->instance(r))windows[r].reset();
    if(!isVisible())return;
    updateSlot();play.setEnabled(!processor.rack->isPlaying());stop.setEnabled(processor.rack->isPlaying());repaint();
}
void InstrumentPanel::resized(){
    auto area=getLocalBounds().reduced(3);auto row=area.removeFromTop(30);auto place=[&](juce::Component& c,int w){c.setBounds(row.removeFromLeft(w).reduced(2,2));};
    place(scan,84);place(add,78);place(stopScan,78);place(retry,94);place(play,78);place(stop,62);
    status.setBounds(area.removeFromTop(20));
    row=area.removeFromTop(30);place(role,109);place(search,126);catalog.setBounds(row.reduced(2,2));
    row=area.removeFromTop(30);place(load,82);place(restore,91);place(open,75);place(remove,75);place(channel,74);
    row=area.removeFromTop(30);place(gain,127);place(pan,127);place(mute,48);place(solo,48);
    slotStatus.setBounds(area.removeFromTop(22));table=area.reduced(2);
}
void InstrumentPanel::paint(juce::Graphics& g){
    auto r=table;g.setColour(bg);g.fillRoundedRectangle(r.toFloat(),5);auto legend=r.removeFromTop(21);g.setColour(dim);g.setFont(juce::FontOptions(11.f));g.drawText(tr("Famille / Instrument / Canal / V / Pan","Family / Instrument / Channel / Gain / Pan"),legend.reduced(8,0),juce::Justification::centredLeft);
    for(size_t i=0;i<info.size();++i){auto row=r.removeFromTop(r.getHeight()/int(info.size()-i));auto s=info[i];if(i==selectedRole()){g.setColour(gold.withAlpha(.12f));g.fillRect(row);}g.setColour(line);g.drawHorizontalLine(row.getY(),float(row.getX()),float(row.getRight()));g.setColour(s.loaded?gold:dim);g.setFont(juce::FontOptions(12.f));g.drawFittedText(tr(maestro::roles[i].french,maestro::roles[i].english),row.removeFromLeft(100).reduced(6,0),juce::Justification::centredLeft,1);auto mix=row.removeFromRight(112);g.drawFittedText("Ch "+juce::String(s.channel)+" • "+juce::String(int(s.gain*100))+"%"+(s.mute?" M":"")+(s.solo?" S":""),mix,juce::Justification::centredRight,1);g.drawFittedText(s.name.isEmpty()?tr("Aucun instrument","No instrument"):s.name+(s.pending?"  •  "+tr("À restaurer","Pending"):""),row.reduced(5,0),juce::Justification::centredLeft,1);}
}
