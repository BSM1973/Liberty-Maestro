#include "InstrumentRack.h"
#include "HostedInstrumentPolicy.h"
#include "PluginScanner.h"
#include <thread>
#include <algorithm>
#include <cmath>
namespace {
constexpr int maxEvents=4096, midiReserve=131072,maxState=8*1024*1024;
bool supported(const juce::PluginDescription& d){return d.isInstrument&&!d.name.containsIgnoreCase("LIBERTY MAESTRO")&&(d.pluginFormatName=="VST3"||d.pluginFormatName=="AudioUnit");}
}
InstrumentRack::InstrumentRack(){formats.addDefaultFormats();}
InstrumentRack::~InstrumentRack(){close();}
bool InstrumentRack::configure(juce::AudioPluginInstance& p){
    return maestro::host::supportedLayout(p);
}
void InstrumentRack::prepare(double sr,int maxBlock){
    const juce::SpinLock::ScopedLockType guard(mutex);sampleRate=sr;maximumBlock=std::clamp(maxBlock,1,32768);prepared=true;playing=false;panicAll();
    for(auto& s:slots){s.scratch.setSize(s.plugin?maestro::host::scratchChannels(*s.plugin):2,maximumBlock);s.midi.ensureSize(midiReserve);if(s.plugin){s.plugin->releaseResources();s.plugin->setRateAndBufferSizeDetails(sampleRate,maximumBlock);s.plugin->prepareToPlay(sampleRate,maximumBlock);}}
}
void InstrumentRack::release(){const juce::SpinLock::ScopedLockType guard(mutex);playing=false;prepared=false;panicAll();for(auto& s:slots)if(s.plugin)s.plugin->releaseResources();}
void InstrumentRack::panicAll(){for(auto& s:slots)s.panic=true;}
double InstrumentRack::rate()const{const juce::SpinLock::ScopedLockType guard(mutex);return sampleRate;}
bool InstrumentRack::begin(maestro::PreviewSchedule s,double sr){const juce::SpinLock::ScopedLockType guard(mutex);if(closing||sr!=sampleRate||s.endSample<=0||!std::any_of(slots.begin(),slots.end(),[](auto& x){return bool(x.plugin)&&!x.fault;}))return false;schedule=std::move(s);cursors.fill(0);playSample=0;panicAll();playing=true;return true;}
void InstrumentRack::stop(){const juce::SpinLock::ScopedLockType guard(mutex);playing=false;panicAll();}
bool InstrumentRack::isPlaying()const{const juce::SpinLock::ScopedLockType guard(mutex);return playing;}
void InstrumentRack::audition(size_t r){const juce::SpinLock::ScopedLockType guard(mutex);if(r<slots.size()&&r!=selected){slots[selected].panic=true;selected=r;}}
void InstrumentRack::mix(size_t r,float gain,float pan,bool mute,bool solo,int channel){
    const juce::SpinLock::ScopedLockType guard(mutex);if(r>=slots.size())return;auto& s=slots[r];
    if(s.channel!=channel){s.panic=true;++slotRevision;}s.gain=std::isfinite(gain)?std::clamp(gain,0.f,1.f):.75f;s.pan=std::isfinite(pan)?std::clamp(pan,-1.f,1.f):0.f;s.mute=mute;s.solo=solo;s.channel=std::clamp(channel,1,16);
}
InstrumentRack::Infos InstrumentRack::info()const{const juce::SpinLock::ScopedLockType guard(mutex);Infos out;for(size_t r=0;r<slots.size();++r){const auto& s=slots[r];out[r]={s.description.name,s.fault?juce::String("Render error / Erreur audio"):s.status,bool(s.plugin),s.loading,s.pending,s.mute,s.solo,s.gain,s.pan,s.channel};}return out;}
std::shared_ptr<juce::AudioPluginInstance> InstrumentRack::instance(size_t r)const{const juce::SpinLock::ScopedLockType guard(mutex);return r<slots.size()?slots[r].plugin:nullptr;}
namespace {
juce::File loadMarker(const juce::PluginDescription& d){
    auto folder=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Liberty Music Software").getChildFile("Liberty Maestro").getChildFile("load-quarantine-v3");
    folder.createDirectory();
    return folder.getChildFile(juce::String::toHexString(("load|"+d.pluginFormatName+"|"+d.fileOrIdentifier).hashCode64())+".blocked");
}
juce::String preflight(const juce::PluginDescription& d,double sr,int block,const std::atomic<bool>& cancel,const std::atomic<bool>& stop){
    auto helper=MaestroScannerService::helperExecutable();
#if JUCE_MAC
    helper=helper.getParentDirectory().getParentDirectory().getChildFile("Helpers").getChildFile("MaestroLoadHost.app").getChildFile("Contents").getChildFile("MacOS").getChildFile("MaestroLoadHost");
#endif
    if(!helper.existsAsFile())return "Isolated host helper missing";
    auto tmp=juce::File::getSpecialLocation(juce::File::tempDirectory);
    auto request=tmp.getNonexistentChildFile("maestro-load-request",".xml"),result=tmp.getNonexistentChildFile("maestro-load-result",".xml");
    struct Cleanup{juce::File a,b;~Cleanup(){a.deleteFile();b.deleteFile();}} cleanup{request,result};
    juce::XmlElement xml("LoadCheck");xml.setAttribute("rate",sr);xml.setAttribute("block",block);xml.addChildElement(d.createXml().release());
    if(!xml.writeTo(request))return "Cannot write isolated load request";
    juce::ChildProcess child;
    if(!child.start({helper.getFullPathName(),"loadcheck",d.pluginFormatName,request.getFullPathName(),result.getFullPathName()},0))return "Isolated host could not start";
    for(int elapsed=0;!child.waitForProcessToFinish(100);elapsed+=100){
        if(cancel||stop||elapsed>=120000){child.kill();child.waitForProcessToFinish(1000);return (cancel||stop)?"Cancelled":"Isolated host timed out (120 s)";}
    }
    auto report=juce::XmlDocument::parse(result);
    auto stage=report?report->getStringAttribute("stage", "unknown"):juce::String("creation");
    const auto code=child.getExitCode();
    if(code!=0||!report||!report->hasTagName("LoadCheckResult")||!report->getBoolAttribute("ok"))
        return "Isolated host: "+stage+" - "+(report?report->getStringAttribute("error","process failed"):juce::String("process crashed or returned no result"))+" (exit "+juce::String(int(code))+")";
    return {};
}
}
bool InstrumentRack::retryLoad(const juce::PluginDescription& d){
    if(!supported(d))return false;
    const juce::SpinLock::ScopedLockType guard(mutex);
    for(const auto& s:slots)if(s.loading&&s.description.fileOrIdentifier==d.fileOrIdentifier&&s.description.pluginFormatName==d.pluginFormatName)return false;
    auto marker=loadMarker(d);return !marker.existsAsFile()||marker.deleteFile();
}
bool InstrumentRack::load(size_t r,const juce::PluginDescription& description,const juce::MemoryBlock& state){
    if(r>=slots.size()||!supported(description)||state.getSize()>maxState)return false;
    unsigned token;double sr;int block;std::shared_ptr<juce::AudioPluginInstance> old;
    auto marker=loadMarker(description);
    {const juce::SpinLock::ScopedLockType guard(mutex);if(closing||slots[r].loading)return false;auto& s=slots[r];
        if(marker.existsAsFile()||!marker.replaceWithText(description.name)){s.status="Quarantined / En quarantaine";return false;}
        old=std::move(s.plugin);if(old&&prepared)old->releaseResources();s.description=description;s.saved=state;s.pending=true;s.loading=true;s.fault=false;s.status="Isolated preflight / Test isole";token=++s.request;sr=sampleRate;block=maximumBlock;playing=false;panicAll();++slotRevision;}
    auto self=shared_from_this();
    // Never instantiate an untested external binary inside the main application.
    // The test process executes real creation, preparation and an audio block.
    std::lock_guard<std::mutex> workerLock(workersMutex);
    if(stopChecks){marker.deleteFile();return false;}
    if(workerCancels[r])workerCancels[r]->store(true);
    if(workers[r].joinable())workers[r].join();
    auto cancel=std::make_shared<std::atomic<bool>>(false);workerCancels[r]=cancel;
    workers[r]=std::thread([self,r,token,marker,description,sr,block,cancel]{
        juce::String error;try{error=preflight(description,sr,block,*cancel,self->stopChecks);}catch(...){error="Isolated host exception";}
        if(self->stopChecks||!juce::MessageManager::getInstanceWithoutCreating()){marker.deleteFile();return;}
        juce::MessageManager::callAsync([self,r,token,marker,description,sr,block,error]{
            {const juce::SpinLock::ScopedLockType guard(self->mutex);if(self->closing||self->slots[r].request!=token){marker.deleteFile();return;}}
            if(error.isNotEmpty()){
                marker.getParentDirectory().getParentDirectory().getChildFile("load-report.txt").appendText(juce::Time::getCurrentTime().toString(true,true)+" | "+description.name+" | "+description.pluginFormatName+" | "+error+"\n");
                self->install(r,token,{},error);marker.deleteFile();return;
            }
            // Real instantiation is still in-process; preflight is not a full audio bridge.
            self->formats.createPluginInstanceAsync(description,sr,block,[self,r,token,marker](std::unique_ptr<juce::AudioPluginInstance> p,const juce::String& err){
                auto instance=std::shared_ptr<juce::AudioPluginInstance>(std::move(p));
                auto finish=[self,r,token,marker,instance,err]{self->install(r,token,instance,err);marker.deleteFile();};
                if(juce::MessageManager::getInstance()->isThisTheMessageThread())finish();else juce::MessageManager::callAsync(finish);
            });
        });
    });return true;
}
void InstrumentRack::install(size_t r,unsigned token,std::shared_ptr<juce::AudioPluginInstance> p,juce::String error){
    const juce::SpinLock::ScopedLockType guard(mutex);auto& s=slots[r];if(closing||s.request!=token)return;s.loading=false;
    if(!p){s.status=error.isNotEmpty()?error:juce::String::fromUTF8("Load failed / Échec");return;}
    try{
        if(!configure(*p)){s.status="Unsupported: MIDI instrument, active main output, maximum 128 channels required";return;}
        if(s.saved.getSize()>0){p->setStateInformation(s.saved.getData(),int(s.saved.getSize()));if(!configure(*p)){s.status="Unsupported saved bus layout";return;}}
        if(prepared){s.scratch.setSize(maestro::host::scratchChannels(*p),maximumBlock);s.midi.ensureSize(midiReserve);p->setRateAndBufferSizeDetails(sampleRate,maximumBlock);p->prepareToPlay(sampleRate,maximumBlock);}
        s.plugin=std::move(p);s.pending=false;s.status=juce::String::fromUTF8("Ready / Prêt");s.panic=true;++slotRevision;
    }catch(...){s.status="External instrument threw during setup";}
}
bool InstrumentRack::restore(size_t r){juce::PluginDescription d;juce::MemoryBlock state;{const juce::SpinLock::ScopedLockType guard(mutex);if(r>=slots.size()||!slots[r].pending||slots[r].loading)return false;d=slots[r].description;state=slots[r].saved;}return load(r,d,state);}
void InstrumentRack::unload(size_t r){
    std::shared_ptr<juce::AudioPluginInstance> old;{const juce::SpinLock::ScopedLockType guard(mutex);if(r>=slots.size())return;auto& s=slots[r];++s.request;old=std::move(s.plugin);if(old&&prepared)old->releaseResources();s.loading=false;s.pending=false;s.fault=false;s.saved.reset();s.description=juce::PluginDescription{};s.status=juce::String();playing=false;panicAll();++slotRevision;}
}
void InstrumentRack::close(){
    stopChecks=true;
    std::array<std::shared_ptr<juce::AudioPluginInstance>,maestro::roles.size()> old;
    {const juce::SpinLock::ScopedLockType guard(mutex);if(closing)return;closing=true;playing=false;for(size_t i=0;i<slots.size();++i){auto& s=slots[i];++s.request;old[i]=std::move(s.plugin);if(old[i]&&prepared)old[i]->releaseResources();}}
    std::lock_guard<std::mutex> workerLock(workersMutex);for(auto& worker:workers)if(worker.joinable())worker.join();
}
bool InstrumentRack::render(juce::AudioBuffer<float>& audio,const juce::MidiBuffer& input,const maestro::DawBatch* synced){
    audio.clear();const juce::SpinLock::ScopedTryLockType guard(mutex);if(!guard.isLocked()||!prepared||closing){missedBlock=true;return false;}
    const int n=audio.getNumSamples();if(n<=0||n>maximumBlock){missedBlock=true;return false;}
    if(missedBlock.exchange(false))panicAll();
    bool anySolo=std::any_of(slots.begin(),slots.end(),[](auto& s){return bool(s.plugin)&&s.solo;});
    const int64_t blockEnd=playSample+n;
    for(size_t r=0;r<slots.size();++r){auto& s=slots[r];size_t& cursor=cursors[r];auto& events=schedule.tracks[r];
        if(!s.plugin||s.fault){if(playing)while(cursor<events.size()&&events[cursor].sample<blockEnd)++cursor;continue;}
        s.midi.clear();int inserted=0;auto send=[&](uint8_t status,uint8_t a,uint8_t b,int offset,int len=3){if(inserted>=maxEvents){s.panic=true;return;}uint8_t bytes[]{uint8_t((status&0xf0)|uint8_t(s.channel-1)),a,b};s.midi.addEvent(bytes,len,std::clamp(offset,0,n-1));++inserted;};
        if(s.panic){for(int channel=1;channel<=16;++channel){s.midi.addEvent(juce::MidiMessage::allNotesOff(channel),0);s.midi.addEvent(juce::MidiMessage::allSoundOff(channel),0);s.midi.addEvent(juce::MidiMessage::controllerEvent(channel,64,0),0);}s.panic=false;}
        if(playing)while(cursor<events.size()&&events[cursor].sample<blockEnd){auto e=events[cursor++];send(e.status,e.data1,e.data2,int(std::max<int64_t>(0,e.sample-playSample)));}
        if(synced)for(size_t i=0;i<synced->count[r];++i){auto e=synced->events[r][i];send(e.status,e.a,e.b,e.offset);}
        if(r==selected)for(const auto m:input)if(m.numBytes>=2&&m.numBytes<=3&&m.data[0]>=0x80&&m.data[0]<0xf0){send(m.data[0],m.data[1],m.numBytes==3?m.data[2]:0,m.samplePosition,m.numBytes);}
        auto channels=maestro::host::channels(*s.plugin);auto monitor=maestro::host::monitorChannels(*s.plugin);if(channels<1||channels>s.scratch.getNumChannels()||monitor<1){s.fault=true;continue;}
        juce::AudioBuffer<float> block(s.scratch.getArrayOfWritePointers(),channels,n);block.clear();
        try{s.plugin->processBlock(block,s.midi);}catch(...){s.fault=true;continue;}
        if(s.mute||(anySolo&&!s.solo))continue;
        float left=s.gain*(s.pan>0?1-s.pan:1.f),right=s.gain*(s.pan<0?1+s.pan:1.f);
        // Reject non-finite samples from a malfunctioning hosted plugin; saturate the final stereo sum.
        for(int ch=0;ch<audio.getNumChannels();++ch){auto* dest=audio.getWritePointer(ch);auto* src=block.getReadPointer(std::min(ch,monitor-1));float gain=audio.getNumChannels()==1?(left+right)*.5f:ch==0?left:right;for(int j=0;j<n;++j)if(std::isfinite(src[j]))dest[j]+=std::clamp(src[j],-32.f,32.f)*gain;}
    }
    for(int ch=0;ch<audio.getNumChannels();++ch){auto* data=audio.getWritePointer(ch);for(int j=0;j<n;++j)data[j]=std::clamp(data[j],-1.f,1.f);}
    if(playing){playSample=blockEnd;if(playSample>=schedule.endSample){playing=false;panicAll();}}
    return true;
}
void InstrumentRack::save(juce::XmlElement& root){
    const juce::SpinLock::ScopedLockType guard(mutex);
    auto* rack=root.createNewChildElement("InstrumentRack");for(size_t i=0;i<slots.size();++i){auto& s=slots[i];
        auto* e=rack->createNewChildElement("Slot");e->setAttribute("role",int(i));e->setAttribute("gain",double(s.gain));e->setAttribute("pan",double(s.pan));e->setAttribute("mute",s.mute);e->setAttribute("solo",s.solo);e->setAttribute("channel",s.channel);
        if(!supported(s.description))continue;
        e->addChildElement(s.description.createXml().release());
        juce::MemoryBlock state=s.saved;if(s.plugin)s.plugin->getStateInformation(state);if(state.getSize()<=maxState)e->createNewChildElement("State")->addTextElement(state.toBase64Encoding());else e->setAttribute("stateOmitted",true);
    }
}
namespace {
bool validateRack(const juce::XmlElement& rack,bool allowOmitted){
    if(!rack.hasTagName("InstrumentRack"))return false;
    std::array<bool,maestro::roles.size()> seen{};
    for(auto* e=rack.getFirstChildElement();e;e=e->getNextElement()){
        int r=e->getIntAttribute("role",-1);if(!e->hasTagName("Slot")||r<0||r>=int(seen.size())||seen[size_t(r)])return false;seen[size_t(r)]=true;
        double gain=e->getDoubleAttribute("gain",-1),pan=e->getDoubleAttribute("pan",2);int channel=e->getIntAttribute("channel",0);
        if(!std::isfinite(gain)||gain<0||gain>1||!std::isfinite(pan)||pan<-1||pan>1||channel<1||channel>16||(!allowOmitted&&e->getBoolAttribute("stateOmitted")))return false;
        int descriptions=0,states=0;for(auto* child=e->getFirstChildElement();child;child=child->getNextElement()){
            if(child->hasTagName("PLUGIN")){juce::PluginDescription d;if(++descriptions>1||!d.loadFromXml(*child)||!supported(d))return false;}
            else if(child->hasTagName("State")){if(++states>1)return false;auto encoded=child->getAllSubText();if(encoded.length()>12*1024*1024)return false;juce::MemoryBlock state;if(encoded.isNotEmpty()&&(!state.fromBase64Encoding(encoded)||state.getSize()>maxState))return false;}
            else return false;
        }if((states&&!descriptions)||(e->getBoolAttribute("stateOmitted")&&(!descriptions||states)))return false;
    }
    return std::all_of(seen.begin(),seen.end(),[](bool v){return v;});
}
}
bool InstrumentRack::validatePresetRack(const juce::XmlElement& rack){return validateRack(rack,false);}
bool InstrumentRack::validateSessionRack(const juce::XmlElement& rack){return validateRack(rack,true);}
void InstrumentRack::read(const juce::XmlElement& root){
    struct Recall {juce::PluginDescription description;juce::MemoryBlock state;juce::String status;float gain=.75f,pan=0;int channel=1;bool mute=false,solo=false,pending=false;};
    std::array<Recall,maestro::roles.size()> next;
    if(auto* rack=root.getChildByName("InstrumentRack"))for(auto* e=rack->getFirstChildElement();e;e=e->getNextElement()){
        int r=e->getIntAttribute("role",-1);if(r<0||r>=int(next.size()))continue;
        auto& s=next[size_t(r)];auto gain=e->getDoubleAttribute("gain",.75),pan=e->getDoubleAttribute("pan");s.gain=std::isfinite(gain)?float(std::clamp(gain,0.,1.)):.75f;s.pan=std::isfinite(pan)?float(std::clamp(pan,-1.,1.)):0.f;s.mute=e->getBoolAttribute("mute");s.solo=e->getBoolAttribute("solo");s.channel=std::clamp(e->getIntAttribute("channel",1),1,16);
        auto* desc=e->getChildByName("PLUGIN");juce::PluginDescription d;if(!desc||!d.loadFromXml(*desc)||!supported(d))continue;s.description=d;s.pending=true;s.status=e->getBoolAttribute("stateOmitted")?juce::String::fromUTF8("State too large / État trop volumineux"):"Restore required / Restaurer";
        if(auto* state=e->getChildByName("State")){auto encoded=state->getAllSubText();if(encoded.length()>12*1024*1024||!s.state.fromBase64Encoding(encoded)||s.state.getSize()>maxState)s.state.reset();}
    }
    // Cancel callbacks from the old rack and publish all seven slots together.
    std::array<std::shared_ptr<juce::AudioPluginInstance>,maestro::roles.size()> old;
    {const juce::SpinLock::ScopedLockType guard(mutex);if(closing)return;playing=false;
        for(size_t i=0;i<slots.size();++i){auto& s=slots[i];auto& v=next[i];++s.request;old[i]=std::move(s.plugin);if(old[i]&&prepared)old[i]->releaseResources();
            s.description=std::move(v.description);s.saved=std::move(v.state);s.status=std::move(v.status);s.gain=v.gain;s.pan=v.pan;s.channel=v.channel;s.mute=v.mute;s.solo=v.solo;s.pending=v.pending;s.loading=false;s.fault=false;s.panic=true;}
        ++slotRevision;
    }
}
