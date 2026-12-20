#include "PluginProcessor.h"
#include "ScanPolicy.h"
#include "HostedInstrumentPolicy.h"
#include "PluginBrowser.h"
#include <iostream>
#include <stdexcept>
#include <cmath>

namespace {
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
class VirtualPlayhead final:public juce::AudioPlayHead{
public:
    PositionInfo info;
    bool available=true;
    juce::Optional<PositionInfo> getPosition()const override{
        if(!available)return {};
        return info;
    }
};
bool contains(const juce::MidiBuffer& midi,int channel,int pitch,bool on){
    for(auto e:midi){auto m=e.getMessage();if((on?m.isNoteOn():m.isNoteOff())&&m.getChannel()==channel&&m.getNoteNumber()==pitch)return true;}return false;
}
class MultiOutFixture final:public juce::AudioProcessor{
    static BusesProperties buses(){auto b=BusesProperties().withOutput("Main",juce::AudioChannelSet::stereo(),true);for(int i=0;i<7;++i)b=b.withOutput("Aux "+juce::String(i),juce::AudioChannelSet::stereo(),true);return b;}
public:
    MultiOutFixture():AudioProcessor(buses()){}
    const juce::String getName()const override{return "MultiOutFixture";}
    void prepareToPlay(double,int)override{} void releaseResources()override{}
    void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&)override{for(int c=0;c<b.getNumChannels();++c)b.setSample(c,0,float(c));}
    bool acceptsMidi()const override{return true;}bool producesMidi()const override{return false;}
    double getTailLengthSeconds()const override{return 0;}
    bool hasEditor()const override{return false;}juce::AudioProcessorEditor* createEditor()override{return nullptr;}
    int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}
    const juce::String getProgramName(int)override{return {};}void changeProgramName(int,const juce::String&)override{}
    void getStateInformation(juce::MemoryBlock&)override{}void setStateInformation(const void*,int)override{}
};
struct TempFiles{
    juce::File dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Maestro-host-tests","");
    TempFiles(){require(dir.createDirectory().wasOk(),"temporary directory");}
    ~TempFiles(){dir.deleteRecursively();}
};
}
int main(){try{
    juce::ScopedJuceInitialiser_GUI gui;
    maestro::scan::Inventory inventory;
    for(int i=0;i<5000;++i)require(inventory.add("VST3","instrument "+std::to_string(i)),"uncapped candidate enumeration");
    require(!inventory.add("VST3","instrument 0")&&inventory.add("AudioUnit","instrument 0")&&inventory.size()==5001,"format-specific deduplication");
    MultiOutFixture multi;
    require(maestro::host::supportedLayout(multi)&&maestro::host::channels(multi)==16&&maestro::host::monitorChannels(multi)==2,"16-output sampler native layout");
    juce::AudioBuffer<float> scratch(maestro::host::scratchChannels(multi),512);scratch.clear();juce::MidiBuffer fixtureMidi;multi.processBlock(scratch,fixtureMidi);
    require(scratch.getSample(15,0)==15.f&&multi.getTotalNumOutputChannels()==16,"all 16 output channels allocated and unchanged");
    juce::PluginDescription kontakt;kontakt.name="Kontakt 8";kontakt.manufacturerName="Native Instruments";kontakt.pluginFormatName="AudioUnit";kontakt.fileOrIdentifier="AudioUnit:Synths/aumu,Knt8,NiNi";kontakt.isInstrument=true;
    require(maestro::browser::matches(kontakt,"native Kontakt")&&!maestro::browser::matches(kontakt,"EastWest"),"multi-token browser search");
    require(maestro::browser::category(kontakt)=="Samplers / Workstations","sampler classification");
    auto vstKontakt=kontakt;vstKontakt.pluginFormatName="VST3";require(maestro::browser::key(kontakt)!=maestro::browser::key(vstKontakt),"format-specific favorites");
    const auto accents=juce::String::fromUTF8("éèàçœ");
    require(accents.length()==5 && accents[0]==0xe9 && accents[1]==0xe8 && accents[2]==0xe0 && accents[3]==0xe7 && accents[4]==0x153,"French Unicode literal encoding");
    auto p=std::make_unique<MaestroProcessor>();
    VirtualPlayhead host;p->setPlayHead(&host);
    auto initial=p->snapshot();require(!initial.piece.notes.empty(),"initial demo");
    size_t r=0;maestro::Note note{};
    for(;r<initial.articulated.size();++r){for(auto x:initial.articulated[r].notes)if(x.note.duration>100){note=x.note;break;}if(note.duration>100)break;}
    require(r<initial.articulated.size(),"generated sustained note");
    const auto channel=maestro::roles[r].channel;
    for(double sr:{44100.,48000.,96000.})for(int block:{32,64,256,1024,2048}){
        p->prepareToPlay(sr,block);
        host.available=true;host.info.setBpm(120.);host.info.setPpqPosition(double(note.tick)/initial.piece.ppq);host.info.setIsPlaying(true);
        p->configureDaw({maestro::DawRoute::Midi,0.,true});
        juce::AudioBuffer<float> audio(2,block);audio.clear();audio.setSample(0,0,.7f);
        juce::MidiBuffer midi;midi.addEvent(juce::MidiMessage::noteOn(16,99,juce::uint8(82)),0);
        p->processBlock(audio,midi);
        require(contains(midi,16,99,true),"live input pass-through");
        require(contains(midi,channel,note.pitch,true),"generated MIDI in callback");
        require(audio.getMagnitude(0,block)==0.f,"empty rack is silent");
        require(p->dawStatus().valid&&p->dawStatus().playing,"host transport available");
        midi.clear();host.available=false;p->processBlock(audio,midi);
        require(contains(midi,channel,note.pitch,false),"missing transport releases note");
        midi.clear();p->processBlock(audio,midi);require(midi.isEmpty(),"no duplicate cleanup");
        p->releaseResources();require(!p->dawStatus().valid,"released transport status");
    }
    // Route changes while a note is held: cleanup belongs to the old destination.
    p->prepareToPlay(48000.,64);host.available=true;host.info.setBpm(120.);host.info.setIsPlaying(true);
    juce::AudioBuffer<float> routeAudio(2,64);juce::MidiBuffer routeMidi;
    auto atNote=[&]{host.info.setPpqPosition(double(note.tick)/initial.piece.ppq);routeMidi.clear();p->processBlock(routeAudio,routeMidi);};
    p->configureDaw({maestro::DawRoute::Midi,0.,true});atNote();require(contains(routeMidi,channel,note.pitch,true),"MIDI route begins");
    p->configureDaw({maestro::DawRoute::Rack,0.,true});atNote();require(contains(routeMidi,channel,note.pitch,false),"external cleanup when changing to rack");
    atNote();require(routeMidi.isEmpty(),"rack route does not emit generated MIDI");
    p->configureDaw({maestro::DawRoute::Both,0.,true});atNote();require(routeMidi.isEmpty(),"old rack cleanup not sent externally");
    atNote();require(contains(routeMidi,channel,note.pitch,true),"both route begins");
    p->configureDaw({maestro::DawRoute::Off,0.,true});atNote();require(contains(routeMidi,channel,note.pitch,false),"both route cleanup");
    atNote();require(routeMidi.isEmpty(),"Off route silent after cleanup");
    p->releaseResources();
    p->configureDaw({maestro::DawRoute::Both,3.25,false});p->setFrench(false);
    require(p->editMidi([&](auto& d){return d.velocity(r,{0},77);}),"edit velocity");
    require(p->editMidi([&](auto& d){return d.lock(r,true);}),"lock track");
    p->rack->mix(r,.42f,-.2f,true,false,9);
    juce::MemoryBlock saved;p->getStateInformation(saved);
    require(saved.getSize()>0,"session serialization");
    auto restored=std::make_unique<MaestroProcessor>();const auto revision=restored->revision();
    restored->setStateInformation(saved.getData(),int(saved.getSize()));auto state=restored->snapshot();
    require(state.revision==revision+1,"single session publication");
    require(!state.french&&state.daw.route==maestro::DawRoute::Both&&state.daw.origin==3.25&&!state.daw.chase,"session language and DAW settings");
    require(state.edits[r].locked&&state.edits[r].notes[0].note.velocity==77,"edited and locked track restoration");
    auto rack=restored->rack->info()[r];require(rack.mute&&rack.channel==9&&std::abs(rack.gain-.42f)<.001f&&!rack.loaded,"rack settings without auto-load");
    TempFiles files;auto midiA=files.dir.getChildFile("before.mid"),midiB=files.dir.getChildFile("after.mid"),xml=files.dir.getChildFile("score.musicxml");
    require(p->exportMidi(midiA)&&restored->exportMidi(midiB),"MIDI exports");
    juce::MemoryBlock a,b;require(midiA.loadFileAsData(a)&&midiB.loadFileAsData(b)&&a==b,"round-trip export byte parity");
    {juce::FileInputStream input(midiB);juce::MidiFile parsed;require(input.openedOk()&&parsed.readFrom(input)&&parsed.getNumTracks()>1,"JUCE reads MIDI export");} // Close stream before replacing this file on Windows.
    require(restored->exportScore(xml,{}),"MusicXML export");auto score=juce::XmlDocument::parse(xml);require(score&&score->hasTagName("score-partwise"),"XML parsing");
    auto malformed=juce::AudioProcessor::getXmlFromBinary(saved.getData(),int(saved.getSize()));require(bool(malformed),"session XML");
    auto* edits=malformed->getChildByName("MidiEdits");require(edits!=nullptr,"edit state element");malformed->removeChildElement(edits,true);malformed->createNewChildElement("MidiEdits")->addTextElement("invalid");
    juce::MemoryBlock broken;juce::AudioProcessor::copyXmlToBinary(*malformed,broken);
    restored->setStateInformation(broken.getData(),int(broken.getSize()));require(restored->revision()==state.revision&&restored->snapshot().edits[r].locked,"invalid session leaves document untouched");
    // Repeated recall should neither drift musical results nor change pending rack settings.
    for(int repeat=0;repeat<32;++repeat){
        const auto before=restored->revision();restored->setStateInformation(saved.getData(),int(saved.getSize()));const auto current=restored->snapshot();
        require(current.revision==before+1&&current.edits[r].locked&&current.edits[r].notes[0].note.velocity==77&&!current.french,"repeated valid recall");
        require(restored->exportMidi(midiB),"repeated recall MIDI export");
        // File::loadFileAsData appends to the destination block. A fresh block each
        // iteration compares exactly one export, not the concatenation of two files.
        juce::MemoryBlock recalledBytes;
        require(midiB.loadFileAsData(recalledBytes),"repeated recall MIDI read");
        require(recalledBytes==a,"repeated recall export parity");
    }
    auto badRack=juce::AudioProcessor::getXmlFromBinary(saved.getData(),int(saved.getSize()));
    require(bool(badRack),"rack state XML");auto* rackNode=badRack->getChildByName("InstrumentRack");require(rackNode!=nullptr,"rack state element");
    rackNode->createNewChildElement("Slot")->setAttribute("role",0);
    juce::MemoryBlock badRackBytes;juce::AudioProcessor::copyXmlToBinary(*badRack,badRackBytes);
    const auto prior=restored->revision();restored->setStateInformation(badRackBytes.getData(),int(badRackBytes.getSize()));require(restored->revision()==prior,"duplicate rack role rejected atomically");
    p->setPlayHead(nullptr);
    std::cout<<"Native processor integration passed: 15 host configurations, MIDI/score exports, 32 repeated session recalls, route transitions and malformed state rejection.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

