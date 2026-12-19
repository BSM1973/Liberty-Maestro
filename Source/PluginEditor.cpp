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
    for(auto* b:{&importButton,&demoButton,&generateButton,&exportButton})addAndMakeVisible(*b);
    generateButton.setColour(juce::TextButton::buttonColourId,copper);generateButton.setColour(juce::TextButton::textColourOffId,background);
    for(auto* c:{&language,&style})addAndMakeVisible(*c);
    language.addItem("FR",1);language.addItem("EN",2);
    for(auto* s:{&intensity,&density,&variation}){addAndMakeVisible(*s);s->setSliderStyle(juce::Slider::LinearHorizontal);s->setTextBoxStyle(juce::Slider::TextBoxRight,false,48,24);s->setRange(0,100,1);s->setTextValueSuffix(" %");}
    for(auto* l:{&styleLabel,&intensityLabel,&densityLabel,&variationLabel,&status}){addAndMakeVisible(*l);l->setColour(juce::Label::textColourId,muted);}
    importButton.onClick=[this]{chooseFile(false);};exportButton.onClick=[this]{chooseFile(true);};
    demoButton.onClick=[this]{processor.loadDemo();refresh();status.setText(tr("Démo chargée","Demo loaded"),juce::dontSendNotification);};
    generateButton.onClick=[this]{processor.regenerate({maestro::Style(std::max(0,style.getSelectedId()-1)),int(intensity.getValue()),int(density.getValue()),int(variation.getValue())});refresh();status.setText(tr("Orchestration générée","Orchestration generated"),juce::dontSendNotification);};
    language.onChange=[this]{processor.setFrench(language.getSelectedId()==1);view.french=language.getSelectedId()==1;translate();repaint();};
    view=processor.snapshot();refresh();setResizable(true,true);setResizeLimits(850,600,1700,1100);setSize(1120,680);
}
juce::String MaestroEditor::tr(const char* fr,const char* en) const{return utf(view.french?fr:en);}
void MaestroEditor::translate(){
    importButton.setButtonText(tr("Importer MIDI","Import MIDI"));demoButton.setButtonText(tr("Démo","Demo"));generateButton.setButtonText(tr("Orchestrer","Orchestrate"));exportButton.setButtonText(tr("Exporter MIDI","Export MIDI"));
    styleLabel.setText(tr("Style","Style"),juce::dontSendNotification);intensityLabel.setText(tr("Intensité","Intensity"),juce::dontSendNotification);densityLabel.setText(tr("Densité","Density"),juce::dontSendNotification);variationLabel.setText(tr("Variation rythmique","Rhythmic variation"),juce::dontSendNotification);
    const int selected=style.getSelectedId();style.clear(juce::dontSendNotification);style.addItem(tr("Cinématique","Cinematic"),1);style.addItem(tr("Chambre","Chamber"),2);style.addItem(tr("Épique","Epic"),3);style.addItem(tr("Hybride","Hybrid"),4);style.setSelectedId(selected>0?selected:int(view.settings.style)+1,juce::dontSendNotification);
    status.setText(tr("Prêt — préécoute native prévue ultérieurement","Ready — native preview planned later"),juce::dontSendNotification);
}
void MaestroEditor::refresh(){
    view=processor.snapshot();language.setSelectedId(view.french?1:2,juce::dontSendNotification);
    translate();style.setSelectedId(int(view.settings.style)+1,juce::dontSendNotification);intensity.setValue(view.settings.intensity,juce::dontSendNotification);density.setValue(view.settings.density,juce::dontSendNotification);variation.setValue(view.settings.variation,juce::dontSendNotification);repaint();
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
    generateButton.setBounds(sidebar.removeFromTop(40).reduced(0,2));area.removeFromLeft(10);score=area.reduced(2);
}
void MaestroEditor::paint(juce::Graphics& g){
    g.fillAll(background);g.setColour(copper);g.setFont(juce::FontOptions(24.0f,juce::Font::bold));g.drawText("LIBERTY MAESTRO",24,18,390,31,juce::Justification::centredLeft);
    g.setColour(muted);g.setFont(juce::FontOptions(11.0f));g.drawText("LIBERTY MUSIC SOFTWARE  /  v0.2",25,49,360,16,juce::Justification::centredLeft);
    auto side=juce::Rectangle<int>(18,82,235,getHeight()-154);g.setColour(panel);g.fillRoundedRectangle(side.toFloat(),8);g.setColour(muted);g.setFont(juce::FontOptions(13.f,juce::Font::bold));g.drawText(tr("COMPOSITION SOURCE","SOURCE COMPOSITION"),30,94,211,22,juce::Justification::centredLeft);
    g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(15.f));g.drawFittedText(view.name,30,119,205,36,juce::Justification::centredLeft,2);
    g.setColour(muted);g.setFont(juce::FontOptions(12.f));g.drawText(juce::String(int(view.piece.notes.size()))+" notes  •  "+juce::String(view.piece.ppq)+" PPQ",30,159,205,20,juce::Justification::centredLeft);
    auto timeline=score;g.setColour(panel);g.fillRoundedRectangle(timeline.toFloat(),8);auto title=timeline.removeFromTop(39);g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(17.f,juce::Font::bold));g.drawText(tr("Partition orchestrale","Orchestral score"),title.reduced(13,0),juce::Justification::centredLeft);
    auto grid=maestro::barGrid(view.piece);if(grid.size()<2)return;const float end=float(grid.back());auto ruler=timeline.removeFromTop(24);ruler.removeFromLeft(130);g.setFont(juce::FontOptions(10.f));g.setColour(muted);
    size_t interval=std::max<size_t>(1,(grid.size()+11)/12);
    for(size_t i=0;i+1<grid.size();i+=interval){int x=ruler.getX()+int(ruler.getWidth()*grid[i]/end);g.drawText(juce::String(int(i+1)),x+3,ruler.getY(),28,22,juce::Justification::centredLeft);}
    for(size_t i=0;i<maestro::roles.size();++i){auto row=timeline.removeFromTop(timeline.getHeight()/int(maestro::roles.size()-i));g.setColour(border);g.drawHorizontalLine(row.getY(),float(row.getX()),float(row.getRight()));auto label=row.removeFromLeft(130);g.setColour(colours[i]);g.fillRoundedRectangle(float(label.getX()+9),float(label.getY()+9),4.f,float(std::max(1,label.getHeight()-18)),2.f);g.setFont(juce::FontOptions(13.f,juce::Font::bold));g.drawText(utf(view.french?maestro::roles[i].french:maestro::roles[i].english),label.reduced(21,0),juce::Justification::centredLeft);g.setColour(background);g.fillRect(row.reduced(1));g.setColour(border);for(size_t b=0;b+1<grid.size();b+=interval)g.drawVerticalLine(row.getX()+int(row.getWidth()*grid[b]/end),float(row.getY()),float(row.getBottom()));g.setColour(colours[i]);
        for(auto n:view.arrangement[i]){float x=row.getX()+row.getWidth()*n.tick/end,w=std::max(1.0f,row.getWidth()*n.duration/end),y=row.getY()+3.f+(127-n.pitch)/127.f*(row.getHeight()-8.f);g.fillRoundedRectangle(x,y,w,3.f,1.f);}
    }
}
