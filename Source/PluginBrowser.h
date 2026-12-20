#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <functional>
#include <array>
#include <vector>
#include <algorithm>
namespace maestro::browser {
inline juce::String key(const juce::PluginDescription& d){return d.pluginFormatName+"|"+d.fileOrIdentifier+"|"+juce::String(d.uniqueId);}
inline juce::String category(const juce::PluginDescription& d){
    if(!d.isInstrument)return d.category.isNotEmpty()?d.category:"Effects";
    auto name=d.name.toLowerCase();
    if(name.contains("kontakt")||name.contains("opus")||name.contains("play")||name.contains("halion")||name.contains("uvi workstation")||name.contains("falcon")||name.contains("sampler")||name.contains("sfz"))return "Samplers / Workstations";
    if(d.category.isEmpty()||d.category=="Synths")return "Instrument (AU)";
    return d.category;
}
inline juce::String vendor(const juce::PluginDescription& d){return d.manufacturerName.isNotEmpty()?d.manufacturerName:"Unknown";}
inline bool matches(const juce::PluginDescription& d,const juce::String& q){
    auto words=juce::StringArray::fromTokens(q," ","");auto all=d.name+" "+vendor(d)+" "+category(d)+" "+d.pluginFormatName;
    for(auto& word:words)if(word.isNotEmpty()&&!all.containsIgnoreCase(word))return false;
    return true;
}
class Browser final:public juce::Component,private juce::ListBoxModel {
public:
    using Selected=std::function<void(const juce::PluginDescription&,bool)>;
    Browser(std::vector<juce::PluginDescription> plugins,bool french,Selected selected):all(std::move(plugins)),fr(french),choose(std::move(selected)),list("Plugins",this){
        for(auto* c:std::array<juce::Component*,10>{&query,&factory,&group,&format,&favoritesOnly,&favorite,&select,&retry,&list,&count})addAndMakeVisible(c);
        query.setTextToShowWhenEmpty(t("Rechercher un instrument, fabricant, catégorie…","Search instrument, manufacturer, category…"),juce::Colour(0xffa4b3c3));
        factory.addItem(t("Tous fabricants","All manufacturers"),1);group.addItem(t("Toutes catégories","All categories"),1);format.addItem(t("Tous formats","All formats"),1);
        juce::StringArray manufacturers,categories,formats;
        for(const auto& d:all)if(d.isInstrument){manufacturers.addIfNotAlreadyThere(vendor(d));categories.addIfNotAlreadyThere(category(d));formats.addIfNotAlreadyThere(d.pluginFormatName);}
        manufacturers.sort(true);categories.sort(true);formats.sort(true);
        for(int i=0;i<manufacturers.size();++i)factory.addItem(manufacturers[i],i+2);
        for(int i=0;i<categories.size();++i)group.addItem(categories[i],i+2);
        for(int i=0;i<formats.size();++i)format.addItem(formats[i],i+2);
        for(auto* c:{&factory,&group,&format}){c->setSelectedId(1,juce::dontSendNotification);c->onChange=[this]{refresh();};}
        favoritesOnly.setButtonText(t("Favoris","Favorites"));favoritesOnly.onClick=[this]{refresh();};
        favorite.setButtonText(t("Favori + / −","Favorite + / −"));favorite.onClick=[this]{toggleFavorite();};
        select.setButtonText(t("Sélectionner","Select"));select.onClick=[this]{pick(false);};
        retry.setButtonText(t("Réessayer ce plugin","Retry this plugin"));retry.onClick=[this]{pick(true);};
        query.onTextChange=[this]{refresh();};list.setRowHeight(34);list.setColour(juce::ListBox::backgroundColourId,juce::Colour(0xff111820));list.setColour(juce::ListBox::outlineColourId,juce::Colour(0xff354453));
        readFavorites();refresh();setSize(900,600);
    }
    ~Browser() override{list.setModel(nullptr);}
    void resized() override{
        auto a=getLocalBounds().reduced(12);query.setBounds(a.removeFromTop(34));a.removeFromTop(6);
        auto filters=a.removeFromTop(34);factory.setBounds(filters.removeFromLeft(filters.getWidth()*36/100).reduced(2));group.setBounds(filters.removeFromLeft(filters.getWidth()*55/100).reduced(2));format.setBounds(filters.removeFromLeft(filters.getWidth()/2).reduced(2));favoritesOnly.setBounds(filters.reduced(2));
        auto footer=a.removeFromBottom(40);favorite.setBounds(footer.removeFromLeft(145).reduced(3));retry.setBounds(footer.removeFromRight(190).reduced(3));select.setBounds(footer.removeFromRight(140).reduced(3));count.setBounds(footer.reduced(3));
        header=a.removeFromTop(26);list.setBounds(a);
    }
    void paint(juce::Graphics& g)override{
        g.fillAll(juce::Colour(0xff17212d));g.setColour(juce::Colour(0xffa4b3c3));g.setFont(juce::FontOptions(12.f));
        auto h=header.reduced(7,0);h.removeFromLeft(28);const int w=h.getWidth();
        g.drawText(t("Instrument","Instrument"),h.removeFromLeft(w*43/100),juce::Justification::centredLeft);
        g.drawText(t("Fabricant","Manufacturer"),h.removeFromLeft(w*29/100),juce::Justification::centredLeft);
        g.drawText(t("Catégorie","Category"),h.removeFromLeft(w*20/100),juce::Justification::centredLeft);
        g.drawText("Format",h,juce::Justification::centredLeft);
    }
private:
    juce::String t(const char* a,const char* b)const{return juce::String::fromUTF8(fr?a:b);}
    juce::File favoriteFile()const{return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Liberty Music Software").getChildFile("Liberty Maestro").getChildFile("browser-favorites.xml");}
    void readFavorites(){stars.clear();if(auto xml=juce::XmlDocument::parse(favoriteFile()))if(xml->hasTagName("Favorites"))for(auto* child=xml->getFirstChildElement();child;child=child->getNextElement())stars.addIfNotAlreadyThere(child->getStringAttribute("id"));}
    void toggleFavorite(){
        int r=list.getSelectedRow();if(r<0||r>=int(rows.size()))return;
        auto id=key(rows[size_t(r)]);
        juce::InterProcessLock lock("LibertyMaestroBrowserFavorites");if(!lock.enter(500))return;
        readFavorites();if(stars.contains(id))stars.removeString(id);else stars.add(id);
        juce::XmlElement xml("Favorites");for(auto& x:stars)xml.createNewChildElement("Favorite")->setAttribute("id",x);
        auto f=favoriteFile();f.getParentDirectory().createDirectory();juce::TemporaryFile temp(f);if(xml.writeTo(temp.getFile()))temp.overwriteTargetFileWithTemporary();lock.exit();refresh();
    }
    void refresh(){
        juce::String keep;int old=list.getSelectedRow();if(old>=0&&old<int(rows.size()))keep=key(rows[size_t(old)]);
        rows.clear();for(const auto& d:all)if(d.isInstrument&&matches(d,query.getText())&&
            (factory.getSelectedId()==1||factory.getText()==vendor(d))&&(group.getSelectedId()==1||group.getText()==category(d))&&
            (format.getSelectedId()==1||format.getText()==d.pluginFormatName)&&(!favoritesOnly.getToggleState()||stars.contains(key(d))))rows.push_back(d);
        std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){int n=vendor(a).compareIgnoreCase(vendor(b));return n?n<0:a.name.compareIgnoreCase(b.name)<0;});
        list.updateContent();int selection=-1;for(int i=0;i<int(rows.size());++i)if(key(rows[size_t(i)])==keep){selection=i;break;}
        if(selection<0&&!rows.empty())selection=0;
        list.deselectAllRows();if(selection>=0)list.selectRow(selection);
        count.setText(juce::String(int(rows.size()))+t(" instruments"," instruments"),juce::dontSendNotification);selectedRowsChanged(selection);list.repaint();
    }
    int getNumRows()override{return int(rows.size());}
    void paintListBoxItem(int r,juce::Graphics& g,int width,int height,bool selected)override{
        if(r<0||r>=int(rows.size()))return;const auto& d=rows[size_t(r)];
        g.fillAll(selected?juce::Colour(0xff394554):r%2?juce::Colour(0xff17212d):juce::Colour(0xff111820));
        auto a=juce::Rectangle<int>(0,0,width,height).reduced(7,0);g.setColour(juce::Colour(0xffe7ad72));g.setFont(juce::FontOptions(14.f));
        g.drawText(stars.contains(key(d))?juce::String::fromUTF8("★"):juce::String::fromUTF8("☆"),a.removeFromLeft(28),juce::Justification::centred);
        int w=a.getWidth();g.setColour(juce::Colours::white);g.setFont(juce::FontOptions(12.5f));
        g.drawFittedText(d.name,a.removeFromLeft(w*43/100).reduced(3,0),juce::Justification::centredLeft,1);
        g.setColour(juce::Colour(0xffa4b3c3));g.drawFittedText(vendor(d),a.removeFromLeft(w*29/100).reduced(3,0),juce::Justification::centredLeft,1);
        g.drawFittedText(category(d),a.removeFromLeft(w*20/100).reduced(3,0),juce::Justification::centredLeft,1);
        g.drawFittedText(d.pluginFormatName=="AudioUnit"?"AU":d.pluginFormatName,a,juce::Justification::centredLeft,1);
    }
    void selectedRowsChanged(int r)override{bool valid=r>=0&&r<int(rows.size());select.setEnabled(valid);favorite.setEnabled(valid);retry.setEnabled(valid);}
    void listBoxItemDoubleClicked(int r,const juce::MouseEvent&)override{if(r>=0&&r<int(rows.size()))choose(rows[size_t(r)],false);}
    void returnKeyPressed(int)override{pick(false);}
    void pick(bool again){int r=list.getSelectedRow();if(r>=0&&r<int(rows.size()))choose(rows[size_t(r)],again);}
    std::vector<juce::PluginDescription> all,rows;bool fr;Selected choose;
    juce::TextEditor query;juce::ComboBox factory,group,format;juce::ToggleButton favoritesOnly;juce::TextButton favorite,select,retry;juce::ListBox list;juce::Label count;juce::StringArray stars;juce::Rectangle<int> header;
};
}
