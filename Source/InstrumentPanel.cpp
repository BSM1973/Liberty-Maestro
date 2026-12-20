#include "InstrumentPanel.h"
#include <algorithm>
#include <cmath>
namespace {const auto bg=juce::Colour(0xff10151d),line=juce::Colour(0xff354453),gold=juce::Colour(0xffe7ad72),dim=juce::Colour(0xffa4b3c3);
juce::Rectangle<int> box(maestro::ui::Rect r){return {r.x,r.y,r.w,r.h};}}
InstrumentPanel::HostedWindow::HostedWindow(std::shared_ptr<juce::AudioPluginInstance> p,juce::AudioProcessorEditor* editor):DocumentWindow(p->getName(),bg,DocumentWindow::closeButton),plugin(std::move(p)){
    setUsingNativeTitleBar(true);setContentOwned(editor,true);setResizable(true,true);centreWithSize(std::max(320,editor->getWidth()),std::max(240,editor->getHeight()));setVisible(true);
}
InstrumentPanel::InstrumentPanel(MaestroProcessor& p):processor(p){
    for(auto* b:{&scan,&add,&stopScan,&retry,&report,&load,&restore,&open,&remove,&play,&stop})addAndMakeVisible(*b);
    for(size_t i=0;i<rowMute.size();++i){addAndMakeVisible(rowMute[i]);addAndMakeVisible(rowSolo[i]);rowMute[i].setButtonText("M");rowSolo[i].setButtonText("S");rowMute[i].setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xffe6a16c));rowSolo[i].setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff83c8ad));rowMute[i].onClick=[this,i]{rowMix(i,false);};rowSolo[i].onClick=[this,i]{rowMix(i,true);};}
    for(auto* c:{&role,&catalog,&channel,&kindFilter,&formatFilter})addAndMakeVisible(*c);
    addAndMakeVisible(search);addAndMakeVisible(gain);addAndMakeVisible(pan);addAndMakeVisible(mute);addAndMakeVisible(solo);addAndMakeVisible(status);addAndMakeVisible(slotStatus);
    for(auto* l:{&status,&slotStatus}){l->setColour(juce::Label::textColourId,dim);l->setFont(juce::FontOptions(11.f));}
    gain.setSliderStyle(juce::Slider::LinearHorizontal);gain.setRange(0,100,1);gain.setTextBoxStyle(juce::Slider::TextBoxRight,false,40,22);gain.setTextValueSuffix("%");
    pan.setSliderStyle(juce::Slider::LinearHorizontal);pan.setRange(-100,100,1);pan.setTextBoxStyle(juce::Slider::TextBoxRight,false,40,22);
    for(int i=1;i<=16;++i)channel.addItem("Ch "+juce::String(i),i);
    scan.onClick=[this]{processor.scanner.start();};stopScan.onClick=[this]{processor.scanner.cancel();};retry.onClick=[this]{if(processor.scanner.clearQuarantine())processor.scanner.start();};
    report.onClick=[this]{auto f=processor.scanner.reportFile();if(f.existsAsFile())f.startAsProcess();};
    add.onClick=[this]{if(chooser)return;chooser=std::make_unique<juce::FileChooser>(tr("Choisir un plugin ou dossier","Choose a plugin or folder"),juce::File(),"*.vst3;*.component");juce::Component::SafePointer<InstrumentPanel> safe(this);chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::canSelectDirectories,[safe](const juce::FileChooser& f){if(!safe)return;auto file=f.getResult();if(file!=juce::File())safe->processor.scanner.start(file);safe->chooser.reset();});};
    search.onTextChange=[this]{updateCatalog();};kindFilter.onChange=[this]{updateCatalog();};formatFilter.onChange=[this]{updateCatalog();};catalog.onChange=[this]{updateSlot();};role.onChange=[this]{processor.rack->audition(selectedRole());updateSlot();};
    load.onClick=[this]{int i=catalog.getSelectedId()-1;if(i>=0&&i<int(shown.size())&&shown[size_t(i)].isInstrument){auto r=selectedRole();windows[r].reset();processor.rack->load(r,shown[size_t(i)]);updateSlot();}};
    restore.onClick=[this]{windows[selectedRole()].reset();processor.rack->restore(selectedRole());updateSlot();};
    open.onClick=[this]{openSelected();};
    remove.onClick=[this]{auto r=selectedRole();windows[r].reset();processor.rack->unload(r);updateSlot();};
    play.onClick=[this]{if(!processor.startPreview())slotStatus.setText(tr("Préécoute : charger un instrument et désactiver la synchro DAW","Preview: load an instrument and disable DAW sync"),juce::dontSendNotification);};stop.onClick=[this]{processor.rack->stop();};
    gain.onValueChange=[this]{applyMix();};pan.onValueChange=[this]{applyMix();};mute.onClick=[this]{applyMix();};solo.onClick=[this]{applyMix();};channel.onChange=[this]{applyMix();};
    translate();updateCatalog();updateSlot();startTimerHz(3);
}
InstrumentPanel::~InstrumentPanel(){stopTimer();chooser.reset();for(auto& w:windows)w.reset();}
juce::String InstrumentPanel::tr(const char* fr,const char* en)const{return juce::String::fromUTF8(french?fr:en);}
juce::String InstrumentPanel::localizedStatus(juce::String text)const{
    const char* pairs[][2]={{"Loading","Chargement"},{"Ready","Prêt"},{"Render error","Erreur audio"},{"Load failed","Échec"},{"Quarantined","En quarantaine"},{"State too large","État trop volumineux"},{"Restore required","Restaurer"},{"Listing","Inventaire"},{"Scan failed","Analyse échouée"},{"Scanner helper missing","Scanner absent"},{"Scan finished","Terminé"},{"Cancelled","Annulé"}};
    for(const auto& pair:pairs){
        auto prefix=juce::String::fromUTF8(pair[0])+" / "+juce::String::fromUTF8(pair[1]);
        if(text.startsWith(prefix)){text=tr(pair[1],pair[0])+text.substring(prefix.length());if(french)text=text.replace(" candidates",tr(" détectés"," candidates")).replace(" effects",tr(" effets"," effects")).replace(" failed",tr(" échecs"," failed")).replace(" blocked",tr(" bloqués"," blocked")).replace(" without metadata",tr(" sans description"," without metadata")).replace(" inventory errors",tr(" erreurs inventaire"," inventory errors")).replace(" quarantined",tr(" en quarantaine"," quarantined")).replace(" skipped",tr(" ignorés"," skipped"));return text;}
    }
    if(text=="Unsupported: MIDI instrument, mono/stereo output required")return tr("Instrument MIDI avec sortie mono/stéréo requis","Unsupported: MIDI instrument, mono/stereo output required");
    if(text=="Unsupported saved bus layout")return tr("Configuration de bus enregistrée incompatible","Unsupported saved bus layout");
    return text;
}
size_t InstrumentPanel::selectedRole()const{return size_t(std::clamp(role.getSelectedId()-1,0,int(maestro::roles.size())-1));}
void InstrumentPanel::updateLanguage(bool f){if(french!=f){french=f;translate();updateCatalog();updateSlot();repaint();}}
void InstrumentPanel::translate(){
    scan.setButtonText(tr("Scanner","Scan"));add.setButtonText(tr("+ Plugin","+ Plugin"));report.setButtonText(tr("Rapport","Report"));stopScan.setButtonText(tr("Annuler","Cancel"));retry.setButtonText(tr("Réessayer","Retry blocked"));retry.setTooltip(tr("Relancer les plugins en quarantaine du scanner","Retry scanner quarantine"));
    load.setButtonText(tr("Charger","Load"));restore.setButtonText(tr("Restaurer","Restore"));open.setButtonText(tr("Ouvrir","Open"));remove.setButtonText(tr("Retirer","Remove"));play.setButtonText(tr("Écouter","Preview"));stop.setButtonText(tr("Arrêt","Stop"));mute.setButtonText("M");solo.setButtonText("S");
    for(size_t i=0;i<rowMute.size();++i){rowMute[i].setTooltip(tr("Muet","Mute"));rowSolo[i].setTooltip("Solo");}
    search.setTextToShowWhenEmpty(tr("Nom / fabricant…","Name / manufacturer…"),dim);
    const int kind=kindFilter.getSelectedId(),format=formatFilter.getSelectedId();
    kindFilter.clear(juce::dontSendNotification);kindFilter.addItem(tr("Instruments","Instruments"),1);kindFilter.addItem(tr("Tous types","All types"),2);kindFilter.addItem(tr("Effets","Effects"),3);kindFilter.setSelectedId(kind?kind:1,juce::dontSendNotification);
    formatFilter.clear(juce::dontSendNotification);formatFilter.addItem(tr("Formats","Formats"),1);formatFilter.addItem("VST3",2);
#if JUCE_MAC
    formatFilter.addItem("AU",3);
#endif
    formatFilter.setSelectedId(format?format:1,juce::dontSendNotification);
    int current=role.getSelectedId();role.clear(juce::dontSendNotification);for(size_t i=0;i<maestro::roles.size();++i)role.addItem(tr(maestro::roles[i].french,maestro::roles[i].english),int(i)+1);role.setSelectedId(current>0?current:1,juce::dontSendNotification);
}
void InstrumentPanel::updateCatalog(){
    juce::String keep;int old=catalog.getSelectedId()-1;if(old>=0&&old<int(shown.size()))keep=shown[size_t(old)].createIdentifierString();
    shown.clear();auto needle=search.getText().trim();auto all=processor.scanner.catalogue();lastCatalogSize=all.size();
    for(auto d:all){
        const int kind=kindFilter.getSelectedId(),format=formatFilter.getSelectedId();
        if((kind==1&&!d.isInstrument)||(kind==3&&d.isInstrument)||(format==2&&d.pluginFormatName!="VST3")||(format==3&&d.pluginFormatName!="AudioUnit"))continue;
        if(needle.isEmpty()||(d.name+" "+d.manufacturerName+" "+d.category).containsIgnoreCase(needle))shown.push_back(d);
    }
    std::sort(shown.begin(),shown.end(),[](auto a,auto b){return a.name.compareIgnoreCase(b.name)<0;});catalog.clear(juce::dontSendNotification);int selection=0;
    for(size_t i=0;i<shown.size();++i){auto d=shown[i];catalog.addItem(d.name+"  ["+(d.pluginFormatName=="AudioUnit"?juce::String("AU"):d.pluginFormatName)+"]"+(d.isInstrument?juce::String():tr(" - effet"," - effect")),int(i)+1);if(d.createIdentifierString()==keep)selection=int(i)+1;}
    catalog.setTextWhenNothingSelected(tr("Aucun résultat","No results"));catalog.setSelectedId(selection>0?selection:shown.empty()?0:1,juce::dontSendNotification);updateSlot();
}
void InstrumentPanel::applyMix(){processor.rack->mix(selectedRole(),float(gain.getValue()/100),float(pan.getValue()/100),mute.getToggleState(),solo.getToggleState(),std::max(1,channel.getSelectedId()));}
void InstrumentPanel::updateSlot(){
    info=processor.rack->info();auto r=selectedRole();auto s=info[r];gain.setValue(s.gain*100,juce::dontSendNotification);pan.setValue(s.pan*100,juce::dontSendNotification);mute.setToggleState(s.mute,juce::dontSendNotification);solo.setToggleState(s.solo,juce::dontSendNotification);channel.setSelectedId(s.channel,juce::dontSendNotification);
    for(size_t i=0;i<info.size();++i){rowMute[i].setToggleState(info[i].mute,juce::dontSendNotification);rowSolo[i].setToggleState(info[i].solo,juce::dontSendNotification);}
    slotStatus.setText(s.name+"   "+localizedStatus(s.status),juce::dontSendNotification);int i=catalog.getSelectedId()-1;const bool isInstrument=i>=0&&i<int(shown.size())&&shown[size_t(i)].isInstrument;load.setEnabled(!s.loading&&isInstrument);load.setTooltip(isInstrument?tr("Charger cet instrument MIDI","Load MIDI instrument"):tr("Le rack charge des instruments MIDI, pas des effets audio","Rack loads MIDI instruments, not audio effects"));restore.setEnabled(s.pending&&!s.loading);open.setEnabled(s.loaded);remove.setEnabled(s.loaded||s.pending||s.loading);
}
void InstrumentPanel::timerCallback(){
    bool busy=processor.scanner.isBusy();scan.setEnabled(!busy);add.setEnabled(!busy);retry.setEnabled(!busy);stopScan.setEnabled(busy);
    report.setEnabled(processor.scanner.reportFile().existsAsFile());if((hadScan&&!busy)||(!busy&&lastCatalogSize!=processor.scanner.catalogueSize()))updateCatalog();hadScan=busy;auto text=processor.scanner.status();if(text.isNotEmpty()){auto localized=localizedStatus(text);status.setText(localized,juce::dontSendNotification);status.setTooltip(localized);}
    for(size_t r=0;r<windows.size();++r)if(windows[r]&&windows[r]->plugin!=processor.rack->instance(r))windows[r].reset();
    if(!isVisible())return;
    updateSlot();play.setEnabled(!processor.rack->isPlaying());stop.setEnabled(processor.rack->isPlaying());repaint();
}
void InstrumentPanel::openSelected(){auto r=selectedRole();auto instance=processor.rack->instance(r);if(windows[r]&&windows[r]->plugin!=instance)windows[r].reset();if(windows[r]){windows[r]->setVisible(true);windows[r]->toFront(true);return;}if(instance&&instance->hasEditor())if(auto* e=instance->createEditorIfNeeded())windows[r]=std::make_unique<HostedWindow>(instance,e);}
void InstrumentPanel::rowMix(size_t r,bool s){
    auto current=processor.rack->info()[r];processor.rack->mix(r,current.gain,current.pan,s?current.mute:!current.mute,s?!current.solo:current.solo,current.channel);updateSlot();repaint();
}
void InstrumentPanel::mouseDown(const juce::MouseEvent& e){for(size_t i=0;i<layout.rows.size();++i)if(box(layout.rows[i]).contains(e.getPosition())){role.setSelectedId(int(i)+1,juce::sendNotificationSync);repaint();return;}}
void InstrumentPanel::mouseDoubleClick(const juce::MouseEvent& e){for(size_t i=0;i<layout.rows.size();++i)if(box(layout.rows[i]).contains(e.getPosition())){role.setSelectedId(int(i)+1,juce::sendNotificationSync);openSelected();return;}}
void InstrumentPanel::resized(){
    layout=maestro::ui::rackLayout(getWidth(),getHeight());auto row=box(layout.header);
    auto place=[&](juce::Component& c,int w){c.setBounds(row.removeFromLeft(w).reduced(2,2));};
    place(scan,90);place(add,88);place(stopScan,85);place(retry,105);place(report,85);place(play,90);place(stop,74);
    status.setBounds(box(layout.status));row=box(layout.search);place(role,115);place(kindFilter,112);place(formatFilter,85);place(search,160);catalog.setBounds(row.reduced(2,2));
    row=box(layout.actions);place(load,92);place(restore,110);place(open,92);place(remove,85);place(channel,85);slotStatus.setBounds(row.reduced(2,2));
    row=box(layout.mix);place(gain,176);place(pan,176);place(mute,48);place(solo,48);
    table=box(layout.table);for(size_t i=0;i<rowMute.size();++i){rowMute[i].setBounds(box(layout.mute[i]));rowSolo[i].setBounds(box(layout.solo[i]));}
}
void InstrumentPanel::paint(juce::Graphics& g){
    auto r=table;g.setColour(bg);g.fillRoundedRectangle(r.toFloat(),5);auto legend=r.removeFromTop(23);g.setColour(dim);g.setFont(juce::FontOptions(11.5f));
    auto header=legend.reduced(6,0);g.drawText(tr("Pupitre","Family"),header.removeFromLeft(113),juce::Justification::centredLeft);header.removeFromRight(76);g.drawText(tr("Canal / Vol / Pan","Channel / Vol / Pan"),header.removeFromRight(160),juce::Justification::centredRight);g.drawText(tr("Instrument","Instrument"),header,juce::Justification::centredLeft);
    for(size_t i=0;i<info.size();++i){
        auto row=box(layout.rows[i]);auto s=info[i];if(i==selectedRole()){g.setColour(gold.withAlpha(.12f));g.fillRect(row);}g.setColour(line);g.drawHorizontalLine(row.getY(),float(row.getX()),float(row.getRight()));
        auto lamp=row.removeFromLeft(18);g.setColour(s.loaded?juce::Colour(0xff83c8ad):s.pending||s.loading?gold:dim.withAlpha(.35f));g.fillEllipse(float(lamp.getCentreX()-4),float(lamp.getCentreY()-4),8,8);
        g.setColour(s.loaded?juce::Colours::white:dim);g.setFont(juce::FontOptions(12.5f));g.drawFittedText(tr(maestro::roles[i].french,maestro::roles[i].english),row.removeFromLeft(100).reduced(3,0),juce::Justification::centredLeft,1);
        row.removeFromRight(78);auto mix=row.removeFromRight(160);g.setColour(dim);int pct=int(s.pan*100);auto panText=pct==0?juce::String("C"):juce::String(pct<0?"L ":"R ")+juce::String(std::abs(pct));g.drawFittedText("Ch "+juce::String(s.channel)+juce::String::fromUTF8(" • ")+juce::String(int(s.gain*100))+juce::String::fromUTF8("% • ")+panText,mix.reduced(3,0),juce::Justification::centredRight,1);
        g.setColour(s.loaded?gold:dim);g.drawFittedText(s.name.isEmpty()?tr("Aucun instrument","No instrument"):s.name+(s.pending?juce::String::fromUTF8("  •  ")+tr("À restaurer","Pending"):""),row.reduced(5,0),juce::Justification::centredLeft,1);
    }
}

