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
        if(action=="list"){
            juce::XmlElement xml("Candidates");
            auto paths=f->getDefaultLocationsToSearch();if(argc==5)paths.add(juce::File(arg(3)));
            for(auto id:f->searchPathsForPlugins(paths,true,true)){auto* x=xml.createNewChildElement("Candidate");x->setAttribute("id",id);}
            return xml.writeTo(result)?0:3;
        }
        if(action=="probe"&&argc==5){
            juce::XmlElement xml("Plugins");
#if JUCE_MAC
            // AUv3 requires a live message thread during asynchronous instantiation.
            if(format=="AudioUnit"&&!juce::File::isAbsolutePath(arg(3))){
                juce::PluginDescription d;d.fileOrIdentifier=arg(3);d.pluginFormatName=format;
                bool done=false;auto* mm=juce::MessageManager::getInstance();
                manager.createPluginInstanceAsync(d,44100.0,512,[&](std::unique_ptr<juce::AudioPluginInstance> instance,const juce::String&){
                    if(instance)xml.addChildElement(instance->getPluginDescription().createXml().release());
                    done=true;mm->stopDispatchLoop();
                });
                if(!done)mm->runDispatchLoop();
            }else
#endif
            {
                juce::OwnedArray<juce::PluginDescription> found;f->findAllTypesForFile(found,arg(3));
                for(auto* d:found)xml.addChildElement(d->createXml().release());
            }
            return xml.writeTo(result)?0:3;
        }
    }return 4;
}
