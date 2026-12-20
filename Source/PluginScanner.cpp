#include "PluginScanner.h"
#include "ScanPolicy.h"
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
bool self(const juce::String& name){return name.containsIgnoreCase("LIBERTY MAESTRO");}
bool same(const juce::PluginDescription& a,const juce::PluginDescription& b){
    return a.pluginFormatName==b.pluginFormatName&&a.fileOrIdentifier==b.fileOrIdentifier&&a.uniqueId==b.uniqueId&&a.deprecatedUid==b.deprecatedUid;
}
const char* lockName="LibertyMaestro-Scanner-Catalogue-v2";
struct ScanLock{juce::InterProcessLock lock{lockName};bool acquired=lock.enter(0);~ScanLock(){if(acquired)lock.exit();}};
}
MaestroScannerService::MaestroScannerService(){
    root=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Liberty Music Software").getChildFile("Liberty Maestro");
    root.createDirectory();root.getChildFile("scan-quarantine-v2").createDirectory();
    helper=helperExecutable();loadCatalogue();
}
juce::File MaestroScannerService::helperExecutable(){
    return moduleFolder().getChildFile(
#if JUCE_WINDOWS
    "MaestroScanner.exe"
#else
    "MaestroScanner"
#endif
    );
}
MaestroScannerService::~MaestroScannerService(){cancel();if(worker.joinable())worker.join();}
juce::String MaestroScannerService::status()const{std::lock_guard<std::mutex> l(mutex);return progress;}
void MaestroScannerService::update(juce::String s){std::lock_guard<std::mutex> l(mutex);progress=std::move(s);}
std::vector<juce::PluginDescription> MaestroScannerService::catalogue()const{std::lock_guard<std::mutex> l(mutex);return entries;}
void MaestroScannerService::loadCatalogue(){
    auto file=root.getChildFile("catalogue-v2.xml");if(!file.existsAsFile())file=root.getChildFile("catalogue.xml");
    auto xml=juce::XmlDocument::parse(file);if(!xml||!xml->hasTagName("Plugins"))return;
    std::vector<juce::PluginDescription> loaded;
    for(auto* p=xml->getFirstChildElement();p;p=p->getNextElement()){juce::PluginDescription d;if(d.loadFromXml(*p)&&!self(d.name)&&std::none_of(loaded.begin(),loaded.end(),[&](const auto& x){return same(x,d);}))loaded.push_back(d);}
    std::lock_guard<std::mutex> l(mutex);entries=std::move(loaded);
}
void MaestroScannerService::saveCatalogue(){
    juce::XmlElement xml("Plugins");for(auto d:catalogue())xml.addChildElement(d.createXml().release());
    juce::TemporaryFile temp(root.getChildFile("catalogue-v2.xml"));
    if(xml.writeTo(temp.getFile()))temp.overwriteTargetFileWithTemporary();
}
bool MaestroScannerService::clearQuarantine(){
    if(busy)return false;ScanLock guard;if(!guard.acquired)return false;
    bool ok=true;auto files=root.getChildFile("scan-quarantine-v2").findChildFiles(juce::File::findFiles,false,"*.blocked");
    for(auto f:files)ok=f.deleteFile()&&ok;return ok;
}
bool MaestroScannerService::start(const juce::File& f){
    if(busy.exchange(true))return false;
    if(worker.joinable())worker.join();
    if(!helper.existsAsFile()){update("Scanner helper missing / Scanner absent");busy=false;return false;}
    cancelled=false;worker=std::thread([this,f]{try{scan(f);}catch(...){update(juce::String::fromUTF8("Scan failed / Analyse échouée"));}busy=false;});return true;
}
MaestroScannerService::ProbeResult MaestroScannerService::child(const juce::StringArray& options,const juce::File& result,int timeout){
    if(cancelled)return ProbeResult::cancelled;
    juce::StringArray args;args.add(helper.getFullPathName());args.addArray(options);args.add(result.getFullPathName());juce::ChildProcess proc;
    if(!proc.start(args,0))return ProbeResult::launchFailed;
    int elapsed=0;while(!proc.waitForProcessToFinish(100)){elapsed+=100;if(cancelled||elapsed>=timeout){proc.kill();proc.waitForProcessToFinish(1000);return cancelled?ProbeResult::cancelled:ProbeResult::timeout;}}
    if(proc.getExitCode()!=0)return ProbeResult::processFailed;
    return result.existsAsFile()?ProbeResult::ok:ProbeResult::missingResult;
}
juce::String MaestroScannerService::reason(ProbeResult r){
    switch(r){case ProbeResult::ok:return "OK";case ProbeResult::launchFailed:return "Launch failed";case ProbeResult::timeout:return "Timeout";case ProbeResult::cancelled:return "Cancelled";case ProbeResult::processFailed:return "Helper failed / crashed";case ProbeResult::missingResult:return "Missing result";}return "Unknown";
}
void MaestroScannerService::scan(juce::File specific){
    ScanLock guard;if(!guard.acquired){update("Another Maestro instance is scanning / Scan en cours dans une autre instance");return;}
    loadCatalogue();
    struct Candidate{juce::String format,id;juce::PluginDescription metadata;};std::vector<Candidate> list;maestro::scan::Inventory seen;maestro::scan::Counts counts;
    juce::StringArray report;report.add("LIBERTY MAESTRO - Scan V3 / "+juce::Time::getCurrentTime().toString(true,true));
    auto temp=juce::File::getSpecialLocation(juce::File::tempDirectory);
    auto add=[&](juce::String format,juce::String id,const juce::XmlElement* metadata=nullptr){
        if(!seen.add(format.toStdString(),id.toStdString()))return;
        Candidate c{format,id,{}};
        if(metadata){juce::PluginDescription d;if(d.loadFromXml(*metadata)&&d.pluginFormatName==format&&d.fileOrIdentifier==id)c.metadata=d;}
        list.push_back(std::move(c));
    };
    auto record=[&](const juce::PluginDescription& d){
        std::lock_guard<std::mutex> l(mutex);
        auto it=std::find_if(entries.begin(),entries.end(),[&](const auto& x){return same(x,d);});
        if(it==entries.end())entries.push_back(d);else *it=d;
    };
    auto discover=[&](const juce::String& format,const juce::File& folder){
        if(cancelled)return;
        update("Listing / Inventaire "+format);auto result=temp.getNonexistentChildFile("maestro-list",".xml");
        juce::StringArray options{"list",format};if(folder!=juce::File())options.add(folder.getFullPathName());
        const auto before=list.size();auto outcome=child(options,result,120000);
        if(outcome==ProbeResult::ok){
            auto xml=juce::XmlDocument::parse(result);
            if(xml&&xml->hasTagName("Candidates")){for(auto* p=xml->getFirstChildElement();p;p=p->getNextElement())if(p->hasTagName("Candidate"))add(format,p->getStringAttribute("id"),p->getFirstChildElement());
                report.add(format+" | discovered "+juce::String(int(list.size()-before)));
            }else{++counts.listingFailed;report.add(format+" | malformed inventory");}
        }else if(outcome!=ProbeResult::cancelled){++counts.listingFailed;report.add(format+" | inventory failed: "+reason(outcome));}
        result.deleteFile();
    };
    if(specific!=juce::File()){
        if(specific.hasFileExtension("vst3"))add("VST3",specific.getFullPathName());
#if JUCE_MAC
        else if(specific.hasFileExtension("component"))add("AudioUnit",specific.getFullPathName());
#endif
        else if(specific.isDirectory()){
            discover("VST3",specific);
#if JUCE_MAC
            for(auto f:specific.findChildFiles(juce::File::findDirectories,true,"*.component"))add("AudioUnit",f.getFullPathName());
#endif
        }
    }else{
        discover("VST3",{});
#if JUCE_MAC
        discover("AudioUnit",{});
#endif
    }
    counts.discovered=int(list.size());
    for(const auto& item:list){
        if(cancelled)break;if(self(item.id)){++counts.excludedSelf;continue;}
        // Registered AU metadata is not an instantiation result and is never quarantined.
        if(item.format=="AudioUnit"&&item.metadata.name.isNotEmpty()){
            ++counts.probed;
            if(self(item.metadata.name)){++counts.excludedSelf;continue;}
            record(item.metadata);
            ++counts.registeredAU;
            report.add(item.format+" | registered metadata; load not tested | "+item.metadata.name+" | "+item.id);
            if(counts.probed%100==0)saveCatalogue();
            continue;
        }
        auto mark=root.getChildFile("scan-quarantine-v2").getChildFile(juce::String::toHexString((item.format+"|"+item.id).hashCode64())+".blocked");
        if(mark.existsAsFile()){++counts.blocked;report.add(item.format+" | QUARANTINE | "+item.id+" | "+mark.loadFileAsString());continue;}
        if(!mark.replaceWithText("Interrupted scan")){++counts.failed;report.add(item.format+" | Cannot write scan marker | "+item.id);continue;}
        update(juce::String(counts.probed+counts.blocked+counts.excludedSelf+1)+"/"+juce::String(counts.discovered)+"  ["+item.format+"] "+item.id);
        auto result=temp.getNonexistentChildFile("maestro-probe",".xml");auto outcome=child({"probe",item.format,item.id},result,60000);
        bool successful=false;int descriptions=0,ignoredSelf=0;juce::String detail=reason(outcome);
        if(outcome==ProbeResult::ok){
            auto xml=juce::XmlDocument::parse(result);
            if(xml&&xml->hasTagName("Plugins")){
                successful=true;
                for(auto* p=xml->getFirstChildElement();p;p=p->getNextElement()){
                    juce::PluginDescription d;if(!d.loadFromXml(*p))continue;
                    if(self(d.name)){++ignoredSelf;continue;}
                    if(d.pluginFormatName!=item.format)continue;
                    ++descriptions;record(d);
                }
                if(descriptions==0&&ignoredSelf==0){++counts.noDescription;detail="No metadata returned";if(xml->hasAttribute("error"))detail+=": "+xml->getStringAttribute("error");}
                else if(ignoredSelf>0&&descriptions==0){++counts.excludedSelf;detail="Maestro excluded (recursive hosting)";}
                else detail=juce::String(descriptions)+" descriptions";
            }else detail="Malformed probe XML";
        }
        result.deleteFile();
        if(cancelled||outcome==ProbeResult::cancelled){mark.deleteFile();break;}
        ++counts.probed;
        if(successful)mark.deleteFile();else{++counts.failed;mark.replaceWithText(detail);}
        report.add(item.format+" | "+detail+" | "+item.id);
        if(counts.probed%25==0)saveCatalogue();
    }
    saveCatalogue();for(const auto& d:catalogue())if(d.isInstrument)++counts.instruments;else ++counts.effects;
    auto summary=juce::String(counts.discovered)+" candidates, "+juce::String(counts.instruments)+" instruments, "+juce::String(counts.effects)+" effects, "+juce::String(counts.failed)+" failed, "+juce::String(counts.blocked)+" blocked, "+juce::String(counts.noDescription)+" without metadata, "+juce::String(counts.listingFailed)+" inventory errors, "+juce::String(counts.registeredAU)+" AU registered (load not tested)";
    report.add(summary);reportFile().replaceWithText(report.joinIntoString("\n"));
    update((cancelled?juce::String::fromUTF8("Cancelled / Annulé"):juce::String::fromUTF8("Scan finished / Terminé"))+" - "+summary);
}
