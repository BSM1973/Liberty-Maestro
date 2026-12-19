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
bool MaestroProcessor::isBusesLayoutSupported(const BusesLayout& l)const{return l.getMainOutputChannelSet()==juce::AudioChannelSet::stereo()||l.getMainOutputChannelSet()==juce::AudioChannelSet::mono();}
void MaestroProcessor::processBlock(juce::AudioBuffer<float>& audio,juce::MidiBuffer& midi){
    juce::ScopedNoDenormals noDenormals;
    // v0.2: no sound engine. Preserve incoming MIDI; never allocate, lock or orchestrate here.
    audio.clear();juce::ignoreUnused(midi);
}
juce::AudioProcessorEditor* MaestroProcessor::createEditor(){return new MaestroEditor(*this);}
MaestroProcessor::Snapshot MaestroProcessor::snapshot()const{std::lock_guard<std::mutex> lock(modelMutex);return model;}
void MaestroProcessor::loadDemo(){juce::MemoryBlock bytes;createSourceMidi(maestro::demo(),bytes);loadBytes(bytes,"Ouverture / Overture");}
bool MaestroProcessor::loadMidi(const juce::File& f){if(!f.existsAsFile()||f.getSize()>maxFileBytes)return false;juce::MemoryBlock b;return f.loadFileAsData(b)&&loadBytes(b,f.getFileName());}
bool MaestroProcessor::loadBytes(const juce::MemoryBlock& bytes,const juce::String& name){
    if(bytes.getSize()<14||bytes.getSize()>maxFileBytes)return false;
    const auto* raw=static_cast<const unsigned char*>(bytes.getData());
    // Standard MIDI format 0 and 1 only.
    if(raw[0]!='M'||raw[1]!='T'||raw[2]!='h'||raw[3]!='d'||raw[8]!=0||raw[9]>1)return false;
    juce::MemoryInputStream is(bytes,false);juce::MidiFile file;
    if(!file.readFrom(is)||file.getTimeFormat()<24)return false;
    maestro::Piece piece;piece.ppq=file.getTimeFormat();juce::MidiMessageSequence meta;std::vector<maestro::Meter> meters;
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
    auto analysis=maestro::analyzeMidi(piece);
    std::lock_guard<std::mutex> lock(modelMutex);
    auto arrangement=model.professional?maestro::generateProfessional(piece,analysis,model.settings):maestro::generate(piece,model.settings);
    model.piece=std::move(piece);model.analysis=std::move(analysis);model.name=name;model.arrangement=std::move(arrangement);original=bytes;metadata=std::move(meta);
    return true;
}
void MaestroProcessor::regenerate(maestro::Settings s,bool professional){
    std::lock_guard<std::mutex> lock(modelMutex);
    model.settings=s;model.professional=professional;model.arrangement=professional?maestro::generateProfessional(model.piece,model.analysis,s):maestro::generate(model.piece,s);
}
void MaestroProcessor::setFrench(bool value){std::lock_guard<std::mutex> lock(modelMutex);model.french=value;}
bool MaestroProcessor::exportMidi(const juce::File& destination)const{
    juce::MidiFile file;
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        file.setTicksPerQuarterNote(model.piece.ppq);
        juce::MidiMessageSequence meta(metadata);
        if(meta.getNumEvents()==0){meta.addEvent(juce::MidiMessage::tempoMetaEvent(500000));meta.addEvent(juce::MidiMessage::timeSignatureMetaEvent(4,4));}
        file.addTrack(meta);
        for(size_t i=0;i<maestro::roles.size();++i){
            const auto& r=maestro::roles[i];const auto& track=model.arrangement[i];if(track.empty())continue;
            juce::MidiMessageSequence seq;
            seq.addEvent(juce::MidiMessage::textMetaEvent(3,r.english));
            if(r.channel!=10)seq.addEvent(juce::MidiMessage::programChange(r.channel,r.program));
            for(auto n:track){auto on=juce::MidiMessage::noteOn(r.channel,n.pitch,juce::uint8(n.velocity));on.setTimeStamp(n.tick);seq.addEvent(on);auto off=juce::MidiMessage::noteOff(r.channel,n.pitch);off.setTimeStamp(n.tick+n.duration);seq.addEvent(off);}
            seq.updateMatchedPairs();file.addTrack(seq);
        }
    }
    juce::MemoryOutputStream stream;if(!file.writeTo(stream,1))return false;
    return destination.replaceWithData(stream.getData(),stream.getDataSize());
}
void MaestroProcessor::getStateInformation(juce::MemoryBlock& dest){
    std::lock_guard<std::mutex> lock(modelMutex);
    juce::XmlElement xml("MaestroSession");xml.setAttribute("schema",1);xml.setAttribute("style",int(model.settings.style));xml.setAttribute("intensity",model.settings.intensity);xml.setAttribute("density",model.settings.density);xml.setAttribute("variation",model.settings.variation);xml.setAttribute("french",model.french);xml.setAttribute("professional",model.professional);xml.setAttribute("name",model.name);xml.createNewChildElement("Source")->addTextElement(original.toBase64Encoding());copyXmlToBinary(xml,dest);
}
void MaestroProcessor::setStateInformation(const void* data,int bytes){
    if(!data||bytes<=0||bytes>32*1024*1024)return;
    const auto xml=getXmlFromBinary(data,bytes);if(!xml||!xml->hasTagName("MaestroSession")||xml->getIntAttribute("schema")!=1)return;
    auto* source=xml->getChildByName("Source");if(!source)return;
    juce::MemoryBlock b;if(!b.fromBase64Encoding(source->getAllSubText())||!loadBytes(b,xml->getStringAttribute("name")))return;
    maestro::Settings s{maestro::Style(std::clamp(xml->getIntAttribute("style"),0,3)),std::clamp(xml->getIntAttribute("intensity",65),0,100),std::clamp(xml->getIntAttribute("density",60),0,100),std::clamp(xml->getIntAttribute("variation",35),0,100)};
    regenerate(s,xml->getBoolAttribute("professional",false));setFrench(xml->getBoolAttribute("french",true));
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new MaestroProcessor();}
