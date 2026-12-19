#include "PluginScanner.h"
#include <algorithm>
#if JUCE_WINDOWS
 #define NOMINMAX
 #include <windows.h>
#elif JUCE_MAC
 #include <dlfcn.h>
#endif
namespace {
juce::File moduleFolder(){
#if JUCE_WINDOWS
    HMODULE module=nullptr;wchar_t path[32768]{};
    if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&moduleFolder),&module)&&GetModuleFileNameW(module,path,32768)>0)return juce::File(juce::String(path)).getParentDirectory();
#elif JUCE_MAC
    Dl_info info{};if(dladdr(reinterpret_cast<const void*>(&moduleFolder),&info)&&info.dli_fname)return juce::File(juce::String::fromUTF8(info.dli_fname)).getParentDirectory();
#endif
    return juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
}
}
MaestroScannerService::MaestroScannerService(){
    root=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Liberty Music Software").getChildFile("Liberty Maestro");root.createDirectory();root.getChildFile("quarantine").createDirectory();
    helper=moduleFolder().getChildFile(
#if JUCE_WINDOWS
    "MaestroScanner.exe"
#else
    "MaestroScanner"
#endif
    );loadCatalogue();
}
MaestroScannerService::~MaestroScannerService(){cancel();if(worker.joinable())worker.join();}
juce::String MaestroScannerService::status()const{std::lock_guard<std::mutex> l(mutex);return progress;}
void MaestroScannerService::update(juce::String s){std::lock_guard<std::mutex> l(mutex);progress=std::move(s);}
std::vector<juce::PluginDescription> MaestroScannerService::catalogue()const{std::lock_guard<std::mutex> l(mutex);return entries;}
void MaestroScannerService::loadCatalogue(){
    auto xml=juce::XmlDocument::parse(root.getChildFile("catalogue.xml"));if(!xml||!xml->hasTagName("Plugins"))return;
    for(auto* p=xml->getFirstChildElement();p;p=p->getNextElement()){juce::PluginDescription d;if(d.loadFromXml(*p)&&d.isInstrument&&!d.name.containsIgnoreCase("LIBERTY MAESTRO"))entries.push_back(d);}
}
void MaestroScannerService::saveCatalogue(){juce::XmlElement xml("Plugins");for(auto d:catalogue())xml.addChildElement(d.createXml().release());xml.writeTo(root.getChildFile("catalogue.xml"));}
bool MaestroScannerService::clearQuarantine(){if(busy)return false;auto files=root.getChildFile("quarantine").findChildFiles(juce::File::findFiles,false,"*.blocked");bool ok=true;for(auto f:files)ok=f.deleteFile()&&ok;return ok;}
bool MaestroScannerService::start(const juce::File& f){
    if(busy.exchange(true))return false;
    if(worker.joinable())worker.join();
    if(!helper.existsAsFile()){update("Scanner helper missing / Scanner absent");busy=false;return false;}
    cancelled=false;worker=std::thread([this,f]{try{scan(f);}catch(...){update(juce::String::fromUTF8("Scan failed / Analyse échouée"));}busy=false;});return true;
}
bool MaestroScannerService::child(const juce::StringArray& options,const juce::File& result,int timeout){
    juce::StringArray args;args.add(helper.getFullPathName());args.addArray(options);args.add(result.getFullPathName());juce::ChildProcess proc;
    if(!proc.start(args,0))return false;
    int elapsed=0;while(!proc.waitForProcessToFinish(100)){elapsed+=100;if(cancelled||elapsed>=timeout){proc.kill();proc.waitForProcessToFinish(1000);return false;}}
    return proc.getExitCode()==0&&result.existsAsFile();
}
void MaestroScannerService::scan(juce::File specific){
    struct Candidate{juce::String format,id;};std::vector<Candidate> list;auto temp=juce::File::getSpecialLocation(juce::File::tempDirectory);
    if(specific!=juce::File()){if(specific.hasFileExtension("vst3"))list.push_back({"VST3",specific.getFullPathName()});}
    else{
        juce::StringArray formats{"VST3"};
#if JUCE_MAC
        formats.add("AudioUnit");
#endif
        for(auto format:formats){if(cancelled)break;update("Listing / Inventaire "+format);auto result=temp.getNonexistentChildFile("maestro-list",".xml");if(child({"list",format},result,30000)){auto xml=juce::XmlDocument::parse(result);if(xml)for(auto* p=xml->getFirstChildElement();p;p=p->getNextElement())if(p->hasTagName("Candidate")&&list.size()<2048)list.push_back({format,p->getStringAttribute("id")});}result.deleteFile();}
    }
    int tested=0,skipped=0,failed=0;
    for(const auto& item:list){if(cancelled)break;if(item.id.isEmpty()||item.id.containsIgnoreCase("LIBERTY MAESTRO"))continue;
        auto mark=root.getChildFile("quarantine").getChildFile(juce::String::toHexString((item.format+"|"+item.id).hashCode64())+".blocked");
        if(mark.existsAsFile()){++skipped;continue;}
        if(!mark.replaceWithText(item.format+"\n"+item.id)){++failed;continue;}
        update(juce::String(++tested)+"/"+juce::String(int(list.size()))+"  "+item.id);
        auto result=temp.getNonexistentChildFile("maestro-probe",".xml");bool success=false;
        if(child({"probe",item.format,item.id},result,20000)){
            auto xml=juce::XmlDocument::parse(result);if(xml&&xml->hasTagName("Plugins")){success=true;std::lock_guard<std::mutex> l(mutex);for(auto* p=xml->getFirstChildElement();p;p=p->getNextElement()){juce::PluginDescription d;if(!d.loadFromXml(*p)||!d.isInstrument||d.name.containsIgnoreCase("LIBERTY MAESTRO"))continue;auto it=std::find_if(entries.begin(),entries.end(),[&](const auto& x){return x.createIdentifierString()==d.createIdentifierString();});if(it==entries.end())entries.push_back(d);else *it=d;}}
        }
        result.deleteFile();if(success||cancelled)mark.deleteFile();else ++failed;
        if(success)saveCatalogue();
    }
    update((cancelled?juce::String::fromUTF8("Cancelled / Annulé"):juce::String::fromUTF8("Scan finished / Terminé"))+juce::String::fromUTF8(" — ")+juce::String(int(catalogue().size()))+" instruments, "+juce::String(failed)+" quarantined, "+juce::String(skipped)+" skipped");
}
