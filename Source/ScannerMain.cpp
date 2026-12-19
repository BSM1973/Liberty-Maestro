#include <juce_audio_utils/juce_audio_utils.h>
#if JUCE_WINDOWS
int wmain(int argc,wchar_t** argv){
    auto arg=[&](int i){return juce::String(argv[i]);};
#else
int main(int argc,char** argv){
    auto arg=[&](int i){return juce::String::fromUTF8(argv[i]);};
#endif
    if(argc!=4&&argc!=5)return 2;
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String action=arg(1),format=arg(2);
    juce::File result(arg(argc-1));
    juce::AudioPluginFormatManager manager;manager.addDefaultFormats();
    for(auto* f:manager.getFormats())if(f->getName()==format){
        if(action=="list"&&argc==4){juce::XmlElement xml("Candidates");for(auto id:f->searchPathsForPlugins(f->getDefaultLocationsToSearch(),true,false)){auto* x=xml.createNewChildElement("Candidate");x->setAttribute("id",id);}return xml.writeTo(result)?0:3;}
        if(action=="probe"&&argc==5){juce::OwnedArray<juce::PluginDescription> found;f->findAllTypesForFile(found,arg(3));juce::XmlElement xml("Plugins");
            for(auto* d:found)if(d->isInstrument&&!d->name.containsIgnoreCase("LIBERTY MAESTRO"))xml.addChildElement(d->createXml().release());
            return xml.writeTo(result)?0:3;}
    }return 4;
}
