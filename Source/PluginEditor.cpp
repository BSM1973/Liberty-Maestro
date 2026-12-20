#include "PluginEditor.h"
#include <algorithm>
#include <cmath>
namespace {
const auto background=juce::Colour(0xff10151d), panel=juce::Colour(0xff19232f), border=juce::Colour(0xff354453), copper=juce::Colour(0xffe7ad72), muted=juce::Colour(0xffa4b3c3);
const std::array<juce::Colour,7> colours{{juce::Colour(0xff83b5df),juce::Colour(0xffd8a16c),juce::Colour(0xff83c8ad),juce::Colour(0xffb3a5dc),juce::Colour(0xff77a7af),juce::Colour(0xffd58382),juce::Colour(0xffc6be76)}};
juce::String utf(const char* s){return juce::String::fromUTF8(s);}
juce::Rectangle<int> box(maestro::ui::Rect r){return {r.x,r.y,r.w,r.h};}
}
MaestroEditor::MaestroEditor(MaestroProcessor& p):AudioProcessorEditor(p),processor(p),midiPanel(p),instrumentPanel(p),performancePanel(p),dawPanel(p),scorePanel(p),presetPanel(p){
    setLookAndFeel(&theme);tooltips=std::make_unique<juce::TooltipWindow>(this,650);addAndMakeVisible(midiPanel);addAndMakeVisible(instrumentPanel);addAndMakeVisible(performancePanel);addAndMakeVisible(dawPanel);addAndMakeVisible(scorePanel);addAndMakeVisible(presetPanel);midiPanel.changed=[this]{refresh();};performancePanel.changed=[this]{refresh();};dawPanel.changed=[this]{refresh();};presetPanel.changed=[this]{refresh();};
    for(auto* b:{&importButton,&demoButton,&generateButton,&exportButton,&applyKey,&playButton,&stopButton,&fullScreen})addAndMakeVisible(*b);
    generateButton.setColour(juce::TextButton::buttonColourId,copper);generateButton.setColour(juce::TextButton::textColourOffId,background);
    for(auto* c:{&language,&style,&engine,&mapRole,&mapArt})addAndMakeVisible(*c);
    standalone=processor.wrapperType==juce::AudioProcessor::wrapperType_Standalone;fullScreen.setVisible(true);
    for(size_t i=0;i<navigation.size();++i){auto& tab=navigation[i];addAndMakeVisible(tab);tab.onClick=[this,i]{navigate(int(i)+1);};}
    language.addItem("FR",1);language.addItem("EN",2);
    for(auto* s:{&intensity,&density,&variation}){addAndMakeVisible(*s);s->setSliderStyle(juce::Slider::LinearHorizontal);s->setTextBoxStyle(juce::Slider::TextBoxRight,false,48,24);s->setRange(0,100,1);s->setTextValueSuffix(" %");}
    for(auto* l:{&styleLabel,&intensityLabel,&densityLabel,&variationLabel,&status,&transportLabel}){addAndMakeVisible(*l);l->setColour(juce::Label::textColourId,muted);}
    addAndMakeVisible(artEnabled);addAndMakeVisible(expressionEnabled);addAndMakeVisible(mapNote);
    mapNote.setSliderStyle(juce::Slider::LinearHorizontal);mapNote.setRange(-1,127,1);mapNote.setTextBoxStyle(juce::Slider::TextBoxRight,false,44,24);
    playButton.onClick=[this]{if(!processor.startPreview())status.setText(tr("Préécoute : charger un instrument et désactiver la synchro DAW","Preview: load an instrument and disable DAW sync"),juce::dontSendNotification);timerCallback();};
    stopButton.onClick=[this]{processor.rack->stop();timerCallback();};
    fullScreen.onClick=[this]{toggleFullScreen();};
    fullScreen.addShortcut(juce::KeyPress(juce::KeyPress::F11Key));
    fullScreen.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff304252));
    mapRole.onChange=[this]{refreshMapping();repaint();};mapArt.onChange=[this]{refreshMapping();repaint();};
    artEnabled.onClick=[this]{auto settings=view.articulationSettings;settings.enabled=artEnabled.getToggleState();processor.configureArticulations(settings);refresh();};
    expressionEnabled.onClick=[this]{auto settings=view.articulationSettings;settings.expression=expressionEnabled.getToggleState();processor.configureArticulations(settings);refresh();};
    applyKey.onClick=[this]{auto settings=view.articulationSettings;int role=mapRole.getSelectedId()-1,type=mapArt.getSelectedId()-1;
        if(role<0||type<0||!maestro::setKeyswitch(settings,size_t(role),maestro::Articulation(type),int(mapNote.getValue()))){status.setText(tr("Keyswitch refusé : doublon ou tessiture musicale","Keyswitch rejected: duplicate or musical range"),juce::dontSendNotification);refreshMapping();return;}
        processor.configureArticulations(settings);refresh();status.setText(tr("Mapping enregistré","Mapping saved"),juce::dontSendNotification);};
    importButton.onClick=[this]{chooseFile(false);};exportButton.onClick=[this]{chooseFile(true);};
    demoButton.onClick=[this]{processor.loadDemo();refresh();status.setText(tr("Démo chargée","Demo loaded"),juce::dontSendNotification);};
    generateButton.onClick=[this]{processor.regenerate({maestro::Style(std::max(0,style.getSelectedId()-1)),int(intensity.getValue()),int(density.getValue()),int(variation.getValue())},engine.getSelectedId()!=2);refresh();status.setText(tr("Orchestration générée","Orchestration generated"),juce::dontSendNotification);};
    engine.onChange=[this]{generateButton.onClick();};
    language.onChange=[this]{processor.setFrench(language.getSelectedId()==1);view.french=language.getSelectedId()==1;translate();midiPanel.update(view);instrumentPanel.updateLanguage(view.french);performancePanel.update(view);dawPanel.update(view);scorePanel.update(view);presetPanel.updateLanguage(view.french);repaint();};
    view=processor.snapshot();refresh();setResizable(true,true);setResizeLimits(850,600,8192,8192);setSize(1120,700);startTimerHz(4);timerCallback();
}
juce::String MaestroEditor::tr(const char* fr,const char* en) const{return utf(view.french?fr:en);}
void MaestroEditor::translate(){
    importButton.setButtonText(tr("Importer MIDI","Import MIDI"));demoButton.setButtonText(tr("Démo","Demo"));generateButton.setButtonText(tr("Orchestrer","Orchestrate"));exportButton.setButtonText(tr("Exporter MIDI","Export MIDI"));
    const char* tabsFr[]={"Orchestre","Analyse","Articulations","Piano Roll","Rack","Expression","DAW","Partition","Presets"};
    const char* tabsEn[]={"Orchestra","Analysis","Articulations","Piano Roll","Rack","Expression","DAW","Score","Presets"};
    for(size_t i=0;i<navigation.size();++i){navigation[i].setButtonText(tr(tabsFr[i],tabsEn[i]));navigation[i].setToggleState(activePage==int(i)+1,juce::dontSendNotification);}
    playButton.setButtonText(tr("Écouter","Preview"));stopButton.setButtonText(tr("Arrêt","Stop"));updateFullScreenButton();
    const int selectedRole=mapRole.getSelectedId();mapRole.clear(juce::dontSendNotification);for(size_t i=0;i<maestro::roles.size();++i)if(i!=5)mapRole.addItem(utf(view.french?maestro::roles[i].french:maestro::roles[i].english),int(i)+1);mapRole.setSelectedId(selectedRole>0?selectedRole:1,juce::dontSendNotification);
    const int selectedArt=mapArt.getSelectedId();mapArt.clear(juce::dontSendNotification);for(size_t i=0;i<maestro::articulationCount;++i)mapArt.addItem(utf(maestro::articulationName(maestro::Articulation(i),view.french)),int(i)+1);mapArt.setSelectedId(selectedArt>0?selectedArt:1,juce::dontSendNotification);
    artEnabled.setButtonText(tr("Articulations actives","Articulations on"));expressionEnabled.setButtonText(tr("Expression CC11","CC11 expression"));applyKey.setButtonText(tr("Appliquer","Apply"));refreshMapping();updateArticulationControls();
    const int selectedEngine=engine.getSelectedId();engine.clear(juce::dontSendNotification);engine.addItem(tr("Moteur Pro","Pro Engine"),1);engine.addItem(tr("Classique","Classic Engine"),2);engine.setSelectedId(selectedEngine>0?selectedEngine:(view.professional?1:2),juce::dontSendNotification);
    styleLabel.setText(tr("Style","Style"),juce::dontSendNotification);intensityLabel.setText(tr("Intensité","Intensity"),juce::dontSendNotification);densityLabel.setText(tr("Densité","Density"),juce::dontSendNotification);variationLabel.setText(tr("Variation rythmique","Rhythmic variation"),juce::dontSendNotification);
    const int selected=style.getSelectedId();style.clear(juce::dontSendNotification);style.addItem(tr("Cinématique","Cinematic"),1);style.addItem(tr("Chambre","Chamber"),2);style.addItem(tr("Épique","Epic"),3);style.addItem(tr("Hybride","Hybrid"),4);style.setSelectedId(selected>0?selected:int(view.settings.style)+1,juce::dontSendNotification);
    if(status.getText().isEmpty())status.setText(tr("Prêt","Ready"),juce::dontSendNotification);
}
void MaestroEditor::refresh(){
    view=processor.snapshot();language.setSelectedId(view.french?1:2,juce::dontSendNotification);
    translate();engine.setSelectedId(view.professional?1:2,juce::dontSendNotification);style.setSelectedId(int(view.settings.style)+1,juce::dontSendNotification);intensity.setValue(view.settings.intensity,juce::dontSendNotification);density.setValue(view.settings.density,juce::dontSendNotification);variation.setValue(view.settings.variation,juce::dontSendNotification);artEnabled.setToggleState(view.articulationSettings.enabled,juce::dontSendNotification);expressionEnabled.setToggleState(view.articulationSettings.expression,juce::dontSendNotification);refreshMapping();midiPanel.update(view);instrumentPanel.updateLanguage(view.french);performancePanel.update(view);dawPanel.update(view);scorePanel.update(view);presetPanel.updateLanguage(view.french);repaint();
}
void MaestroEditor::chooseFile(bool exporting){
    if(chooser)return;
    chooser=std::make_unique<juce::FileChooser>(exporting?tr("Exporter l’orchestration","Export orchestration"):tr("Importer une composition","Import composition"),exporting?juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Liberty-Maestro.mid"):juce::File(),"*.mid;*.midi");
    auto flags=exporting?(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting):(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles);
    juce::Component::SafePointer<MaestroEditor> safe(this);
    chooser->launchAsync(flags,[safe,exporting](const juce::FileChooser& f){
        if(!safe)return;auto file=f.getResult();
        if(file==juce::File()){safe->chooser.reset();return;}
        bool ok=exporting?safe->processor.exportMidi(file.hasFileExtension("mid;midi")?file:file.withFileExtension("mid")):safe->processor.loadMidi(file);
        if(ok&&!exporting)safe->refresh();
        safe->status.setText(ok?(exporting?safe->tr("MIDI multipiste exporté","Multitrack MIDI exported"):safe->tr("Composition importée","Composition imported")):safe->tr("Opération impossible : vérifier le fichier","Operation failed: check the file"),juce::dontSendNotification);
        safe->chooser.reset();
    });
}
void MaestroEditor::navigate(int p){
    activePage=std::clamp(p,1,9);for(size_t i=0;i<navigation.size();++i)navigation[i].setToggleState(activePage==int(i)+1,juce::dontSendNotification);
    updateArticulationControls();resized();repaint();
}
void MaestroEditor::timerCallback(){
    if(view.revision!=processor.revision())refresh();
    const bool local=processor.rack->isPlaying();auto h=processor.dawStatus();bool sync=view.daw.route!=maestro::DawRoute::Off;
    playButton.setEnabled(!sync&&!local);stopButton.setEnabled(local);
    juce::String message=sync?(h.valid?(h.playing?tr("DAW lecture","DAW playing"):tr("DAW arrêt","DAW stopped")):tr("DAW indisponible","DAW unavailable")):(local?tr("Préécoute active","Preview playing"):tr("Préécoute libre","Free preview"));
    transportLabel.setText(message,juce::dontSendNotification);
    updateFullScreenButton();
}
juce::ResizableWindow* MaestroEditor::standaloneWindow() const {
    return standalone ? findParentComponentOfClass<juce::ResizableWindow>() : nullptr;
}
void MaestroEditor::parentHierarchyChanged(){ updateFullScreenButton(); }
void MaestroEditor::updateFullScreenButton(){
    auto* window=standaloneWindow();
    const bool expanded=standalone?(window!=nullptr&&window->isFullScreen()):hostExpanded;
    fullScreen.setButtonText(standalone?(expanded?tr("Quitter plein écran","Exit full screen"):tr("Plein écran","Full screen")):(expanded?tr("Réduire","Restore size"):tr("Agrandir","Enlarge")));
    fullScreen.setTooltip(standalone?tr("Plein écran / fenêtre (F11)","Full screen / window (F11)"):tr("Agrandir l’éditeur sans modifier la fenêtre du DAW (F11)","Enlarge the editor, without changing the DAW window (F11)"));
    fullScreen.setToggleState(expanded,juce::dontSendNotification);
}
void MaestroEditor::toggleFullScreen(){
    if(standalone){
        if(auto* w=standaloneWindow())w->setFullScreen(!w->isFullScreen());
        else status.setText(tr("Fenêtre autonome indisponible","Standalone window unavailable"),juce::dontSendNotification);
    }else if(hostExpanded){
        hostExpanded=false;setSize(savedEditorSize.x,savedEditorSize.y);
    }else{
        if(const auto* display=juce::Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds())){
            const auto area=display->userArea;
            const auto w=std::max(getWidth(),std::min(8192,area.getWidth()-32));
            const auto h=std::max(getHeight(),std::min(8192,area.getHeight()-96));
            savedEditorSize={getWidth(),getHeight()};
            if(w>getWidth()||h>getHeight()){
                setSize(w,h);hostExpanded=getWidth()!=savedEditorSize.x||getHeight()!=savedEditorSize.y;
            }
        }
    }
    updateFullScreenButton();
}
bool MaestroEditor::keyPressed(const juce::KeyPress& key){
    if(key==juce::KeyPress(juce::KeyPress::escapeKey)){
        auto* w=standaloneWindow();
        if((w&&w->isFullScreen())||hostExpanded){toggleFullScreen();return true;}
    }
    return juce::AudioProcessorEditor::keyPressed(key);
}
void MaestroEditor::resized(){
    layout=maestro::ui::mainLayout(getWidth(),getHeight(),activePage==1,standalone);
    importButton.setBounds(box(layout.importMidi));demoButton.setBounds(box(layout.demo));exportButton.setBounds(box(layout.exportMidi));language.setBounds(box(layout.language));fullScreen.setBounds(box(layout.fullScreen));
    for(size_t i=0;i<navigation.size();++i)navigation[i].setBounds(box(layout.tabs[i]));
    playButton.setBounds(box(layout.play));stopButton.setBounds(box(layout.stop));transportLabel.setBounds(box(layout.transport));status.setBounds(box(layout.status));
    auto& controls=layout.inspectorControls;styleLabel.setBounds(box(controls[0]));style.setBounds(box(controls[1]));engine.setBounds(box(controls[2]));intensityLabel.setBounds(box(controls[3]));intensity.setBounds(box(controls[4]));densityLabel.setBounds(box(controls[5]));density.setBounds(box(controls[6]));variationLabel.setBounds(box(controls[7]));variation.setBounds(box(controls[8]));generateButton.setBounds(box(controls[9]));
    score=box(layout.body);auto row=score.reduced(5,0);auto toggles=row.removeFromTop(31);artEnabled.setBounds(toggles.removeFromLeft(210));expressionEnabled.setBounds(toggles.removeFromLeft(180));row.removeFromTop(24);auto mapping=row.removeFromTop(30);mapRole.setBounds(mapping.removeFromLeft(136).reduced(2,1));mapArt.setBounds(mapping.removeFromLeft(140).reduced(2,1));mapNote.setBounds(mapping.removeFromLeft(142).reduced(2,1));applyKey.setBounds(mapping.removeFromLeft(100).reduced(2,1));
    for(auto* c:{static_cast<juce::Component*>(&midiPanel),static_cast<juce::Component*>(&instrumentPanel),static_cast<juce::Component*>(&performancePanel),static_cast<juce::Component*>(&dawPanel),static_cast<juce::Component*>(&scorePanel),static_cast<juce::Component*>(&presetPanel)})c->setBounds(score);
}
void MaestroEditor::paint(juce::Graphics& g){
    g.fillAll(background);auto card=[&](maestro::ui::Rect r){if(r.w<=0||r.h<=0)return;g.setColour(panel);g.fillRoundedRectangle(box(r).toFloat(),7);g.setColour(border.withAlpha(.65f));g.drawRoundedRectangle(box(r).toFloat().reduced(.6f),7,1);};
    card(layout.header);card(layout.navigation);card(layout.footer);card(layout.inspector);card(layout.content);
    auto brand=box(layout.brand).reduced(7,2);g.setColour(copper);g.setFont(juce::FontOptions(20.f,juce::Font::bold));g.drawFittedText("LIBERTY MAESTRO",brand.removeFromTop(27),juce::Justification::centredLeft,1);
    g.setColour(muted);g.setFont(juce::FontOptions(10.5f));g.drawFittedText("LIBERTY MUSIC SOFTWARE  /  v1.0.5",brand,juce::Justification::centredLeft,1);
    auto source=box(layout.source).reduced(5,2);g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(13.f,juce::Font::bold));g.drawFittedText(view.name,source.removeFromTop(24),juce::Justification::centredLeft,1);
    g.setColour(muted);g.setFont(juce::FontOptions(11.f));g.drawFittedText(juce::String(int(view.piece.notes.size()))+juce::String::fromUTF8(" notes  •  ")+juce::String(view.piece.ppq)+" PPQ",source,juce::Justification::centredLeft,1);
    const char* titlesFr[]={"Orchestration","Analyse musicale","Articulations","Piano Roll","Rack orchestral","Expression cinématique","Synchronisation DAW","Partition / Export","Bibliothèque de presets"};
    const char* titlesEn[]={"Orchestration","Musical analysis","Articulations","Piano Roll","Orchestral rack","Cinematic expression","DAW synchronization","Score / Export","Preset library"};
    g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(17.f,juce::Font::bold));g.drawFittedText(tr(titlesFr[activePage-1],titlesEn[activePage-1]),box(layout.title).reduced(5,0),juce::Justification::centredLeft,1);
    if(activePage==2){paintAnalysis(g);return;}if(activePage==3){paintArticulations(g);return;}if(activePage!=1)return;
    g.setColour(copper);g.setFont(juce::FontOptions(13.f,juce::Font::bold));g.drawFittedText(tr("PARAMÈTRES","SETTINGS"),box(layout.inspector).reduced(12,10).removeFromTop(20),juce::Justification::centredLeft,1);
    auto timeline=score;
    auto grid=maestro::barGrid(view.piece);if(grid.size()<2)return;const float end=float(grid.back());auto ruler=timeline.removeFromTop(24);ruler.removeFromLeft(130);g.setFont(juce::FontOptions(10.f));g.setColour(muted);
    size_t interval=std::max<size_t>(1,(grid.size()+11)/12);
    for(size_t i=0;i+1<grid.size()&&grid[i]<end;i+=interval){int x=ruler.getX()+int(ruler.getWidth()*grid[i]/end);g.drawText(juce::String(int(i+1)),x+3,ruler.getY(),28,22,juce::Justification::centredLeft);}
    for(size_t i=0;i<maestro::roles.size();++i){auto row=timeline.removeFromTop(timeline.getHeight()/int(maestro::roles.size()-i));g.setColour(border);g.drawHorizontalLine(row.getY(),float(row.getX()),float(row.getRight()));auto label=row.removeFromLeft(130);g.setColour(colours[i]);g.fillRoundedRectangle(float(label.getX()+9),float(label.getY()+9),4.f,float(std::max(1,label.getHeight()-18)),2.f);g.setFont(juce::FontOptions(13.f,juce::Font::bold));g.drawText(utf(view.french?maestro::roles[i].french:maestro::roles[i].english),label.reduced(21,0),juce::Justification::centredLeft);g.setColour(background);g.fillRect(row.reduced(1));g.setColour(border);for(size_t b=0;b+1<grid.size();b+=interval)g.drawVerticalLine(row.getX()+int(row.getWidth()*grid[b]/end),float(row.getY()),float(row.getBottom()));g.setColour(colours[i]);
        for(auto note:view.articulated[i].notes){auto n=note.note;float x=row.getX()+row.getWidth()*n.tick/end,w=std::max(1.0f,row.getWidth()*n.duration/end),y=row.getY()+3.f+(127-n.pitch)/127.f*(row.getHeight()-8.f);g.fillRoundedRectangle(x,y,w,3.f,1.f);}
    }
}
juce::String MaestroEditor::keyLabel(const maestro::KeyEstimate& k)const {
    if(k.mode==maestro::Mode::Unknown)return tr("Indéterminée","Unknown");
    return utf(maestro::pitchName(k.root))+(k.mode==maestro::Mode::Major?tr(" majeur"," major"):tr(" mineur"," minor"));
}
juce::String MaestroEditor::chordLabel(const maestro::ChordSpan& c)const {
    if(c.root<0)return juce::String::fromUTF8("—");
    auto s=utf(maestro::pitchName(c.root))+utf(maestro::chordSuffix(c.quality));
    if(c.bass>=0&&c.bass!=c.root)s+=juce::String("/")+utf(maestro::pitchName(c.bass));
    return s;
}
void MaestroEditor::paintAnalysis(juce::Graphics& g){
    const auto& a=view.analysis;auto timeline=score;
    auto summary=timeline.removeFromTop(34).reduced(12,1);g.setColour(copper);g.setFont(juce::FontOptions(13.f,juce::Font::bold));
    auto key=keyLabel(a.globalKey);if(a.globalKey.mode!=maestro::Mode::Unknown)key+="  ("+juce::String(int(a.globalKey.confidence*100))+" %)";
    g.drawFittedText(key+juce::String::fromUTF8("   •   ")+juce::String(int(a.phrases.size()))+tr(" phrases"," phrases"),summary,juce::Justification::centredLeft,1);
    if(!a.usable||a.end<=0)return;
    const auto end=float(a.end);auto ruler=timeline.removeFromTop(24);ruler.removeFromLeft(130);
    auto grid=maestro::barGrid(view.piece);g.setColour(muted);g.setFont(juce::FontOptions(10.f));size_t interval=std::max<size_t>(1,(grid.size()+11)/12);
    for(size_t i=0;i+1<grid.size()&&grid[i]<end;i+=interval){int x=ruler.getX()+int(ruler.getWidth()*grid[i]/end);g.drawText(juce::String(int(i+1)),x+3,ruler.getY(),24,22,juce::Justification::centredLeft);}
    auto lane=[&](const juce::String& name,int remaining){
        auto row=timeline.removeFromTop(timeline.getHeight()/remaining);g.setColour(border);g.drawHorizontalLine(row.getY(),float(row.getX()),float(row.getRight()));auto label=row.removeFromLeft(130);g.setColour(muted);g.setFont(juce::FontOptions(12.f,juce::Font::bold));g.drawFittedText(name,label.reduced(12,0),juce::Justification::centredLeft,2);
        g.setColour(background);g.fillRect(row.reduced(1));g.setColour(border);for(size_t i=0;i+1<grid.size();i+=interval){const int x=row.getX()+int(row.getWidth()*grid[i]/end);g.drawVerticalLine(x,float(row.getY()),float(row.getBottom()));}return row;
    };
    auto span=[&](juce::Rectangle<int> r,int start,int stop,juce::Colour col,const juce::String& s){
        float x=r.getX()+r.getWidth()*start/end,w=std::max(1.f,r.getWidth()*(stop-start)/end-1.f);
        juce::Rectangle<float> b(x+0.5f,float(r.getY()+6),w,float(std::max(1,r.getHeight()-12)));
        g.setColour(col.withAlpha(.23f));g.fillRoundedRectangle(b,3.f);g.setColour(col);g.drawRoundedRectangle(b,3.f,1.f);
        if(w>=29){g.setFont(juce::FontOptions(11.f,juce::Font::bold));g.drawFittedText(s,b.toNearestInt().reduced(3,0),juce::Justification::centred,1);}
    };
    auto chords=lane(tr("Accords","Chords"),7);
    for(auto c:a.chords)if(c.root>=0)span(chords,c.start,c.end,colours[0],chordLabel(c));
    auto keys=lane(tr("Tonalités","Keys"),6);
    for(auto k:a.keys)if(k.key.mode!=maestro::Mode::Unknown)span(keys,k.start,k.end,colours[2],keyLabel(k.key));
    auto upper=lane(tr("Mélodie estimée","Melody estimate"),5);auto counter=lane(tr("Contre-voix","Counter-voice"),4);
    auto drawNotes=[&](const auto& ns,juce::Rectangle<int> r,juce::Colour col){g.setColour(col);for(auto n:ns){float x=r.getX()+r.getWidth()*n.tick/end,w=std::max(1.f,r.getWidth()*n.duration/end),y=r.getY()+3.f+(127-n.pitch)/127.f*(r.getHeight()-8.f);g.fillRoundedRectangle(x,y,w,3.f,1.f);}};
    drawNotes(a.melody,upper,colours[1]);drawNotes(a.counterMelody,counter,colours[3]);
    auto phrases=lane(tr("Phrases","Phrases"),3);
    for(size_t i=0;i<a.phrases.size();++i){auto f=a.phrases[i];span(phrases,f.start,f.end,colours[4],juce::String(int(i+1)));}
    auto sections=lane(tr("Structure","Structure"),2);
    for(auto s:a.sections){juce::String label=s.label<26?juce::String::charToString(juce::juce_wchar('A'+s.label)):juce::String(s.label+1);span(sections,s.start,s.end,colours[6],label);}
    auto tension=lane(tr("Tension estimée","Estimated tension"),1);
    for(auto c:a.chords)if(c.root>=0){float x=tension.getX()+tension.getWidth()*c.start/end,w=std::max(1.f,tension.getWidth()*(c.end-c.start)/end-1.f),h=c.tension*(tension.getHeight()-8.f);g.setColour(colours[2].interpolatedWith(colours[5],c.tension));g.fillRect(x,float(tension.getBottom()-4)-h,w,h);}
}
void MaestroEditor::mouseDown(const juce::MouseEvent& event){
    if(activePage==3){
        auto r=score;r.removeFromTop(113);r.removeFromLeft(130);if(!r.contains(event.getPosition())||r.getWidth()<=0)return;
        int role=std::clamp((event.y-r.getY())*int(maestro::roles.size())/std::max(1,r.getHeight()),0,int(maestro::roles.size())-1);
        int tick=int(float(event.x-r.getX())/r.getWidth()*maestro::endTick(view.piece));const auto& track=view.articulated[size_t(role)];
        for(auto n:track.notes)if(n.note.tick<=tick&&tick<n.note.tick+n.note.duration){status.setText(utf(maestro::articulationName(n.articulation,view.french))+juce::String::fromUTF8("  •  ")+tr("Vélocité : ","Velocity: ")+juce::String(n.note.velocity),juce::dontSendNotification);return;}
        return;
    }
    if(activePage!=2||!view.analysis.usable)return;
    auto r=score;r.removeFromTop(58);r.removeFromLeft(130);
    if(!r.contains(event.getPosition())||r.getWidth()<=0)return;
    int tick=int(float(event.x-r.getX())/r.getWidth()*view.analysis.end);
    const auto& a=view.analysis;juce::String message=tr("Accord non déterminé","Chord undetermined");
    for(auto c:a.chords)if(tick>=c.start&&tick<c.end&&c.root>=0){message=chordLabel(c)+juce::String::fromUTF8("  •  ")+tr("Confiance : ","Confidence: ")+juce::String(int(c.confidence*100))+" %";if(c.inversion>=0){message+=juce::String::fromUTF8("  •  ")+tr("Renversement : ","Inversion: ")+juce::String(c.inversion);}break;}
    for(auto k:a.keys)if(tick>=k.start&&tick<k.end&&k.key.mode!=maestro::Mode::Unknown){message+=juce::String::fromUTF8("  •  ")+keyLabel(k.key);break;}
    status.setText(message,juce::dontSendNotification);
}
void MaestroEditor::refreshMapping(){
    int r=mapRole.getSelectedId()-1,a=mapArt.getSelectedId()-1;
    if(r>=0&&r<int(maestro::roles.size())&&a>=0&&a<int(maestro::articulationCount))mapNote.setValue(view.articulationSettings.keys[size_t(r)][size_t(a)],juce::dontSendNotification);
}
void MaestroEditor::updateArticulationControls(){
    const bool orchestra=activePage==1;for(auto* c:{static_cast<juce::Component*>(&styleLabel),static_cast<juce::Component*>(&style),static_cast<juce::Component*>(&engine),static_cast<juce::Component*>(&intensityLabel),static_cast<juce::Component*>(&intensity),static_cast<juce::Component*>(&densityLabel),static_cast<juce::Component*>(&density),static_cast<juce::Component*>(&variationLabel),static_cast<juce::Component*>(&variation),static_cast<juce::Component*>(&generateButton)})c->setVisible(orchestra);
    bool visible=activePage==3;artEnabled.setVisible(visible);expressionEnabled.setVisible(visible);mapRole.setVisible(visible);mapArt.setVisible(visible);mapNote.setVisible(visible);applyKey.setVisible(visible);midiPanel.setVisible(activePage==4);instrumentPanel.setVisible(activePage==5);performancePanel.setVisible(activePage==6);dawPanel.setVisible(activePage==7);scorePanel.setVisible(activePage==8);presetPanel.setVisible(activePage==9);
}
void MaestroEditor::paintArticulations(juce::Graphics& g){
    auto timeline=score;
    timeline.removeFromTop(31);auto hint=timeline.removeFromTop(24).reduced(13,0);g.setColour(muted);g.setFont(juce::FontOptions(11.f));g.drawFittedText(tr("Keyswitch MIDI (-1 = désactivé). Mapper Sustain pour activer les switches.","MIDI keyswitch (-1 = off). Map Sustain to enable switches."),hint,juce::Justification::centredLeft,1);
    timeline.removeFromTop(30);auto summary=timeline.removeFromTop(28).reduced(13,0);
    size_t switchCount=0,ccCount=0;for(const auto& track:view.articulated){switchCount+=track.switches.size();ccCount+=track.expression.size();}
    g.setColour(copper);g.drawFittedText(juce::String(int(switchCount))+juce::String::fromUTF8(" keyswitches  •  ")+juce::String(int(ccCount))+" CC11",summary,juce::Justification::centredLeft,1);
    const int end=maestro::endTick(view.piece);if(end<=0)return;
    const std::array<juce::Colour,maestro::articulationCount> artColours{{juce::Colour(0xff83b5df),juce::Colour(0xff83c8ad),juce::Colour(0xffd8a16c),juce::Colour(0xffc6be76),juce::Colour(0xffb3a5dc),juce::Colour(0xffd58382),juce::Colour(0xffe6aa80),juce::Colour(0xffcf90db),juce::Colour(0xff93cad8),juce::Colour(0xff99a9c5)}};
    for(size_t i=0;i<maestro::roles.size();++i){auto row=timeline.removeFromTop(timeline.getHeight()/int(maestro::roles.size()-i));g.setColour(border);g.drawHorizontalLine(row.getY(),float(row.getX()),float(row.getRight()));auto label=row.removeFromLeft(130);g.setColour(colours[i]);g.setFont(juce::FontOptions(12.f,juce::Font::bold));g.drawFittedText(utf(view.french?maestro::roles[i].french:maestro::roles[i].english),label.reduced(10,0),juce::Justification::centredLeft,1);g.setColour(background);g.fillRect(row.reduced(1));
        const auto& track=view.articulated[i];int last=-1;
        for(auto item:track.notes){auto n=item.note;if(n.tick==last)continue;last=n.tick;float x=row.getX()+row.getWidth()*float(n.tick)/end,w=std::max(1.f,row.getWidth()*float(n.duration)/end-1.f);auto c=artColours[size_t(item.articulation)];juce::Rectangle<float> box(x,float(row.getY()+4),w,float(std::max(2,row.getHeight()-8)));g.setColour(c.withAlpha(.35f));g.fillRoundedRectangle(box,3.f);g.setColour(c);g.drawRoundedRectangle(box,3.f,1.f);if(w>44.f){g.setFont(juce::FontOptions(10.f));g.drawFittedText(utf(maestro::articulationName(item.articulation,view.french)),box.toNearestInt().reduced(2,0),juce::Justification::centred,1);}}
        if(!track.expression.empty()){g.setColour(juce::Colours::white.withAlpha(.65f));juce::Path path;bool first=true;for(auto cc:track.expression){float x=row.getX()+row.getWidth()*float(cc.tick)/end,y=row.getBottom()-3.f-float(cc.value)/127.f*(row.getHeight()-6.f);if(first){path.startNewSubPath(x,y);first=false;}else path.lineTo(x,y);}g.strokePath(path,juce::PathStrokeType(1.f));}
    }
}

