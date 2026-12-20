#include <juce_audio_utils/juce_audio_utils.h>
#include "HostedInstrumentPolicy.h"
#include <cmath>
#if JUCE_MAC
#include <AudioToolbox/AudioToolbox.h>
namespace {
// The system registry is the authority for AU identity, not successful instantiation.
// Match JUCE's stable identifier and UID so presets and actual loading remain compatible.
juce::PluginDescription registeredAU(const juce::String& id){
    juce::PluginDescription d;
    if(!id.startsWith("AudioUnit:"))return d;
    auto fields=juce::StringArray::fromTokens(id.fromLastOccurrenceOf("/",false,false),",","");
    if(fields.size()!=3)return d;
    auto code=[](const juce::String& s)->OSType{
        if(s.length()!=4)return 0;
        OSType n=0;for(int i=0;i<4;++i)n=(n<<8)|OSType(s[i]&0xff);return n;
    };
    AudioComponentDescription c{};
    c.componentType=code(fields[0]);c.componentSubType=code(fields[1]);c.componentManufacturer=code(fields[2]);
    if(!c.componentType||!c.componentSubType||!c.componentManufacturer)return d;
    auto component=AudioComponentFindNext(nullptr,&c);
    if(!component)return d;
    CFStringRef raw=nullptr;
    if(AudioComponentCopyName(component,&raw)!=noErr||!raw){if(raw)CFRelease(raw);return d;}
    auto full=juce::String::fromCFString(raw);CFRelease(raw);
    d.name=full.containsChar(':')?full.fromFirstOccurrenceOf(":",false,false).trim():full.trim();
    if(d.name.isEmpty())return {};
    d.manufacturerName=full.containsChar(':')?full.upToFirstOccurrenceOf(":",false,false).trim():fields[2];
    d.descriptiveName=d.name;d.fileOrIdentifier=id;d.pluginFormatName="AudioUnit";
    d.uniqueId=d.deprecatedUid=int(c.componentType^c.componentSubType^c.componentManufacturer);
    d.isInstrument=c.componentType==kAudioUnitType_MusicDevice;
    d.category=id.fromFirstOccurrenceOf(":",false,false).upToFirstOccurrenceOf("/",false,false);
    UInt32 version=0;if(AudioComponentGetVersion(component,&version)==noErr)
        d.version=juce::String(int(version>>16))+"."+juce::String(int((version>>8)&255))+"."+juce::String(int(version&255));
    // Channel layout is deliberately unknown until the real rack instance is opened.
    d.lastInfoUpdateTime=juce::Time::getCurrentTime();
    return d;
}
}
#endif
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
    if(action=="loadcheck"&&argc==5){
        auto request=juce::XmlDocument::parse(juce::File(arg(3)));
        juce::PluginDescription d;
        if(!request||!request->hasTagName("LoadCheck")||!request->getChildByName("PLUGIN")||!d.loadFromXml(*request->getChildByName("PLUGIN"))||d.pluginFormatName!=format||!d.isInstrument)return 5;
        auto rate=request->getDoubleAttribute("rate",44100.);int block=request->getIntAttribute("block",512);
        if(!std::isfinite(rate)||rate<8000||rate>384000||block<1||block>32768)return 5;
        juce::XmlElement report("LoadCheckResult");
        auto stage=[&](const char* name){report.setAttribute("stage",name);report.writeTo(result);};
        stage("instantiate");
        auto check=[&](std::unique_ptr<juce::AudioPluginInstance> instance,const juce::String& error){
            if(!instance){report.setAttribute("error",error);return;}
            try{
                stage("layout");
                if(!maestro::host::supportedLayout(*instance)){report.setAttribute("error","Unsupported MIDI/main output layout");return;}
                stage("prepare");
                instance->setRateAndBufferSizeDetails(rate,block);instance->prepareToPlay(rate,block);
                stage("render");
                juce::AudioBuffer<float> audio(maestro::host::channels(*instance),block);audio.clear();juce::MidiBuffer midi;
                instance->processBlock(audio,midi);
                stage("release");instance->releaseResources();
                stage("destroy");instance.reset();
                report.setAttribute("ok",true);stage("complete");
            }catch(...){report.setAttribute("error","C++ exception");}
        };
        bool asynchronous=false;
        for(auto* f:manager.getFormats())if(f->getName()==format)asynchronous=f->requiresUnblockedMessageThreadDuringCreation(d);
        if(!asynchronous){juce::String error;auto p=manager.createPluginInstance(d,rate,block,error);check(std::move(p),error);}
        else{
            auto* mm=juce::MessageManager::getInstance();
            manager.createPluginInstanceAsync(d,rate,block,[&](std::unique_ptr<juce::AudioPluginInstance> p,const juce::String& error){
                auto holder=std::make_shared<std::unique_ptr<juce::AudioPluginInstance>>(std::move(p));
                juce::MessageManager::callAsync([&,holder,error]{check(std::move(*holder),error);mm->stopDispatchLoop();});
            });mm->runDispatchLoop();
        }
        return report.writeTo(result)&&report.getBoolAttribute("ok")?0:6;
    }
    for(auto* f:manager.getFormats())if(f->getName()==format){
        if(action=="list"){
            juce::XmlElement xml("Candidates");
            auto paths=f->getDefaultLocationsToSearch();if(argc==5)paths.add(juce::File(arg(3)));
            for(auto id:f->searchPathsForPlugins(paths,true,true)){auto* x=xml.createNewChildElement("Candidate");x->setAttribute("id",id);
#if JUCE_MAC
                if(format=="AudioUnit"){auto d=registeredAU(id);if(d.name.isNotEmpty())x->addChildElement(d.createXml().release());}
#endif
            }
            return xml.writeTo(result)?0:3;
        }
        if((action=="probe"||action=="validate")&&argc==5){
            juce::XmlElement xml("Plugins");
#if JUCE_MAC
            if(format=="AudioUnit"&&arg(3).startsWith("AudioUnit:")){
                auto d=registeredAU(arg(3));
                if(d.name.isEmpty())xml.setAttribute("error","AudioComponent not registered or name unavailable");
                else if(action=="probe")xml.addChildElement(d.createXml().release());
                else if(!f->requiresUnblockedMessageThreadDuringCreation(d)){
                    juce::String error;auto instance=manager.createPluginInstance(d,44100.0,512,error);
                    if(instance)xml.addChildElement(instance->getPluginDescription().createXml().release());
                    else xml.setAttribute("error",error);
                }else{
                    // Explicit AUv3 validation only, separate from metadata inventory.
                    bool done=false;auto* mm=juce::MessageManager::getInstance();
                    manager.createPluginInstanceAsync(d,44100.0,512,[&](std::unique_ptr<juce::AudioPluginInstance> instance,const juce::String& error){
                        if(instance)xml.addChildElement(instance->getPluginDescription().createXml().release());
                        else xml.setAttribute("error",error);
                        done=true;mm->stopDispatchLoop();
                    });
                    if(!done)mm->runDispatchLoop();
                }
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
