#include "PluginEditor.h"
#include <algorithm>
namespace {
const auto background=juce::Colour(0xff10151d), panel=juce::Colour(0xff19232f), border=juce::Colour(0xff354453), copper=juce::Colour(0xffe7ad72), muted=juce::Colour(0xffa4b3c3);
const std::array<juce::Colour,7> colours{{juce::Colour(0xff83b5df),juce::Colour(0xffd8a16c),juce::Colour(0xff83c8ad),juce::Colour(0xffb3a5dc),juce::Colour(0xff77a7af),juce::Colour(0xffd58382),juce::Colour(0xffc6be76)}};
juce::String utf(const char* s){return juce::String::fromUTF8(s);}
}
MaestroEditor::MaestroEditor(MaestroProcessor& p):AudioProcessorEditor(p),processor(p){
    theme.setColour(juce::TextButton::buttonColourId,panel);theme.setColour(juce::TextButton::textColourOffId,juce::Colours::white);
    theme.setColour(juce::ComboBox::backgroundColourId,panel);theme.setColour(juce::ComboBox::outlineColourId,border);theme.setColour(juce::ComboBox::textColourId,juce::Colours::white);
    theme.setColour(juce::PopupMenu::backgroundColourId,panel);theme.setColour(juce::PopupMenu::highlightedBackgroundColourId,copper.darker());
    theme.setColour(juce::Slider::trackColourId,copper);theme.setColour(juce::Slider::thumbColourId,copper);theme.setColour(juce::Slider::backgroundColourId,border);
    setLookAndFeel(&theme);
    for(auto* b:{&importButton,&demoButton,&generateButton,&exportButton,&analysisButton})addAndMakeVisible(*b);
    generateButton.setColour(juce::TextButton::buttonColourId,copper);generateButton.setColour(juce::TextButton::textColourOffId,background);
    for(auto* c:{&language,&style,&engine})addAndMakeVisible(*c);
    language.addItem("FR",1);language.addItem("EN",2);
    for(auto* s:{&intensity,&density,&variation}){addAndMakeVisible(*s);s->setSliderStyle(juce::Slider::LinearHorizontal);s->setTextBoxStyle(juce::Slider::TextBoxRight,false,48,24);s->setRange(0,100,1);s->setTextValueSuffix(" %");}
    for(auto* l:{&styleLabel,&intensityLabel,&densityLabel,&variationLabel,&status}){addAndMakeVisible(*l);l->setColour(juce::Label::textColourId,muted);}
    analysisButton.onClick=[this]{showingAnalysis=!showingAnalysis;translate();repaint();};
    importButton.onClick=[this]{chooseFile(false);};exportButton.onClick=[this]{chooseFile(true);};
    demoButton.onClick=[this]{processor.loadDemo();refresh();status.setText(tr("Démo chargée","Demo loaded"),juce::dontSendNotification);};
    generateButton.onClick=[this]{processor.regenerate({maestro::Style(std::max(0,style.getSelectedId()-1)),int(intensity.getValue()),int(density.getValue()),int(variation.getValue())},engine.getSelectedId()!=2);refresh();status.setText(tr("Orchestration générée","Orchestration generated"),juce::dontSendNotification);};
    engine.onChange=[this]{generateButton.onClick();};
    language.onChange=[this]{processor.setFrench(language.getSelectedId()==1);view.french=language.getSelectedId()==1;translate();repaint();};
    view=processor.snapshot();refresh();setResizable(true,true);setResizeLimits(850,600,1700,1100);setSize(1120,680);
}
juce::String MaestroEditor::tr(const char* fr,const char* en) const{return utf(view.french?fr:en);}
void MaestroEditor::translate(){
    importButton.setButtonText(tr("Importer MIDI","Import MIDI"));demoButton.setButtonText(tr("Démo","Demo"));generateButton.setButtonText(tr("Orchestrer","Orchestrate"));exportButton.setButtonText(tr("Exporter MIDI","Export MIDI"));
    analysisButton.setButtonText(showingAnalysis?tr("Orchestration","Orchestration"):tr("Analyse MIDI","MIDI Analysis"));
    const int selectedEngine=engine.getSelectedId();engine.clear(juce::dontSendNotification);engine.addItem(tr("Moteur Pro","Pro Engine"),1);engine.addItem(tr("Classique","Classic Engine"),2);engine.setSelectedId(selectedEngine>0?selectedEngine:(view.professional?1:2),juce::dontSendNotification);
    styleLabel.setText(tr("Style","Style"),juce::dontSendNotification);intensityLabel.setText(tr("Intensité","Intensity"),juce::dontSendNotification);densityLabel.setText(tr("Densité","Density"),juce::dontSendNotification);variationLabel.setText(tr("Variation rythmique","Rhythmic variation"),juce::dontSendNotification);
    const int selected=style.getSelectedId();style.clear(juce::dontSendNotification);style.addItem(tr("Cinématique","Cinematic"),1);style.addItem(tr("Chambre","Chamber"),2);style.addItem(tr("Épique","Epic"),3);style.addItem(tr("Hybride","Hybrid"),4);style.setSelectedId(selected>0?selected:int(view.settings.style)+1,juce::dontSendNotification);
    status.setText(tr("Prêt — préécoute native prévue ultérieurement","Ready — native preview planned later"),juce::dontSendNotification);
}
void MaestroEditor::refresh(){
    view=processor.snapshot();language.setSelectedId(view.french?1:2,juce::dontSendNotification);
    translate();engine.setSelectedId(view.professional?1:2,juce::dontSendNotification);style.setSelectedId(int(view.settings.style)+1,juce::dontSendNotification);intensity.setValue(view.settings.intensity,juce::dontSendNotification);density.setValue(view.settings.density,juce::dontSendNotification);variation.setValue(view.settings.variation,juce::dontSendNotification);repaint();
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
    generateButton.setBounds(sidebar.removeFromTop(40).reduced(0,2));area.removeFromLeft(10);score=area.reduced(2);analysisButton.setBounds(score.getRight()-144,score.getY()+5,133,29);engine.setBounds(score.getRight()-281,score.getY()+5,128,29);
}
void MaestroEditor::paint(juce::Graphics& g){
    g.fillAll(background);g.setColour(copper);g.setFont(juce::FontOptions(24.0f,juce::Font::bold));g.drawText("LIBERTY MAESTRO",24,18,390,31,juce::Justification::centredLeft);
    g.setColour(muted);g.setFont(juce::FontOptions(11.0f));g.drawText("LIBERTY MUSIC SOFTWARE  /  v0.4",25,49,360,16,juce::Justification::centredLeft);
    auto side=juce::Rectangle<int>(18,82,235,getHeight()-154);g.setColour(panel);g.fillRoundedRectangle(side.toFloat(),8);g.setColour(muted);g.setFont(juce::FontOptions(13.f,juce::Font::bold));g.drawText(tr("COMPOSITION SOURCE","SOURCE COMPOSITION"),30,94,211,22,juce::Justification::centredLeft);
    g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(15.f));g.drawFittedText(view.name,30,119,205,36,juce::Justification::centredLeft,2);
    g.setColour(muted);g.setFont(juce::FontOptions(12.f));g.drawText(juce::String(int(view.piece.notes.size()))+" notes  •  "+juce::String(view.piece.ppq)+" PPQ",30,159,205,20,juce::Justification::centredLeft);
    if(showingAnalysis){paintAnalysis(g);return;}
    auto timeline=score;g.setColour(panel);g.fillRoundedRectangle(timeline.toFloat(),8);auto title=timeline.removeFromTop(39);title.removeFromRight(289);g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(17.f,juce::Font::bold));g.drawText(tr("Partition orchestrale","Orchestral score"),title.reduced(13,0),juce::Justification::centredLeft);
    auto grid=maestro::barGrid(view.piece);if(grid.size()<2)return;const float end=float(grid.back());auto ruler=timeline.removeFromTop(24);ruler.removeFromLeft(130);g.setFont(juce::FontOptions(10.f));g.setColour(muted);
    size_t interval=std::max<size_t>(1,(grid.size()+11)/12);
    for(size_t i=0;i+1<grid.size();i+=interval){int x=ruler.getX()+int(ruler.getWidth()*grid[i]/end);g.drawText(juce::String(int(i+1)),x+3,ruler.getY(),28,22,juce::Justification::centredLeft);}
    for(size_t i=0;i<maestro::roles.size();++i){auto row=timeline.removeFromTop(timeline.getHeight()/int(maestro::roles.size()-i));g.setColour(border);g.drawHorizontalLine(row.getY(),float(row.getX()),float(row.getRight()));auto label=row.removeFromLeft(130);g.setColour(colours[i]);g.fillRoundedRectangle(float(label.getX()+9),float(label.getY()+9),4.f,float(std::max(1,label.getHeight()-18)),2.f);g.setFont(juce::FontOptions(13.f,juce::Font::bold));g.drawText(utf(view.french?maestro::roles[i].french:maestro::roles[i].english),label.reduced(21,0),juce::Justification::centredLeft);g.setColour(background);g.fillRect(row.reduced(1));g.setColour(border);for(size_t b=0;b+1<grid.size();b+=interval)g.drawVerticalLine(row.getX()+int(row.getWidth()*grid[b]/end),float(row.getY()),float(row.getBottom()));g.setColour(colours[i]);
        for(auto n:view.arrangement[i]){float x=row.getX()+row.getWidth()*n.tick/end,w=std::max(1.0f,row.getWidth()*n.duration/end),y=row.getY()+3.f+(127-n.pitch)/127.f*(row.getHeight()-8.f);g.fillRoundedRectangle(x,y,w,3.f,1.f);}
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
    if(!showingAnalysis||!view.analysis.usable)return;
    auto r=score;r.removeFromTop(97);r.removeFromLeft(130);
    if(!r.contains(event.getPosition())||r.getWidth()<=0)return;
    int tick=int(float(event.x-r.getX())/r.getWidth()*view.analysis.end);
    const auto& a=view.analysis;juce::String message=tr("Accord non déterminé","Chord undetermined");
    for(auto c:a.chords)if(tick>=c.start&&tick<c.end&&c.root>=0){message=chordLabel(c)+"  •  "+tr("Confiance : ","Confidence: ")+juce::String(int(c.confidence*100))+" %";if(c.inversion>=0){message+="  •  "+tr("Renversement : ","Inversion: ")+juce::String(c.inversion);}break;}
    for(auto k:a.keys)if(tick>=k.start&&tick<k.end&&k.key.mode!=maestro::Mode::Unknown){message+="  •  "+keyLabel(k.key);break;}
    status.setText(message,juce::dontSendNotification);
}
