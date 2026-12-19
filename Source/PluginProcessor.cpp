#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>
namespace {
constexpr int maxFileBytes=20*1024*1024;
void createSourceMidi(const maestro::Piece& piece,juce::MemoryBlock& bytes){
    juce::MidiFile file; file.setTicksPerQuarterNote(piece.ppq);
    juce::MidiMessageSequence notes;
    auto tempo=juce::MidiMessage::tempoMetaEvent(600000);tempo.setTimeStamp(0);notes.addEvent(tempo);
    auto meter=juce::MidiMessage::timeSignatureMetaEvent(4,4);meter.setTimeStamp(0);notes.addEvent(meter);
    for(auto n:piece.notes){auto on=juce::MidiMessage::noteOn(1,n.pitch,juce::uint8(n.velocity));on.setTimeStamp(n.tick);notes.addEvent(on);auto off=juce::MidiMessage::noteOff(1,n.pitch);off.setTimeStamp(n.tick+n.duration);notes.addEvent(off);}
    file.addTrack(notes);juce::MemoryOutputStream os; if(file.writeTo(os,1))bytes=os.getMemoryBlock();
}
}
MaestroProcessor::MaestroProcessor():AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)){loadDemo();}
MaestroProcessor::~MaestroProcessor(){rack->close();}
void MaestroProcessor::prepareToPlay(double sr,int n){dawSampleRate=sr;dawEngine.reset();appliedRoute=maestro::DawRoute::Off;rack->prepare(sr,n);}
void MaestroProcessor::releaseResources(){rack->release();dawEngine.reset();appliedRoute=maestro::DawRoute::Off;hostValid=false;hostPlaying=false;hostLooping=false;hostOverflow=false;}
bool MaestroProcessor::isBusesLayoutSupported(const BusesLayout& l)const{return l.inputBuses.isEmpty()&&l.outputBuses.size()==1&&(l.getMainOutputChannelSet()==juce::AudioChannelSet::stereo()||l.getMainOutputChannelSet()==juce::AudioChannelSet::mono());}
void MaestroProcessor::processBlock(juce::AudioBuffer<float>& audio,juce::MidiBuffer& midi){
    juce::ScopedNoDenormals noDenormals;
    if(audio.getNumSamples()<=0)return;
    maestro::HostBlock h;h.samples=audio.getNumSamples();h.sampleRate=dawSampleRate;
    if(auto* playhead=getPlayHead())if(auto pos=playhead->getPosition()){
        auto ppq=pos->getPpqPosition(),bpm=pos->getBpm();h.valid=bool(ppq)&&bool(bpm);
        if(h.valid){h.ppq=*ppq;h.bpm=*bpm;h.valid=std::isfinite(h.ppq)&&std::isfinite(h.bpm)&&h.bpm>=1.&&h.bpm<=1000.&&std::abs(h.ppq)<=1e8;}
        h.playing=pos->getIsPlaying();if(auto loop=pos->getLoopPoints()){h.looping=pos->getIsLooping();h.loopStart=loop->ppqStart;h.loopEnd=loop->ppqEnd;}
    }
    hostPpq.store(h.ppq,std::memory_order_relaxed);hostBpm.store(h.bpm,std::memory_order_relaxed);
    hostValid.store(h.valid,std::memory_order_relaxed);hostPlaying.store(h.playing,std::memory_order_relaxed);hostLooping.store(h.looping,std::memory_order_relaxed);
    const auto rackRevision=rack->syncRevision();
    if(rackRevision!=previousRackRevision&&(appliedRoute==maestro::DawRoute::Rack||appliedRoute==maestro::DawRoute::Both))dawEngine.invalidate();
    previousRackRevision=rackRevision;
    auto destination=appliedRoute;
    {
        const juce::SpinLock::ScopedTryLockType guard(dawMutex);
        if(!guard.isLocked()){dawEngine.flush(dawBatch);}
        else if(dawConfig.route!=appliedRoute){
            // Cleanup is delivered to the previous destination, not the newly selected one.
            dawEngine.flush(dawBatch);destination=appliedRoute;appliedRoute=dawConfig.route;
            if(destination==maestro::DawRoute::Off){destination=appliedRoute;dawEngine.render(dawSchedule,dawConfig,h,dawRevision,dawBatch);}
        }else dawEngine.render(dawSchedule,dawConfig,h,dawRevision,dawBatch);
    }
    const bool internal=destination==maestro::DawRoute::Rack||destination==maestro::DawRoute::Both;
    const bool external=destination==maestro::DawRoute::Midi||destination==maestro::DawRoute::Both;
    if(!rack->render(audio,midi,internal&&h.samples>0?&dawBatch:nullptr)&&internal)dawEngine.invalidate();
    // Append after rack rendering: generated external MIDI never loops into the selected live slot.
    if(external&&h.samples>0)for(size_t r=0;r<maestro::roles.size();++r)for(size_t i=0;i<dawBatch.count[r];++i){
        auto e=dawBatch.events[r][i];uint8_t raw[]{uint8_t(e.status|uint8_t(maestro::roles[r].channel-1)),e.a,e.b};midi.addEvent(raw,3,std::clamp(e.offset,0,h.samples-1));
    }
    hostOverflow.store(dawBatch.overflow,std::memory_order_relaxed);
}
juce::AudioProcessorEditor* MaestroProcessor::createEditor(){return new MaestroEditor(*this);}
MaestroProcessor::Snapshot MaestroProcessor::snapshot()const{std::lock_guard<std::mutex> lock(modelMutex);return model;}
void MaestroProcessor::loadDemo(){juce::MemoryBlock bytes;createSourceMidi(maestro::demo(),bytes);loadBytes(bytes,"Ouverture / Overture");}
bool MaestroProcessor::loadMidi(const juce::File& f){if(!f.existsAsFile()||f.getSize()>maxFileBytes)return false;juce::MemoryBlock b;return f.loadFileAsData(b)&&loadBytes(b,f.getFileName());}
namespace {
bool parseSource(const juce::MemoryBlock& bytes,maestro::Piece& piece,juce::MidiMessageSequence& meta){
    if(bytes.getSize()<14||bytes.getSize()>maxFileBytes)return false;
    const auto* raw=static_cast<const unsigned char*>(bytes.getData());
    // Standard MIDI format 0 and 1 only.
    if(raw[0]!='M'||raw[1]!='T'||raw[2]!='h'||raw[3]!='d'||raw[8]!=0||raw[9]>1)return false;
    juce::MemoryInputStream is(bytes,false);juce::MidiFile file;
    if(!file.readFrom(is)||file.getTimeFormat()<24)return false;
    piece=maestro::Piece{};piece.ppq=file.getTimeFormat();std::vector<maestro::Meter> meters;
    for(int t=0;t<file.getNumTracks();++t){
        const auto* track=file.getTrack(t);if(!track)continue;
        for(int i=0;i<track->getNumEvents();++i){
            auto* ev=track->getEventPointer(i);const auto& m=ev->message;double tick=m.getTimeStamp();
            if(tick<0||tick>100000000||!std::isfinite(tick))return false;
            if(m.isTempoMetaEvent()||m.isTimeSignatureMetaEvent()){meta.addEvent(m);if(m.isTimeSignatureMetaEvent()){int n,d;m.getTimeSignatureInfo(n,d);meters.push_back({int(tick),n,d});}}
            if(m.isNoteOn()&&m.getChannel()!=10&&ev->noteOffObject!=nullptr){
                auto off=ev->noteOffObject->message.getTimeStamp();if(!std::isfinite(off)||off>100000000)return false;
                int duration=int(off-tick);if(duration>0){piece.notes.push_back({int(tick),duration,m.getNoteNumber(),int(m.getVelocity())});if(piece.notes.size()>50000)return false;}
            }
        }
    }
    std::stable_sort(meters.begin(),meters.end(),[](auto a,auto b){return a.tick<b.tick;});
    for(auto m:meters){if(piece.meters.back().tick==m.tick)piece.meters.back()=m;else piece.meters.push_back(m);}
    if(!maestro::valid(piece)||maestro::barGrid(piece).empty()||maestro::endTick(piece)/piece.ppq>40000)return false;
    return true;
}
}
bool MaestroProcessor::loadBytes(const juce::MemoryBlock& bytes,const juce::String& name){
    maestro::Piece piece;juce::MidiMessageSequence meta;
    if(!parseSource(bytes,piece,meta))return false;
    auto analysis=maestro::analyzeMidi(piece);
    std::lock_guard<std::mutex> lock(modelMutex);
    auto arrangement=model.professional?maestro::generateProfessional(piece,analysis,model.settings):maestro::generate(piece,model.settings);
    document.reset(arrangement,maestro::endTick(piece));
    model.piece=std::move(piece);model.analysis=std::move(analysis);model.name=name;model.arrangement=std::move(arrangement);original=bytes;metadata=std::move(meta);syncEdits();
    return true;
}
void MaestroProcessor::regenerate(maestro::Settings s,bool professional){
    std::lock_guard<std::mutex> lock(modelMutex);
    model.settings=s;model.professional=professional;model.arrangement=professional?maestro::generateProfessional(model.piece,model.analysis,s):maestro::generate(model.piece,s);
    document.reset(model.arrangement,maestro::endTick(model.piece),true);syncEdits();
}
maestro::PresetConfig MaestroProcessor::capturePreset()const{
    std::lock_guard<std::mutex> lock(modelMutex);
    maestro::PresetConfig p;p.settings=model.settings;p.professional=model.professional;p.articulation=model.articulationSettings;p.performance=model.performance;return p;
}
bool MaestroProcessor::applyPreset(const maestro::PresetConfig& p,bool regenerateUnlocked){
    if(!maestro::validPreset(p))return false;
    std::lock_guard<std::mutex> lock(modelMutex);
    maestro::PresetConfig merged;merged.settings=model.settings;merged.professional=model.professional;merged.articulation=model.articulationSettings;merged.performance=model.performance;
    maestro::mergePreset(merged,p);model.settings=merged.settings;model.professional=merged.professional;model.articulationSettings=merged.articulation;model.performance=merged.performance;
    if((p.scope&maestro::PresetOrchestration)&&regenerateUnlocked){auto arrangement=model.professional?maestro::generateProfessional(model.piece,model.analysis,model.settings):maestro::generate(model.piece,model.settings);document.reset(arrangement,maestro::endTick(model.piece),true);}
    if(p.scope&maestro::presetMusical)syncEdits();
    return true;
}
void MaestroProcessor::configureArticulations(const maestro::ArticulationSettings& settings){
    std::lock_guard<std::mutex> lock(modelMutex);
    model.articulationSettings=settings;syncEdits();
}
void MaestroProcessor::configurePerformance(const maestro::PerformanceSettings& settings){
    std::lock_guard<std::mutex> lock(modelMutex);model.performance=maestro::sanitizePerformance(settings);syncEdits();
}
void MaestroProcessor::syncEdits(){
    rack->stop();
    model.arrangement=document.arrangement();auto overrides=document.overrides();
    model.articulated=maestro::articulate(model.piece,model.analysis,model.arrangement,model.settings,model.articulationSettings,&overrides);
    model.edits=document.tracks();model.canUndo=document.canUndo();model.canRedo=document.canRedo();
    maestro::applyPerformance(model.piece,model.analysis,model.performance,model.articulationSettings.expression,model.edits,model.articulated);
    for(size_t r=0;r<model.edits.size();++r){if(model.edits[r].ccEdited[2])model.articulated[r].expression=model.edits[r].cc[2];if(model.edits[r].ccEdited[0])model.articulated[r].modulation=model.edits[r].cc[0];}
    auto next=maestro::makeDawSchedule(model.piece,model.articulated,model.edits);
    // Swap under the lock, so the old schedule is destroyed outside the audio-side critical section.
    {const juce::SpinLock::ScopedLockType guard(dawMutex);std::swap(dawSchedule,next);dawConfig=model.daw;++dawRevision;}
    model.revision=++publishedRevision;
}
bool MaestroProcessor::editMidi(const std::function<bool(maestro::MidiEditorDocument&)>& edit){std::lock_guard<std::mutex> lock(modelMutex);if(!edit(document))return false;syncEdits();return true;}
void MaestroProcessor::configureDaw(maestro::DawSettings cfg){
    std::lock_guard<std::mutex> lock(modelMutex);model.daw=maestro::sanitizeDaw(cfg);rack->stop();
    const juce::SpinLock::ScopedLockType guard(dawMutex);dawConfig=model.daw;++dawRevision;model.revision=++publishedRevision;
}
MaestroProcessor::DawStatus MaestroProcessor::dawStatus()const noexcept{
    return {hostValid.load(std::memory_order_relaxed),hostPlaying.load(std::memory_order_relaxed),hostLooping.load(std::memory_order_relaxed),hostOverflow.load(std::memory_order_relaxed),hostPpq.load(std::memory_order_relaxed),hostBpm.load(std::memory_order_relaxed)};
}
bool MaestroProcessor::startPreview(){
    std::lock_guard<std::mutex> lock(modelMutex);if(model.daw.route!=maestro::DawRoute::Off)return false;std::vector<maestro::TempoPoint> tempo;
    for(int i=0;i<metadata.getNumEvents();++i){auto m=metadata.getEventPointer(i)->message;if(m.isTempoMetaEvent())tempo.push_back({int(m.getTimeStamp()),int(std::lround(m.getTempoSecondsPerQuarterNote()*1e6))});}
    auto sr=rack->rate();return rack->begin(maestro::makePreviewSchedule(model.piece,model.articulated,model.edits,std::move(tempo),sr),sr);
}
void MaestroProcessor::setFrench(bool value){std::lock_guard<std::mutex> lock(modelMutex);if(model.french!=value){model.french=value;model.revision=++publishedRevision;}}
bool MaestroProcessor::exportMidi(const juce::File& destination)const{
    maestro::ExportOptions options;options.programChanges=true; // Preserve the original toolbar export.
    return exportMidi(destination,options);
}
bool MaestroProcessor::exportMidi(const juce::File& destination,maestro::ExportOptions options)const{
    std::vector<uint8_t> bytes;
    {
        std::lock_guard<std::mutex> lock(modelMutex);std::vector<maestro::TempoPoint> tempos;
        for(int i=0;i<metadata.getNumEvents();++i){auto m=metadata.getEventPointer(i)->message;if(m.isTempoMetaEvent())tempos.push_back({int(m.getTimeStamp()),int(std::lround(m.getTempoSecondsPerQuarterNote()*1e6))});}
        auto clip=maestro::makeExportClip(model.piece,model.articulated,model.edits,std::move(tempos),options);
        bytes=maestro::writeMidi(clip,options);
    }
    return !bytes.empty()&&destination.replaceWithData(bytes.data(),bytes.size());
}
bool MaestroProcessor::exportScore(const juce::File& destination,maestro::ExportOptions options)const{
    std::string xml;{
        std::lock_guard<std::mutex> lock(modelMutex);std::vector<maestro::TempoPoint> tempos;for(int i=0;i<metadata.getNumEvents();++i){auto m=metadata.getEventPointer(i)->message;if(m.isTempoMetaEvent())tempos.push_back({int(m.getTimeStamp()),int(std::lround(m.getTempoSecondsPerQuarterNote()*1e6))});}
        xml=maestro::writeMusicXml(model.piece,model.arrangement,options,model.name.toStdString(),model.french,std::move(tempos));
    }
    return !xml.empty()&&destination.replaceWithData(xml.data(),xml.size());
}
void MaestroProcessor::getStateInformation(juce::MemoryBlock& dest){
    std::lock_guard<std::mutex> lock(modelMutex);
    juce::XmlElement xml("MaestroSession");xml.setAttribute("schema",1);xml.setAttribute("style",int(model.settings.style));xml.setAttribute("intensity",model.settings.intensity);xml.setAttribute("density",model.settings.density);xml.setAttribute("variation",model.settings.variation);xml.setAttribute("french",model.french);xml.setAttribute("professional",model.professional);xml.setAttribute("name",model.name);xml.createNewChildElement("Source")->addTextElement(original.toBase64Encoding());xml.setAttribute("articulations",model.articulationSettings.enabled);xml.setAttribute("expressionCC11",model.articulationSettings.expression);
    auto* keys=xml.createNewChildElement("Keyswitches");for(size_t r=0;r<maestro::roles.size();++r)for(size_t a=0;a<maestro::articulationCount;++a){int pitch=model.articulationSettings.keys[r][a];if(pitch>=0){auto* k=keys->createNewChildElement("Key");k->setAttribute("role",int(r));k->setAttribute("art",int(a));k->setAttribute("pitch",pitch);}}
    auto* perf=xml.createNewChildElement("Performance");perf->setAttribute("enabled",model.performance.enabled);perf->setAttribute("modulation",model.performance.modulation);perf->setAttribute("profile",int(model.performance.profile));perf->setAttribute("seed",int(model.performance.seed));
    for(size_t r=0;r<maestro::roles.size();++r){auto* row=perf->createNewChildElement("Role");auto v=model.performance.role[r];row->setAttribute("id",int(r));row->setAttribute("dynamics",v.dynamics);row->setAttribute("timing",v.timing);row->setAttribute("phrasing",v.phrasing);}
    auto* daw=xml.createNewChildElement("Daw");daw->setAttribute("route",int(model.daw.route));daw->setAttribute("origin",model.daw.origin);daw->setAttribute("chase",model.daw.chase);
    auto edits=document.encode();juce::MemoryBlock editBytes(edits.data(),edits.size());xml.createNewChildElement("MidiEdits")->addTextElement(editBytes.toBase64Encoding());
    rack->save(xml);copyXmlToBinary(xml,dest);
}
void MaestroProcessor::setStateInformation(const void* data,int bytes){
    if(!data||bytes<=0||bytes>128*1024*1024)return;
    const auto xml=getXmlFromBinary(data,bytes);if(!xml||!xml->hasTagName("MaestroSession")||xml->getIntAttribute("schema")!=1)return;
    auto* source=xml->getChildByName("Source");if(!source)return;
    const auto encodedSource=source->getAllSubText();
    if(encodedSource.length()>28*1024*1024)return;
    juce::MemoryBlock b;maestro::Piece piece;juce::MidiMessageSequence meta;
    if(!b.fromBase64Encoding(encodedSource)||!parseSource(b,piece,meta))return;
    if(auto* rackNode=xml->getChildByName("InstrumentRack"))if(!InstrumentRack::validateSessionRack(*rackNode))return;
    maestro::Settings s{maestro::Style(std::clamp(xml->getIntAttribute("style"),0,3)),std::clamp(xml->getIntAttribute("intensity",65),0,100),std::clamp(xml->getIntAttribute("density",60),0,100),std::clamp(xml->getIntAttribute("variation",35),0,100)};
    const bool pro=xml->getBoolAttribute("professional",false);
    maestro::ArticulationSettings art;art.enabled=xml->getBoolAttribute("articulations",false);art.expression=xml->getBoolAttribute("expressionCC11",false);
    if(auto* keys=xml->getChildByName("Keyswitches"))for(auto* child=keys->getFirstChildElement();child!=nullptr;child=child->getNextElement()){if(!child->hasTagName("Key"))continue;int role=child->getIntAttribute("role",-1),type=child->getIntAttribute("art",-1);if(role>=0&&role<int(maestro::roles.size())&&type>=0&&type<int(maestro::articulationCount))maestro::setKeyswitch(art,size_t(role),maestro::Articulation(type),child->getIntAttribute("pitch",-1));}
    maestro::PerformanceSettings performance;performance.enabled=false; // Legacy sessions retain their output.
    if(auto* perf=xml->getChildByName("Performance")){performance.enabled=perf->getBoolAttribute("enabled");performance.modulation=perf->getBoolAttribute("modulation");performance.profile=maestro::PerformanceProfile(std::clamp(perf->getIntAttribute("profile",1),0,2));performance.seed=uint32_t(std::clamp(perf->getIntAttribute("seed",1973),1,1000000));
        for(auto* row=perf->getFirstChildElement();row;row=row->getNextElement()){int r=row->getIntAttribute("id",-1);if(row->hasTagName("Role")&&r>=0&&r<int(maestro::roles.size()))performance.role[size_t(r)]={row->getIntAttribute("dynamics",65),row->getIntAttribute("timing",25),row->getIntAttribute("phrasing",60)};}}
    auto analysis=maestro::analyzeMidi(piece);auto arrangement=pro?maestro::generateProfessional(piece,analysis,s):maestro::generate(piece,s);
    maestro::MidiEditorDocument restored;restored.reset(arrangement,maestro::endTick(piece));
    if(auto* edits=xml->getChildByName("MidiEdits")){
        auto encoded=edits->getAllSubText();juce::MemoryBlock editBytes;
        if(encoded.length()>23*1024*1024||!editBytes.fromBase64Encoding(encoded)||!restored.restore(editBytes.getData(),editBytes.getSize()))return;
    }
    maestro::DawSettings daw;if(auto* node=xml->getChildByName("Daw")){daw.route=maestro::DawRoute(std::clamp(node->getIntAttribute("route"),0,3));daw.origin=node->getDoubleAttribute("origin");daw.chase=node->getBoolAttribute("chase",true);}
    // No intermediate source/default arrangement is published. Pending rack descriptors
    // are restored without loading third-party code, then the final schedule is swapped.
    std::lock_guard<std::mutex> lock(modelMutex);
    rack->read(*xml);
    model.piece=std::move(piece);model.analysis=std::move(analysis);model.name=xml->getStringAttribute("name");model.settings=s;model.professional=pro;
    model.articulationSettings=art;model.performance=maestro::sanitizePerformance(performance);model.daw=maestro::sanitizeDaw(daw);model.french=xml->getBoolAttribute("french",true);
    original=std::move(b);metadata=std::move(meta);document=std::move(restored);syncEdits();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new MaestroProcessor();}
