#include "PluginEditor.h"
#include <algorithm>
namespace {
const auto background=juce::Colour(0xff10151d), panel=juce::Colour(0xff19232f), border=juce::Colour(0xff354453), copper=juce::Colour(0xffe7ad72), muted=juce::Colour(0xffa4b3c3);
const std::array<juce::Colour,7> colours{{juce::Colour(0xff83b5df),juce::Colour(0xffd8a16c),juce::Colour(0xff83c8ad),juce::Colour(0xffb3a5dc),juce::Colour(0xff77a7af),juce::Colour(0xffd58382),juce::Colour(0xffc6be76)}};
juce::String utf(const char* s){return juce::String::fromUTF8(s);}
}
MaestroEditor::MaestroEditor(MaestroProcessor& p):AudioProcessorEditor(p),processor(p),midiPanel(p),instrumentPanel(p),performancePanel(p),dawPanel(p),scorePanel(p),presetPanel(p){
    theme.setColour(juce::TextButton::buttonColourId,panel);theme.setColour(juce::TextButton::textColourOffId,juce::Colours::white);
    theme.setColour(juce::ComboBox::backgroundColourId,panel);theme.setColour(juce::ComboBox::outlineColourId,border);theme.setColour(juce::ComboBox::textColourId,juce::Colours::white);
    theme.setColour(juce::PopupMenu::backgroundColourId,panel);theme.setColour(juce::PopupMenu::highlightedBackgroundColourId,copper.darker());
    theme.setColour(juce::Slider::trackColourId,copper);theme.setColour(juce::Slider::thumbColourId,copper);theme.setColour(juce::Slider::backgroundColourId,border);
    setLookAndFeel(&theme);addAndMakeVisible(midiPanel);addAndMakeVisible(instrumentPanel);addAndMakeVisible(performancePanel);addAndMakeVisible(dawPanel);addAndMakeVisible(scorePanel);addAndMakeVisible(presetPanel);midiPanel.changed=[this]{refresh();};performancePanel.changed=[this]{refresh();};dawPanel.changed=[this]{refresh();};presetPanel.changed=[this]{refresh();};
    for(auto* b:{&importButton,&demoButton,&generateButton,&exportButton,&applyKey})addAndMakeVisible(*b);
    generateButton.setColour(juce::TextButton::buttonColourId,copper);generateButton.setColour(juce::TextButton::textColourOffId,background);
    for(auto* c:{&language,&style,&engine,&page,&mapRole,&mapArt})addAndMakeVisible(*c);
    language.addItem("FR",1);language.addItem("EN",2);
    for(auto* s:{&intensity,&density,&variation}){addAndMakeVisible(*s);s->setSliderStyle(juce::Slider::LinearHorizontal);s->setTextBoxStyle(juce::Slider::TextBoxRight,false,48,24);s->setRange(0,100,1);s->setTextValueSuffix(" %");}
    for(auto* l:{&styleLabel,&intensityLabel,&densityLabel,&variationLabel,&status}){addAndMakeVisible(*l);l->setColour(juce::Label::textColourId,muted);}
    addAndMakeVisible(artEnabled);addAndMakeVisible(expressionEnabled);addAndMakeVisible(mapNote);
    mapNote.setSliderStyle(juce::Slider::LinearHorizontal);mapNote.setRange(-1,127,1);mapNote.setTextBoxStyle(juce::Slider::TextBoxRight,false,44,24);
    page.onChange=[this]{updateArticulationControls();midiPanel.update(view);repaint();};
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
    view=processor.snapshot();refresh();setResizable(true,true);setResizeLimits(850,600,1700,1100);setSize(1120,680);
}
juce::String MaestroEditor::tr(const char* fr,const char* en) const{return utf(view.french?fr:en);}
void MaestroEditor::translate(){
    importButton.setButtonText(tr("Importer MIDI","Import MIDI"));demoButton.setButtonText(tr("Démo","Demo"));generateButton.setButtonText(tr("Orchestrer","Orchestrate"));exportButton.setButtonText(tr("Exporter MIDI","Export MIDI"));
    const int selectedPage=page.getSelectedId();page.clear(juce::dontSendNotification);page.addItem(tr("Orchestration","Orchestration"),1);page.addItem(tr("Analyse MIDI","MIDI Analysis"),2);page.addItem(tr("Articulations","Articulations"),3);page.addItem("Piano Roll",4);page.addItem(tr("Instruments","Instruments"),5);page.addItem(tr("Expression","Expression"),6);page.addItem("DAW",7);page.addItem(tr("Partition / Export","Score / Export"),8);page.addItem("Presets",9);page.setSelectedId(selectedPage>0?selectedPage:1,juce::dontSendNotification);
    const int selectedRole=mapRole.getSelectedId();mapRole.clear(juce::dontSendNotification);for(size_t i=0;i<maestro::roles.size();++i)if(i!=5)mapRole.addItem(utf(view.french?maestro::roles[i].french:maestro::roles[i].english),int(i)+1);mapRole.setSelectedId(selectedRole>0?selectedRole:1,juce::dontSendNotification);
    const int selectedArt=mapArt.getSelectedId();mapArt.clear(juce::dontSendNotification);for(size_t i=0;i<maestro::articulationCount;++i)mapArt.addItem(utf(maestro::articulationName(maestro::Articulation(i),view.french)),int(i)+1);mapArt.setSelectedId(selectedArt>0?selectedArt:1,juce::dontSendNotification);
    artEnabled.setButtonText(tr("Articulations actives","Articulations on"));expressionEnabled.setButtonText(tr("Expression CC11","CC11 expression"));applyKey.setButtonText(tr("Appliquer","Apply"));refreshMapping();updateArticulationControls();
    const int selectedEngine=engine.getSelectedId();engine.clear(juce::dontSendNotification);engine.addItem(tr("Moteur Pro","Pro Engine"),1);engine.addItem(tr("Classique","Classic Engine"),2);engine.setSelectedId(selectedEngine>0?selectedEngine:(view.professional?1:2),juce::dontSendNotification);
    styleLabel.setText(tr("Style","Style"),juce::dontSendNotification);intensityLabel.setText(tr("Intensité","Intensity"),juce::dontSendNotification);densityLabel.setText(tr("Densité","Density"),juce::dontSendNotification);variationLabel.setText(tr("Variation rythmique","Rhythmic variation"),juce::dontSendNotification);
    const int selected=style.getSelectedId();style.clear(juce::dontSendNotification);style.addItem(tr("Cinématique","Cinematic"),1);style.addItem(tr("Chambre","Chamber"),2);style.addItem(tr("Épique","Epic"),3);style.addItem(tr("Hybride","Hybrid"),4);style.setSelectedId(selected>0?selected:int(view.settings.style)+1,juce::dontSendNotification);
    status.setText(tr("Prêt — onglet Instruments pour la préécoute","Ready — Instruments page for preview"),juce::dontSendNotification);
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
void MaestroEditor::resized(){
    auto area=getLocalBounds().reduced(18);auto header=area.removeFromTop(52);auto controls=header.removeFromRight(332);language.setBounds(controls.removeFromRight(54).reduced(3,8));importButton.setBounds(controls.removeFromRight(135).reduced(3,8));demoButton.setBounds(controls.removeFromRight(80).reduced(3,8));
    auto bottom=area.removeFromBottom(42);exportButton.setBounds(bottom.removeFromRight(170).reduced(4,3));status.setBounds(bottom.reduced(4,3));area.removeFromTop(12);area.removeFromBottom(12);
    auto sidebar=area.removeFromLeft(235).reduced(12);sidebar.removeFromTop(112);
    styleLabel.setBounds(sidebar.removeFromTop(23));style.setBounds(sidebar.removeFromTop(33));sidebar.removeFromTop(12);
    for(auto pair:{std::pair<juce::Label*,juce::Slider*>{&intensityLabel,&intensity},{&densityLabel,&density},{&variationLabel,&variation}}){pair.first->setBounds(sidebar.removeFromTop(22));pair.second->setBounds(sidebar.removeFromTop(31));sidebar.removeFromTop(9);}
    generateButton.setBounds(sidebar.removeFromTop(40).reduced(0,2));area.removeFromLeft(10);score=area.reduced(2);page.setBounds(score.getRight()-144,score.getY()+5,133,29);engine.setBounds(score.getRight()-281,score.getY()+5,128,29);
    auto row=score.reduced(12,0);row.removeFromTop(41);auto toggles=row.removeFromTop(29);artEnabled.setBounds(toggles.removeFromLeft(173));expressionEnabled.setBounds(toggles.removeFromLeft(160));
    row.removeFromTop(24);auto mapping=row.removeFromTop(30);mapRole.setBounds(mapping.removeFromLeft(116).reduced(2,1));mapArt.setBounds(mapping.removeFromLeft(120).reduced(2,1));mapNote.setBounds(mapping.removeFromLeft(124).reduced(2,1));applyKey.setBounds(mapping.removeFromLeft(92).reduced(2,1));midiPanel.setBounds(score.withTrimmedTop(39).reduced(7));instrumentPanel.setBounds(score.withTrimmedTop(39).reduced(7));performancePanel.setBounds(score.withTrimmedTop(39).reduced(7));dawPanel.setBounds(score.withTrimmedTop(39).reduced(7));scorePanel.setBounds(score.withTrimmedTop(39).reduced(7));presetPanel.setBounds(score.withTrimmedTop(39).reduced(7));
}
void MaestroEditor::paint(juce::Graphics& g){
    g.fillAll(background);g.setColour(copper);g.setFont(juce::FontOptions(24.0f,juce::Font::bold));g.drawText("LIBERTY MAESTRO",24,18,390,31,juce::Justification::centredLeft);
    g.setColour(muted);g.setFont(juce::FontOptions(11.0f));g.drawText("LIBERTY MUSIC SOFTWARE  /  v0.11",25,49,360,16,juce::Justification::centredLeft);
    auto side=juce::Rectangle<int>(18,82,235,getHeight()-154);g.setColour(panel);g.fillRoundedRectangle(side.toFloat(),8);g.setColour(muted);g.setFont(juce::FontOptions(13.f,juce::Font::bold));g.drawText(tr("COMPOSITION SOURCE","SOURCE COMPOSITION"),30,94,211,22,juce::Justification::centredLeft);
    g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(15.f));g.drawFittedText(view.name,30,119,205,36,juce::Justification::centredLeft,2);
    g.setColour(muted);g.setFont(juce::FontOptions(12.f));g.drawText(juce::String(int(view.piece.notes.size()))+" notes  •  "+juce::String(view.piece.ppq)+" PPQ",30,159,205,20,juce::Justification::centredLeft);
    if(page.getSelectedId()==2){paintAnalysis(g);return;}
    if(page.getSelectedId()==3){paintArticulations(g);return;}
    if(page.getSelectedId()==9){g.setColour(panel);g.fillRoundedRectangle(score.toFloat(),8);auto title=score.withHeight(39).withTrimmedRight(289).reduced(13,0);g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(17.f,juce::Font::bold));g.drawFittedText(tr("Bibliothèque de presets","Preset library"),title,juce::Justification::centredLeft,1);return;}
    if(page.getSelectedId()==8){g.setColour(panel);g.fillRoundedRectangle(score.toFloat(),8);auto title=score.withHeight(39).withTrimmedRight(289).reduced(13,0);g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(17.f,juce::Font::bold));g.drawFittedText(tr("Partition / Export","Score / Export"),title,juce::Justification::centredLeft,1);return;}
    if(page.getSelectedId()==7){g.setColour(panel);g.fillRoundedRectangle(score.toFloat(),8);auto title=score.withHeight(39).withTrimmedRight(289).reduced(13,0);g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(17.f,juce::Font::bold));g.drawFittedText(tr("Synchronisation DAW","DAW synchronization"),title,juce::Justification::centredLeft,1);return;}
    if(page.getSelectedId()==6){g.setColour(panel);g.fillRoundedRectangle(score.toFloat(),8);auto title=score.withHeight(39).withTrimmedRight(289).reduced(13,0);g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(17.f,juce::Font::bold));g.drawFittedText(tr("Expression cinématique","Cinematic expression"),title,juce::Justification::centredLeft,1);return;}
    if(page.getSelectedId()==5){g.setColour(panel);g.fillRoundedRectangle(score.toFloat(),8);auto title=score.withHeight(39).withTrimmedRight(289).reduced(13,0);g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(17.f,juce::Font::bold));g.drawText(tr("Instruments","Instruments"),title,juce::Justification::centredLeft);return;}
    if(page.getSelectedId()==4){g.setColour(panel);g.fillRoundedRectangle(score.toFloat(),8);auto title=score.withHeight(39).withTrimmedRight(289).reduced(13,0);g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(17.f,juce::Font::bold));g.drawText("Piano Roll",title,juce::Justification::centredLeft);return;}
    auto timeline=score;g.setColour(panel);g.fillRoundedRectangle(timeline.toFloat(),8);auto title=timeline.removeFromTop(39);title.removeFromRight(289);g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(17.f,juce::Font::bold));g.drawText(tr("Partition orchestrale","Orchestral score"),title.reduced(13,0),juce::Justification::centredLeft);
    auto grid=maestro::barGrid(view.piece);if(grid.size()<2)return;const float end=float(grid.back());auto ruler=timeline.removeFromTop(24);ruler.removeFromLeft(130);g.setFont(juce::FontOptions(10.f));g.setColour(muted);
    size_t interval=std::max<size_t>(1,(grid.size()+11)/12);
    for(size_t i=0;i+1<grid.size();i+=interval){int x=ruler.getX()+int(ruler.getWidth()*grid[i]/end);g.drawText(juce::String(int(i+1)),x+3,ruler.getY(),28,22,juce::Justification::centredLeft);}
    for(size_t i=0;i<maestro::roles.size();++i){auto row=timeline.removeFromTop(timeline.getHeight()/int(maestro::roles.size()-i));g.setColour(border);g.drawHorizontalLine(row.getY(),float(row.getX()),float(row.getRight()));auto label=row.removeFromLeft(130);g.setColour(colours[i]);g.fillRoundedRectangle(float(label.getX()+9),float(label.getY()+9),4.f,float(std::max(1,label.getHeight()-18)),2.f);g.setFont(juce::FontOptions(13.f,juce::Font::bold));g.drawText(utf(view.french?maestro::roles[i].french:maestro::roles[i].english),label.reduced(21,0),juce::Justification::centredLeft);g.setColour(background);g.fillRect(row.reduced(1));g.setColour(border);for(size_t b=0;b+1<grid.size();b+=interval)g.drawVerticalLine(row.getX()+int(row.getWidth()*grid[b]/end),float(row.getY()),float(row.getBottom()));g.setColour(colours[i]);
        for(auto note:view.articulated[i].notes){auto n=note.note;float x=row.getX()+row.getWidth()*n.tick/end,w=std::max(1.0f,row.getWidth()*n.duration/end),y=row.getY()+3.f+(127-n.pitch)/127.f*(row.getHeight()-8.f);g.fillRoundedRectangle(x,y,w,3.f,1.f);}
    }
}
juce::String MaestroEditor::keyLabel(const maestro::KeyEstimate& k)const {
    if(k.mode==maestro::Mode::Unknown)return tr("Indéterminée","Unknown");
    return utf(maestro::pitchName(k.root))+(k.mode==maestro::Mode::Major?tr(" majeur"," major"):tr(" mineur"," minor"));
}
juce::String MaestroEditor::chordLabel(const maestro::ChordSpan& c)const {
    if(c.root<0)return "—";
    auto s=utf(maestro::pitchName(c.root))+utf(maestro::chordSuffix(c.quality));
    if(c.bass>=0&&c.bass!=c.root)s+=juce::String("/")+utf(maestro::pitchName(c.bass));
    return s;
}
void MaestroEditor::paintAnalysis(juce::Graphics& g){
    const auto& a=view.analysis;auto timeline=score;g.setColour(panel);g.fillRoundedRectangle(timeline.toFloat(),8);
    auto title=timeline.removeFromTop(39);title.removeFromRight(289);g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(17.f,juce::Font::bold));g.drawText(tr("Analyse musicale","Musical analysis"),title.reduced(13,0),juce::Justification::centredLeft);
    auto summary=timeline.removeFromTop(34).reduced(12,1);g.setColour(copper);g.setFont(juce::FontOptions(13.f,juce::Font::bold));
    auto key=keyLabel(a.globalKey);if(a.globalKey.mode!=maestro::Mode::Unknown)key+="  ("+juce::String(int(a.globalKey.confidence*100))+" %)";
    g.drawFittedText(key+"   •   "+juce::String(int(a.phrases.size()))+tr(" phrases"," phrases"),summary,juce::Justification::centredLeft,1);
    if(!a.usable||a.end<=0)return;
    const auto end=float(a.end);auto ruler=timeline.removeFromTop(24);ruler.removeFromLeft(130);
    auto grid=maestro::barGrid(view.piece);g.setColour(muted);g.setFont(juce::FontOptions(10.f));size_t interval=std::max<size_t>(1,(grid.size()+11)/12);
    for(size_t i=0;i+1<grid.size();i+=interval){int x=ruler.getX()+int(ruler.getWidth()*grid[i]/end);g.drawText(juce::String(int(i+1)),x+3,ruler.getY(),24,22,juce::Justification::centredLeft);}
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
    if(page.getSelectedId()==3){
        auto r=score;r.removeFromTop(152);r.removeFromLeft(130);if(!r.contains(event.getPosition())||r.getWidth()<=0)return;
        int role=std::clamp((event.y-r.getY())*int(maestro::roles.size())/std::max(1,r.getHeight()),0,int(maestro::roles.size())-1);
        int tick=int(float(event.x-r.getX())/r.getWidth()*maestro::endTick(view.piece));const auto& track=view.articulated[size_t(role)];
        for(auto n:track.notes)if(n.note.tick<=tick&&tick<n.note.tick+n.note.duration){status.setText(utf(maestro::articulationName(n.articulation,view.french))+"  •  "+tr("Vélocité : ","Velocity: ")+juce::String(n.note.velocity),juce::dontSendNotification);return;}
        return;
    }
    if(page.getSelectedId()!=2||!view.analysis.usable)return;
    auto r=score;r.removeFromTop(97);r.removeFromLeft(130);
    if(!r.contains(event.getPosition())||r.getWidth()<=0)return;
    int tick=int(float(event.x-r.getX())/r.getWidth()*view.analysis.end);
    const auto& a=view.analysis;juce::String message=tr("Accord non déterminé","Chord undetermined");
    for(auto c:a.chords)if(tick>=c.start&&tick<c.end&&c.root>=0){message=chordLabel(c)+"  •  "+tr("Confiance : ","Confidence: ")+juce::String(int(c.confidence*100))+" %";if(c.inversion>=0){message+="  •  "+tr("Renversement : ","Inversion: ")+juce::String(c.inversion);}break;}
    for(auto k:a.keys)if(tick>=k.start&&tick<k.end&&k.key.mode!=maestro::Mode::Unknown){message+="  •  "+keyLabel(k.key);break;}
    status.setText(message,juce::dontSendNotification);
}
void MaestroEditor::refreshMapping(){
    int r=mapRole.getSelectedId()-1,a=mapArt.getSelectedId()-1;
    if(r>=0&&r<int(maestro::roles.size())&&a>=0&&a<int(maestro::articulationCount))mapNote.setValue(view.articulationSettings.keys[size_t(r)][size_t(a)],juce::dontSendNotification);
}
void MaestroEditor::updateArticulationControls(){
    bool visible=page.getSelectedId()==3;artEnabled.setVisible(visible);expressionEnabled.setVisible(visible);mapRole.setVisible(visible);mapArt.setVisible(visible);mapNote.setVisible(visible);applyKey.setVisible(visible);midiPanel.setVisible(page.getSelectedId()==4);instrumentPanel.setVisible(page.getSelectedId()==5);performancePanel.setVisible(page.getSelectedId()==6);dawPanel.setVisible(page.getSelectedId()==7);scorePanel.setVisible(page.getSelectedId()==8);presetPanel.setVisible(page.getSelectedId()==9);
}
void MaestroEditor::paintArticulations(juce::Graphics& g){
    auto timeline=score;g.setColour(panel);g.fillRoundedRectangle(timeline.toFloat(),8);auto title=timeline.removeFromTop(39);title.removeFromRight(289);g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(17.f,juce::Font::bold));g.drawText(tr("Articulations","Articulations"),title.reduced(13,0),juce::Justification::centredLeft);
    timeline.removeFromTop(31);auto hint=timeline.removeFromTop(24).reduced(13,0);g.setColour(muted);g.setFont(juce::FontOptions(11.f));g.drawFittedText(tr("Keyswitch MIDI (-1 = désactivé). Mapper Sustain pour activer les switches.","MIDI keyswitch (-1 = off). Map Sustain to enable switches."),hint,juce::Justification::centredLeft,1);
    timeline.removeFromTop(30);auto summary=timeline.removeFromTop(28).reduced(13,0);
    size_t switchCount=0,ccCount=0;for(const auto& track:view.articulated){switchCount+=track.switches.size();ccCount+=track.expression.size();}
    g.setColour(copper);g.drawFittedText(juce::String(int(switchCount))+" keyswitches  •  "+juce::String(int(ccCount))+" CC11",summary,juce::Justification::centredLeft,1);
    const int end=maestro::endTick(view.piece);if(end<=0)return;
    const std::array<juce::Colour,maestro::articulationCount> artColours{{juce::Colour(0xff83b5df),juce::Colour(0xff83c8ad),juce::Colour(0xffd8a16c),juce::Colour(0xffc6be76),juce::Colour(0xffb3a5dc),juce::Colour(0xffd58382),juce::Colour(0xffe6aa80),juce::Colour(0xffcf90db),juce::Colour(0xff93cad8),juce::Colour(0xff99a9c5)}};
    for(size_t i=0;i<maestro::roles.size();++i){auto row=timeline.removeFromTop(timeline.getHeight()/int(maestro::roles.size()-i));g.setColour(border);g.drawHorizontalLine(row.getY(),float(row.getX()),float(row.getRight()));auto label=row.removeFromLeft(130);g.setColour(colours[i]);g.setFont(juce::FontOptions(12.f,juce::Font::bold));g.drawFittedText(utf(view.french?maestro::roles[i].french:maestro::roles[i].english),label.reduced(10,0),juce::Justification::centredLeft,1);g.setColour(background);g.fillRect(row.reduced(1));
        const auto& track=view.articulated[i];int last=-1;
        for(auto item:track.notes){auto n=item.note;if(n.tick==last)continue;last=n.tick;float x=row.getX()+row.getWidth()*float(n.tick)/end,w=std::max(1.f,row.getWidth()*float(n.duration)/end-1.f);auto c=artColours[size_t(item.articulation)];juce::Rectangle<float> box(x,float(row.getY()+4),w,float(std::max(2,row.getHeight()-8)));g.setColour(c.withAlpha(.35f));g.fillRoundedRectangle(box,3.f);g.setColour(c);g.drawRoundedRectangle(box,3.f,1.f);if(w>44.f){g.setFont(juce::FontOptions(10.f));g.drawFittedText(utf(maestro::articulationName(item.articulation,view.french)),box.toNearestInt().reduced(2,0),juce::Justification::centred,1);}}
        if(!track.expression.empty()){g.setColour(juce::Colours::white.withAlpha(.65f));juce::Path path;bool first=true;for(auto cc:track.expression){float x=row.getX()+row.getWidth()*float(cc.tick)/end,y=row.getBottom()-3.f-float(cc.value)/127.f*(row.getHeight()-6.f);if(first){path.startNewSubPath(x,y);first=false;}else path.lineTo(x,y);}g.strokePath(path,juce::PathStrokeType(1.f));}
    }
}
