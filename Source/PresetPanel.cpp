#include "PresetPanel.h"
#include <algorithm>
namespace {
const auto background=juce::Colour(0xff10151d),line=juce::Colour(0xff354453),copper=juce::Colour(0xffe7ad72),dim=juce::Colour(0xffa4b3c3);
}
PresetPanel::PresetPanel(MaestroProcessor& p):processor(p),browser("Presets",this){
    addAndMakeVisible(browser);browser.setRowHeight(27);browser.setColour(juce::ListBox::backgroundColourId,background);browser.setColour(juce::ListBox::outlineColourId,line);browser.setOutlineThickness(1);
    for(auto* c:{&category,&saveType,&saveCategory})addAndMakeVisible(*c);
    for(auto* t:{&favorites,&regenerate,&recallRack})addAndMakeVisible(*t);
    for(auto* b:{&apply,&favorite,&save,&saveAs,&open,&exportFile})addAndMakeVisible(*b);
    addAndMakeVisible(search);addAndMakeVisible(name);name.setInputRestrictions(80);
    for(auto* l:{&detail,&status}){addAndMakeVisible(*l);l->setColour(juce::Label::textColourId,dim);l->setFont(juce::FontOptions(12.f));}
    apply.setColour(juce::TextButton::buttonColourId,copper);apply.setColour(juce::TextButton::textColourOffId,background);
    search.onTextChange=[this]{filter();};category.onChange=[this]{filter();};favorites.onClick=[this]{filter();};
    favorite.onClick=[this]{favoriteSelected();};apply.onClick=[this]{applySelected();};save.onClick=[this]{saveCurrent(true);};saveAs.onClick=[this]{saveCurrent(false);};open.onClick=[this]{chooseFile(false);};exportFile.onClick=[this]{chooseFile(true);};
    regenerate.setToggleState(false,juce::dontSendNotification);recallRack.setToggleState(false,juce::dontSendNotification);
    translate();reload();
}
juce::String PresetPanel::tr(const char* fr,const char* en)const{return juce::String::fromUTF8(french?fr:en);}
void PresetPanel::translate(){
    auto current=category.getSelectedId();category.clear(juce::dontSendNotification);category.addItem(tr("Toutes catégories","All categories"),1);
    int sc=saveCategory.getSelectedId();saveCategory.clear(juce::dontSendNotification);
    for(int i=0;i<int(maestro::PresetCategory::Count);++i){auto n=juce::String::fromUTF8(maestro::categoryName(maestro::PresetCategory(i),french));category.addItem(n,i+2);saveCategory.addItem(n,i+1);}
    category.setSelectedId(current?current:1,juce::dontSendNotification);saveCategory.setSelectedId(sc?sc:int(maestro::PresetCategory::User)+1,juce::dontSendNotification);
    int st=saveType.getSelectedId();saveType.clear(juce::dontSendNotification);saveType.addItem(tr("Réglages musicaux","Musical settings"),1);saveType.addItem(tr("Articulations + expression","Articulation + expression"),2);saveType.addItem(tr("Rack seul","Rack only"),3);saveType.addItem(tr("Configuration complète","Full configuration"),4);saveType.setSelectedId(st?st:1,juce::dontSendNotification);
    search.setTextToShowWhenEmpty(tr("Recherche…","Search…"),dim);name.setTextToShowWhenEmpty(tr("Nom du preset","Preset name"),dim);
    favorites.setButtonText(tr("Favoris","Favorites"));regenerate.setButtonText(tr("Régénérer les pistes non verrouillées","Regenerate unlocked tracks"));regenerate.setTooltip(tr("Remplace les éditions des pistes non verrouillées et efface l’historique Undo.","Replaces unlocked track edits and clears undo history."));recallRack.setButtonText(tr("Rappeler le rack","Recall rack"));recallRack.setTooltip(tr("Remplace le rack actuel. Les instruments doivent être restaurés manuellement.","Replaces the current rack. Instruments must be restored manually."));
    apply.setButtonText(tr("Appliquer","Apply"));favorite.setButtonText(tr("Favori","Favorite"));save.setButtonText(tr("Enregistrer","Save"));saveAs.setButtonText(tr("Enregistrer sous","Save as"));open.setButtonText(tr("Importer","Import"));exportFile.setButtonText(tr("Exporter","Export"));
}
void PresetPanel::updateLanguage(bool f){if(f==french)return;auto id=selected()?selected()->id:juce::String();french=f;translate();reload(id);}
int PresetPanel::getNumRows(){return int(visibleEntries.size());}
const PresetStore::Entry* PresetPanel::selected()const{int r=browser.getSelectedRow();return r>=0&&r<int(visibleEntries.size())?&visibleEntries[size_t(r)]:nullptr;}
void PresetPanel::paintListBoxItem(int row,juce::Graphics& g,int width,int height,bool selectedRow){
    if(row<0||row>=int(visibleEntries.size()))return;const auto& e=visibleEntries[size_t(row)];if(selectedRow){g.setColour(copper.withAlpha(.16f));g.fillAll();}
    auto r=juce::Rectangle<int>(0,0,width,height);g.setColour(line);g.drawHorizontalLine(height-1,0,float(width));g.setColour(e.favorite?copper:dim);g.setFont(juce::FontOptions(12.f));g.drawText(e.favorite?juce::String::fromUTF8("★"):juce::String::fromUTF8("☆"),r.removeFromLeft(25),juce::Justification::centred);
    auto tag=r.removeFromRight(85).reduced(3);g.setColour(dim);g.drawFittedText(e.factory?tr("Usine","Factory"):tr("Utilisateur","User"),tag,juce::Justification::centredRight,1);
    g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(13.f));g.drawFittedText(e.name,r.reduced(3,0),juce::Justification::centredLeft,1);
}
juce::String PresetPanel::scopeLabel(uint8_t scope)const{
    juce::StringArray a;if(scope&maestro::PresetOrchestration)a.add(tr("Orchestration","Orchestration"));if(scope&maestro::PresetArticulation)a.add(tr("Articulations","Articulations"));if(scope&maestro::PresetExpression)a.add(tr("Expression","Expression"));if(scope&maestro::PresetKeys)a.add(tr("Mappings","Mappings"));if(scope&maestro::PresetRack)a.add("Rack");
    return a.joinIntoString(juce::String::fromUTF8(" • "));
}
void PresetPanel::selectedRowsChanged(int){
    if(updating)return;auto* e=selected();apply.setEnabled(e!=nullptr);favorite.setEnabled(e!=nullptr);save.setEnabled(e&&!e->factory);exportFile.setEnabled(e!=nullptr);
    if(!e){detail.setText({},juce::dontSendNotification);recallRack.setEnabled(false);regenerate.setEnabled(false);return;}
    name.setText(e->name,false);saveCategory.setSelectedId(int(e->category)+1,juce::dontSendNotification);
    int type=(e->scope&maestro::PresetRack)?((e->scope&maestro::presetMusical)?4:3):((e->scope&maestro::PresetOrchestration)?1:2);saveType.setSelectedId(type,juce::dontSendNotification);
    recallRack.setEnabled(bool(e->scope&maestro::PresetRack));recallRack.setToggleState(e->scope==maestro::PresetRack,juce::dontSendNotification);regenerate.setEnabled(bool(e->scope&maestro::PresetOrchestration));
    favorite.setButtonText(e->favorite?tr("Retirer favori","Unfavorite"):tr("Favori","Favorite"));detail.setText(scopeLabel(e->scope),juce::dontSendNotification);
}
void PresetPanel::reload(const juce::String& preferred){entries=store.list(french);filter(preferred);}
void PresetPanel::filter(const juce::String& preferred){
    juce::String id=preferred;if(id.isEmpty()&&selected())id=selected()->id;visibleEntries.clear();
    auto needle=search.getText().trim();int cat=category.getSelectedId()-2;
    for(auto e:entries)if((cat<0||int(e.category)==cat)&&(!favorites.getToggleState()||e.favorite)&&(needle.isEmpty()||(e.name+" "+juce::String::fromUTF8(maestro::categoryName(e.category,french))).containsIgnoreCase(needle)))visibleEntries.push_back(e);
    updating=true;browser.updateContent();int target=-1;for(size_t i=0;i<visibleEntries.size();++i)if(visibleEntries[i].id==id){target=int(i);break;}
    if(target<0&&!visibleEntries.empty())target=0;browser.deselectAllRows();if(target>=0)browser.selectRow(target);updating=false;selectedRowsChanged(target);browser.repaint();
}
void PresetPanel::favoriteSelected(){auto* e=selected();if(!e)return;auto id=e->id;if(store.toggleFavorite(id))reload(id);else status.setText(tr("Écriture impossible","Cannot write"),juce::dontSendNotification);}
void PresetPanel::applySelected(){
    auto* e=selected();if(!e)return;PresetStore::Payload p;if(!store.read(*e,p)){status.setText(tr("Preset invalide ou inaccessible","Invalid or inaccessible preset"),juce::dontSendNotification);return;}
    const bool withRack=(p.config.scope&maestro::PresetRack)&&recallRack.getToggleState();
    if(!(p.config.scope&maestro::presetMusical)&&!withRack){status.setText(tr("Activer Rappeler le rack","Enable Recall rack"),juce::dontSendNotification);return;}
    if(!processor.applyPreset(p.config,regenerate.getToggleState()))return;
    if(withRack&&p.root)processor.rack->read(*p.root);
    if(changed)changed();
    status.setText(withRack?tr("Appliqué — restaurer les instruments dans le rack","Applied — restore instruments in rack"):((p.config.scope&maestro::PresetOrchestration)&&!regenerate.getToggleState()?tr("Réglages appliqués — Orchestrer pour régénérer","Settings applied — Orchestrate to regenerate"):tr("Appliqué — composition source conservée","Applied — source composition preserved")),juce::dontSendNotification);
}
void PresetPanel::saveCurrent(bool overwrite){
    auto* e=selected();if(overwrite&&(!e||e->factory))return;auto id=overwrite?e->id:juce::String();
    PresetStore::Payload p;p.name=name.getText().trim();p.category=maestro::PresetCategory(std::clamp(saveCategory.getSelectedId()-1,0,int(maestro::PresetCategory::Count)-1));p.config=processor.capturePreset();
    switch(saveType.getSelectedId()){case 2:p.config.scope=maestro::PresetArticulation|maestro::PresetExpression|maestro::PresetKeys;break;case 3:p.config.scope=maestro::PresetRack;break;case 4:p.config.scope=maestro::presetMusical|maestro::PresetRack;break;default:p.config.scope=maestro::presetMusical;break;}
    try {if(p.config.scope&maestro::PresetRack){p.root=std::make_unique<juce::XmlElement>("MaestroPreset");processor.rack->save(*p.root);}}
    catch(...){status.setText(tr("État du rack inaccessible","Rack state unavailable"),juce::dontSendNotification);return;}
    juce::String written;if(!store.save(p,id,written)){status.setText(tr("Enregistrement impossible — vérifier nom et état du rack","Cannot save — check name and rack state"),juce::dontSendNotification);return;}
    category.setSelectedId(1,juce::dontSendNotification);favorites.setToggleState(false,juce::dontSendNotification);search.setText({},false);reload(written);status.setText(tr("Preset enregistré","Preset saved"),juce::dontSendNotification);
}
void PresetPanel::chooseFile(bool exporting){
    if(chooser)return;auto* e=selected();if(exporting&&!e)return;
    auto id=e?e->id:juce::String();auto file=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Liberty-Maestro.maestropreset");
    chooser=std::make_unique<juce::FileChooser>(exporting?tr("Exporter le preset","Export preset"):tr("Importer un preset","Import preset"),file,"*.maestropreset");
    auto flags=exporting?(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting):(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles);
    juce::Component::SafePointer<PresetPanel> safe(this);chooser->launchAsync(flags,[safe,id,exporting](const juce::FileChooser& f){
        if(!safe)return;auto selectedFile=f.getResult();if(selectedFile!=juce::File()){PresetStore::Payload p;bool ok=false;
            if(exporting){auto it=std::find_if(safe->entries.begin(),safe->entries.end(),[&](const auto& x){return x.id==id;});ok=it!=safe->entries.end()&&safe->store.read(*it,p)&&safe->store.writeFile(selectedFile.withFileExtension(".maestropreset"),p);}
            else{juce::String written;ok=safe->store.readFile(selectedFile,p)&&safe->store.save(p,{},written);if(ok){safe->category.setSelectedId(1,juce::dontSendNotification);safe->favorites.setToggleState(false,juce::dontSendNotification);safe->search.setText({},false);safe->reload(written);}}
            safe->status.setText(ok?safe->tr("Opération terminée","Operation completed"):safe->tr("Fichier invalide ou inaccessible","Invalid or inaccessible file"),juce::dontSendNotification);
        }safe->chooser.reset();
    });
}
void PresetPanel::resized(){
    auto a=getLocalBounds().reduced(5);auto row=a.removeFromTop(31);category.setBounds(row.removeFromLeft(135).reduced(2,2));favorites.setBounds(row.removeFromRight(88).reduced(1));search.setBounds(row.reduced(2,2));
    status.setBounds(a.removeFromBottom(22));row=a.removeFromBottom(32);saveAs.setBounds(row.removeFromRight(116).reduced(2,2));save.setBounds(row.removeFromRight(90).reduced(2,2));open.setBounds(row.removeFromLeft(76).reduced(2,2));exportFile.setBounds(row.removeFromLeft(76).reduced(2,2));
    row=a.removeFromBottom(31);saveType.setBounds(row.removeFromRight(156).reduced(2,2));saveCategory.setBounds(row.removeFromRight(104).reduced(2,2));name.setBounds(row.reduced(2,2));
    row=a.removeFromBottom(31);regenerate.setBounds(row.removeFromLeft(250).reduced(2,1));recallRack.setBounds(row.reduced(2,1));
    row=a.removeFromBottom(32);apply.setBounds(row.removeFromRight(84).reduced(2,2));favorite.setBounds(row.removeFromRight(105).reduced(2,2));detail.setBounds(row.reduced(3,1));
    browser.setBounds(a.reduced(2,2));
}
