#include "PresetStore.h"
#include <algorithm>
namespace {
constexpr int maxPresets=512,maxName=80,maxFavorites=65536;
bool goodName(const juce::String& n){return n.isNotEmpty()&&n.length()<=maxName&&!n.containsAnyOf("\r\n\t");}
bool header(const juce::XmlElement& x,juce::String& name,maestro::PresetCategory& cat,uint8_t& scope){
    if(!x.hasTagName("MaestroPreset")||x.getIntAttribute("schema")!=1)return false;
    name=x.getStringAttribute("name");int c=x.getIntAttribute("category",-1),s=x.getIntAttribute("scope",0);
    if(!goodName(name)||c<0||c>=int(maestro::PresetCategory::Count)||s<1||s>int(maestro::presetMusical|maestro::PresetRack))return false;
    cat=maestro::PresetCategory(c);scope=uint8_t(s);return true;
}
}
PresetStore::PresetStore():root(juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Liberty Music Software").getChildFile("Liberty Maestro").getChildFile("Presets")),favorites(root.getChildFile("favorites.txt")){root.createDirectory();}
bool PresetStore::validId(const juce::String& s){return s.length()==32&&s.containsOnly("0123456789abcdef");}
juce::File PresetStore::path(const juce::String& id)const{return root.getChildFile(id+".maestropreset");}
juce::StringArray PresetStore::favoritesList()const{if(!favorites.existsAsFile()||favorites.getSize()>maxFavorites)return {};auto f=juce::StringArray::fromLines(favorites.loadFileAsString());f.removeEmptyStrings();return f;}
bool PresetStore::isFavorite(const juce::String& id)const{return favoritesList().contains(id);}
bool PresetStore::toggleFavorite(const juce::String& id){
    if(!(validId(id)||id.startsWith("factory.")))return false;
    auto f=favoritesList();if(f.contains(id))f.removeString(id);else f.add(id);return favorites.replaceWithText(f.joinIntoString("\n"));
}
std::vector<PresetStore::Entry> PresetStore::list(bool fr)const{
    std::vector<Entry> result;auto fav=favoritesList();auto& factory=maestro::factoryPresets();
    for(size_t i=0;i<factory.size();++i){const auto& p=factory[i];auto id=juce::String(p.id);result.push_back({id,juce::String::fromUTF8(fr?p.french:p.english),p.category,true,fav.contains(id),int(i),p.config.scope});}
    int count=0;for(auto f:root.findChildFiles(juce::File::findFiles,false,"*.maestropreset")){
        if(count>=maxPresets)break;auto id=f.getFileNameWithoutExtension();if(!validId(id)||f.getSize()<=0||f.getSize()>maxFile)continue;
        // Parse the small root header only. Plugin states can be tens of megabytes.
        juce::FileInputStream in(f);if(!in.openedOk())continue;
        char bytes[4096]{};int n=in.read(bytes,int(sizeof(bytes)));if(n<=0)continue;
        std::string prefix(bytes,size_t(n));auto start=prefix.find("<MaestroPreset");if(start==std::string::npos)continue;
        size_t end=start;char quote=0;for(;end<prefix.size();++end){char c=prefix[end];if(quote){if(c==quote)quote=0;}else if(c=='"'||c=='\'')quote=c;else if(c=='>')break;}
        if(end>=prefix.size())continue;auto head=prefix.substr(start,end-start+1);
        auto x=juce::XmlDocument::parse(juce::String::fromUTF8(head.data(),int(head.size()))+"</MaestroPreset>");juce::String name;maestro::PresetCategory c;uint8_t scope;
        if(!x||!header(*x,name,c,scope))continue;result.push_back({id,name,c,false,fav.contains(id),-1,scope});++count;
    }
    std::stable_sort(result.begin(),result.end(),[](const auto& a,const auto& b){if(a.factory!=b.factory)return a.factory;return a.name.compareIgnoreCase(b.name)<0;});return result;
}
bool PresetStore::readFile(const juce::File& file,Payload& out)const{
    if(!file.existsAsFile()||file.getSize()<=0||file.getSize()>maxFile)return false;
    auto content=file.loadFileAsString();if(content.containsIgnoreCase("<!DOCTYPE")||content.containsIgnoreCase("<!ENTITY"))return false;auto x=juce::XmlDocument::parse(content);if(!x)return false;Payload p;uint8_t scope=0;if(!header(*x,p.name,p.category,scope))return false;
    auto* config=x->getChildByName("Config");auto* rack=x->getChildByName("InstrumentRack");
    int cfgCount=0,rackCount=0;for(auto* e=x->getFirstChildElement();e;e=e->getNextElement()){if(e->hasTagName("Config"))++cfgCount;else if(e->hasTagName("InstrumentRack"))++rackCount;else return false;}
    if(cfgCount!=1||rackCount>1||!config)return false;auto encoded=config->getAllSubText();juce::MemoryBlock bytes;
    if(encoded.length()>1024||!bytes.fromBase64Encoding(encoded)||!maestro::decodePreset(bytes.getData(),bytes.getSize(),p.config)||p.config.scope!=scope)return false;
    if(bool(scope&maestro::PresetRack)!=bool(rack)|| (rack&&!InstrumentRack::validatePresetRack(*rack)))return false;
    p.root=std::move(x);out=std::move(p);return true;
}
bool PresetStore::read(const Entry& e,Payload& out)const{
    if(e.factory){auto& f=maestro::factoryPresets();if(e.factoryIndex<0||e.factoryIndex>=int(f.size())||e.id!=f[size_t(e.factoryIndex)].id)return false;Payload p;p.name=e.name;p.category=e.category;p.config=f[size_t(e.factoryIndex)].config;out=std::move(p);return true;}
    return validId(e.id)&&readFile(path(e.id),out);
}
bool PresetStore::writeFile(const juce::File& file,const Payload& p)const{
    auto bytes=maestro::encodePreset(p.config);if(bytes.empty()||!goodName(p.name)||int(p.category)<0||int(p.category)>=int(maestro::PresetCategory::Count))return false;
    juce::XmlElement x("MaestroPreset");x.setAttribute("schema",1);x.setAttribute("name",p.name);x.setAttribute("category",int(p.category));x.setAttribute("scope",int(p.config.scope));x.createNewChildElement("Config")->addTextElement(juce::MemoryBlock(bytes.data(),bytes.size()).toBase64Encoding());
    if(p.config.scope&maestro::PresetRack){auto* rack=p.root?p.root->getChildByName("InstrumentRack"):nullptr;if(!rack||!InstrumentRack::validatePresetRack(*rack))return false;x.addChildElement(new juce::XmlElement(*rack));}
    return x.writeTo(file);
}
bool PresetStore::save(Payload& p,const juce::String& existing,juce::String& written){
    juce::String id=existing;if(id.isEmpty()){if(root.findChildFiles(juce::File::findFiles,false,"*.maestropreset").size()>=maxPresets)return false;id=juce::Uuid().toString().toLowerCase();if(path(id).existsAsFile())return false;}
    else if(!validId(id)||!path(id).existsAsFile())return false;
    if(!validId(id)||!writeFile(path(id),p))return false;written=id;return true;
}
