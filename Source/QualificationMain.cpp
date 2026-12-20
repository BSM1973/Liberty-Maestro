#include <juce_audio_utils/juce_audio_utils.h>
#include <cmath>
#include <algorithm>
#include <array>
#include <utility>

namespace {
constexpr auto version="1.0.5";
constexpr auto auIdentifier="AudioUnit:Synths/aumu,Lmst,Lbms";
struct ProbeResult {juce::String report,summary;bool passed=false;};
struct Playhead final:juce::AudioPlayHead{
    PositionInfo info;
    juce::Optional<PositionInfo> getPosition()const override{return info;}
};
juce::DynamicObject* object(){return new juce::DynamicObject();}
juce::String utf(const char* x){return juce::String::fromUTF8(x);}
ProbeResult probe(const juce::String& format,const juce::String& id,bool endurance){
    auto* root=object();juce::var owner(root);juce::Array<juce::var> checks;
    root->setProperty("schema",1);root->setProperty("qualificationVersion",version);
    root->setProperty("timestamp",juce::Time::getCurrentTime().toISO8601(true));
    root->setProperty("os",juce::SystemStats::getOperatingSystemName());
    root->setProperty("cpu",juce::SystemStats::getCpuModel());
    root->setProperty("logicalCores",juce::SystemStats::getNumCpus());
#if JUCE_ARM
    root->setProperty("architecture","ARM64");
#else
    root->setProperty("architecture","x64");
#endif
    root->setProperty("format",format);root->setProperty("identifier",id);
    root->setProperty("scope","Offline wrapper host probe; no physical audio device, commercial DAW, third-party instrument, or visual qualification.");
    bool passed=true;int cases=0;juce::StringArray summary;
    auto check=[&](const juce::String& name,bool ok,const juce::String& detail){
        auto* v=object();v->setProperty("check",name);v->setProperty("result",ok?"PASS":"FAIL");v->setProperty("detail",detail);checks.add(juce::var(v));passed&=ok;
        summary.add((ok?"PASS  ":"FAIL  ")+name+utf(" — ")+detail);
    };
    auto finish=[&](){root->setProperty("checks",checks);root->setProperty("matrixCases",cases);root->setProperty("result",passed?"PASS":"FAIL");
        return ProbeResult{juce::JSON::toString(owner,true),summary.joinIntoString("\n"),passed};};
    try{
        juce::AudioPluginFormatManager manager;manager.addDefaultFormats();juce::AudioPluginFormat* selected=nullptr;
        for(auto* f:manager.getFormats())if(f->getName()==format)selected=f;
        if(!selected){check("Format",false,"Format unavailable");return finish();}
        juce::OwnedArray<juce::PluginDescription> found;selected->findAllTypesForFile(found,id);
        juce::PluginDescription* desc=nullptr;for(auto* d:found)if(d->name.equalsIgnoreCase("LIBERTY MAESTRO")&&d->isInstrument){desc=d;break;}
        if(!desc){check("Discovery",false,"Liberty Maestro instrument not found");return finish();}
        root->setProperty("pluginName",desc->name);root->setProperty("pluginVersion",desc->version);root->setProperty("manufacturer",desc->manufacturerName);
        check("Discovery",true,desc->name+" "+desc->version);
        if(desc->version!=version){check("Version",false,"Expected "+juce::String(version)+", found "+desc->version);return finish();}
        Playhead playhead;juce::String error;auto plugin=manager.createPluginInstance(*desc,48000.,512,error);
        check("Instantiation",bool(plugin),plugin?"Native binary loaded":error);if(!plugin)return finish();
        check("Bus layout",plugin->getTotalNumInputChannels()==0&&plugin->getTotalNumOutputChannels()==2,"Inputs "+juce::String(plugin->getTotalNumInputChannels())+", outputs "+juce::String(plugin->getTotalNumOutputChannels()));
        check("MIDI input",plugin->acceptsMidi(),"Instrument accepts MIDI");
        check("Editor declared",plugin->hasEditor(),"No visual inspection in this test");
        plugin->setPlayHead(&playhead);
        juce::Array<juce::var> matrix;int midiCases=0;bool allAudio=true,allOffsets=true;
        for(double sr:{44100.,48000.,96000.,192000.})for(int count:{32,64,256,1024,2048}){
            plugin->setRateAndBufferSizeDetails(sr,count);plugin->prepareToPlay(sr,count);
            juce::AudioBuffer<float> audio(std::max(2,plugin->getTotalNumOutputChannels()),count);juce::MidiBuffer midi;midi.ensureSize(4096);
            bool silence=true,offsets=true,on=false,off=false;double peakMs=0,sum=0;int overBudget=0;
            constexpr int blocks=64;
            for(int i=0;i<blocks;++i){
                // Default route is Off, no hosted instruments or musical preview.
                playhead.info.setBpm(120.);playhead.info.setPpqPosition(double(i)*count*2./sr);playhead.info.setIsPlaying(i<blocks-1);
                audio.clear();midi.clear();if(i==1)midi.addEvent(juce::MidiMessage::noteOn(16,90,juce::uint8(80)),count/2);
                if(i==2)midi.addEvent(juce::MidiMessage::noteOff(16,90),count/2);
                const auto t=juce::Time::getMillisecondCounterHiRes();plugin->processBlock(audio,midi);auto elapsed=juce::Time::getMillisecondCounterHiRes()-t;
                peakMs=std::max(peakMs,elapsed);sum+=elapsed;if(elapsed>1000.*count/sr)++overBudget;
                for(int ch=0;ch<audio.getNumChannels();++ch)for(int j=0;j<count;++j)if(!std::isfinite(audio.getSample(ch,j))||std::abs(audio.getSample(ch,j))>1.e-6f)silence=false;
                for(auto e:midi){if(e.samplePosition<0||e.samplePosition>=count)offsets=false;auto m=e.getMessage();
                    if((m.isNoteOn()||m.isNoteOff())&&m.getChannel()==16&&m.getNoteNumber()==90){on|=m.isNoteOn();off|=m.isNoteOff();}}
            }
            plugin->releaseResources();++cases;if(on&&off)++midiCases;allAudio&=silence;allOffsets&=offsets;
            auto* row=object();row->setProperty("sampleRate",sr);row->setProperty("buffer",count);row->setProperty("blocks",blocks);
            row->setProperty("finiteSilentAudio",silence);row->setProperty("midiOffsetsValid",offsets);row->setProperty("noteOnAndOffObserved",on&&off);
            row->setProperty("averageCallbackMs",sum/blocks);row->setProperty("peakCallbackMs",peakMs);row->setProperty("callbacksOverNominalBudget",overBudget);matrix.add(juce::var(row));
        }
        root->setProperty("matrix",matrix);
        check("Finite silent audio",allAudio,juce::String(cases)+" configurations, empty rack");
        check("MIDI output offsets",allOffsets,juce::String(cases)+" configurations");
        if(format=="VST3")check("MIDI pass-through",midiCases==cases,juce::String(midiCases)+"/"+juce::String(cases)+" note-on/off pairs");
        else {root->setProperty("auMidiPassthroughObservedCases",midiCases);summary.add("INFO  AU MIDI output observed "+juce::String(midiCases)+"/"+juce::String(cases)+"; actual DAW support varies.");}
        if(endurance){
            // Accelerated offline processing, not a thirty-minute wall-clock/audio-device test.
            juce::Array<juce::var> phases;bool enduranceAudio=true,enduranceMidi=true;
            juce::int64 totalBlocks=0;double logicalSeconds=0,wallStart=juce::Time::getMillisecondCounterHiRes();
            for(auto phase:std::array<std::pair<double,int>,3>{{{44100.,256},{48000.,512},{96000.,1024}}}){
                const auto sr=phase.first;const auto n=phase.second;
                const int blocks=int(std::ceil(600.*sr/n));
                plugin->setRateAndBufferSizeDetails(sr,n);plugin->prepareToPlay(sr,n);
                juce::AudioBuffer<float> audio(std::max(2,plugin->getTotalNumOutputChannels()),n);juce::MidiBuffer midi;midi.ensureSize(4096);
                int expectOn=0,expectOff=0,actualOn=0,actualOff=0,overBudget=0;bool finite=true,offsets=true;
                double peak=0,sum=0,ppq=0;
                for(int i=0;i<blocks;++i){
                    double bpm=i%4096<2048?100.:132.;
                    if(i%512==0)ppq=0.;
                    playhead.info.setBpm(bpm);playhead.info.setPpqPosition(ppq);playhead.info.setIsPlaying(i%1000!=0);ppq+=double(n)*bpm/(60.*sr);
                    audio.clear();midi.clear();
                    if(i%128==1&&i+1<blocks){midi.addEvent(juce::MidiMessage::noteOn(16,90,juce::uint8(80)),n/2);++expectOn;}
                    if(i%128==2){midi.addEvent(juce::MidiMessage::noteOff(16,90),n/2);++expectOff;}
                    auto t=juce::Time::getMillisecondCounterHiRes();plugin->processBlock(audio,midi);auto dt=juce::Time::getMillisecondCounterHiRes()-t;
                    peak=std::max(peak,dt);sum+=dt;if(dt>1000.*n/sr)++overBudget;
                    for(int ch=0;ch<audio.getNumChannels();++ch){auto* data=audio.getReadPointer(ch);for(int j=0;j<n;++j)if(!std::isfinite(data[j])||std::abs(data[j])>1.e-6f)finite=false;}
                    for(auto e:midi){if(e.samplePosition<0||e.samplePosition>=n)offsets=false;auto m=e.getMessage();
                        if(m.getChannel()==16&&(m.isNoteOn()||m.isNoteOff())&&m.getNoteNumber()==90){if(m.isNoteOn())++actualOn;else ++actualOff;}}
                }
                plugin->releaseResources();
                totalBlocks+=blocks;logicalSeconds+=double(blocks)*n/sr;enduranceAudio&=finite;enduranceMidi&=offsets&&(format!="VST3"||(actualOn==expectOn&&actualOff==expectOff));
                auto* row=object();row->setProperty("sampleRate",sr);row->setProperty("buffer",n);row->setProperty("blocks",blocks);row->setProperty("finiteSilentAudio",finite);row->setProperty("midiOffsetsValid",offsets);
                row->setProperty("expectedNoteOn",expectOn);row->setProperty("expectedNoteOff",expectOff);row->setProperty("observedNoteOn",actualOn);row->setProperty("observedNoteOff",actualOff);
                row->setProperty("averageCallbackMs",sum/blocks);row->setProperty("peakCallbackMs",peak);row->setProperty("callbacksOverNominalBudget",overBudget);phases.add(juce::var(row));
            }
            auto* section=object();section->setProperty("mode","accelerated offline; not elapsed real-time");section->setProperty("simulatedSeconds",logicalSeconds);section->setProperty("wallSeconds",(juce::Time::getMillisecondCounterHiRes()-wallStart)/1000.);
            section->setProperty("blocks",totalBlocks);section->setProperty("phases",phases);root->setProperty("endurance",juce::var(section));
            check("Offline wrapper endurance",enduranceAudio&&enduranceMidi&&logicalSeconds>=1800.,juce::String(totalBlocks)+" blocks, "+juce::String(logicalSeconds,2)+" simulated seconds");
        }else root->setProperty("endurance","NOT_RUN");
        juce::MemoryBlock state;plugin->getStateInformation(state);check("State capture",state.getSize()>0,juce::String(juce::int64(state.getSize()))+" bytes");
        plugin->setPlayHead(nullptr);plugin.reset();
        auto restored=manager.createPluginInstance(*desc,48000.,512,error);
        bool recalled=false;
        if(restored&&state.getSize()>0){restored->setStateInformation(state.getData(),int(state.getSize()));
            juce::MemoryBlock result;restored->getStateInformation(result);recalled=result.getSize()>0;}
        check("State recall in fresh instance",recalled,"Wrapper accepts saved state; musical equality is covered by the processor integration test.");
    }catch(const std::exception& e){check("Exception",false,juce::String::fromUTF8(e.what()));}
    catch(...){check("Exception",false,"Unknown exception");}
    return finish();
}
bool writeStarted(const juce::File& file,const juce::String& format,const juce::String& identifier){
    auto* v=object();juce::var owner(v);v->setProperty("schema",1);v->setProperty("qualificationVersion",version);
    v->setProperty("format",format);v->setProperty("identifier",identifier);
    v->setProperty("timestamp",juce::Time::getCurrentTime().toISO8601(true));
    v->setProperty("result","INCOMPLETE");
    v->setProperty("detail","Probe started; if this report remains incomplete, the process was interrupted or crashed before completion.");
    return file.replaceWithText(juce::JSON::toString(owner,true));
}
juce::File siblingVst3(){
    auto current=juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    for(int i=0;i<6;++i){auto path=current.getChildFile("VST3").getChildFile("LIBERTY MAESTRO.vst3");if(path.exists())return path;current=current.getParentDirectory();}
    return {};
}
class Panel final:public juce::Component{
public:
    Panel(){
        for(auto* b:{&browse,&start,&open})addAndMakeVisible(*b);
        addAndMakeVisible(format);addAndMakeVisible(language);addAndMakeVisible(longRun);addAndMakeVisible(path);addAndMakeVisible(results);addAndMakeVisible(status);
        format.addItem("VST3",1);
#if JUCE_MAC
        format.addItem(utf("Audio Unit installé"),2);
#endif
        format.setSelectedId(1);format.onChange=[this]{refreshPath();};language.addItem("FR",1);language.addItem("EN",2);language.setSelectedId(1);language.onChange=[this]{translate();};
        browse.setButtonText(utf("Choisir le VST3…"));start.setButtonText("Lancer les tests");open.setButtonText("Ouvrir le rapport");open.setEnabled(false);
        results.setMultiLine(true);results.setReadOnly(true);results.setScrollbarsShown(true);results.setText(utf("Test du véritable binaire dans un hôte indépendant.\nLe rapport ne remplace pas les essais dans Logic, Bitwig ou sur un périphérique audio réel."));
        status.setText(utf("Prêt — sélectionner le format"),juce::dontSendNotification);
        selected=siblingVst3();translate();setSize(760,530);
        browse.onClick=[this]{chooser=std::make_unique<juce::FileChooser>(tr("Choisir LIBERTY MAESTRO.vst3","Select LIBERTY MAESTRO.vst3"),selected,"*.vst3");
            juce::Component::SafePointer<Panel> safe(this);chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::canSelectDirectories,[safe](const juce::FileChooser& f){if(!safe)return;if(f.getResult().exists())safe->selected=f.getResult();safe->refreshPath();safe->chooser.reset();});};
        start.onClick=[this]{start.setEnabled(false);browse.setEnabled(false);format.setEnabled(false);language.setEnabled(false);longRun.setEnabled(false);status.setText(tr("Qualification en cours…","Qualification running…"),juce::dontSendNotification);
            juce::Component::SafePointer<Panel> safe(this);juce::Timer::callAfterDelay(80,[safe]{if(safe)safe->run();});};
        open.onClick=[this]{if(report.existsAsFile())report.startAsProcess();};
    }
    void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff151e2a));g.setColour(juce::Colour(0xffe7ad72));g.setFont(juce::FontOptions(23.f,juce::Font::bold));g.drawText("LIBERTY MAESTRO  /  QUALIFICATION",getLocalBounds().reduced(18).removeFromTop(36),juce::Justification::centredLeft);}
    void resized()override{auto a=getLocalBounds().reduced(18);a.removeFromTop(46);auto r=a.removeFromTop(36);format.setBounds(r.removeFromLeft(210).reduced(2));browse.setBounds(r.removeFromLeft(180).reduced(2));language.setBounds(r.removeFromRight(65).reduced(2));path.setBounds(a.removeFromTop(32));r=a.removeFromTop(38);start.setBounds(r.removeFromLeft(180).reduced(2));open.setBounds(r.removeFromLeft(180).reduced(2));longRun.setBounds(a.removeFromTop(29));status.setBounds(a.removeFromTop(35));results.setBounds(a.reduced(0,4));}
private:
    juce::String tr(const char* fr,const char* en)const{return utf(language.getSelectedId()==2?en:fr);}
    void translate(){
        auto old=format.getSelectedId();format.clear(juce::dontSendNotification);format.addItem("VST3",1);
#if JUCE_MAC
        format.addItem(tr("Audio Unit installé","Installed Audio Unit"),2);
#endif
        format.setSelectedId(old>0?old:1,juce::dontSendNotification);
        browse.setButtonText(tr("Choisir le VST3…","Choose VST3…"));start.setButtonText(tr("Lancer les tests","Run tests"));open.setButtonText(tr("Ouvrir le rapport","Open report"));longRun.setButtonText(tr("Endurance : 30 min simulées (hors ligne)","Endurance: 30 simulated minutes (offline)"));
        if(!report.existsAsFile()){status.setText(tr("Prêt — sélectionner le format","Ready — select format"),juce::dontSendNotification);
            results.setText(tr("Test du véritable binaire dans un hôte indépendant.\nLe rapport ne remplace pas les essais dans Logic, Bitwig ou sur un périphérique audio réel.","Actual binary probe in an independent host.\nThe report does not replace Logic, Bitwig or real audio-device tests."));}
        refreshPath();
    }
    void refreshPath(){bool vst=format.getSelectedId()==1;browse.setEnabled(vst);path.setText(vst?(selected.exists()?selected.getFullPathName():tr("Aucun VST3 sélectionné","No VST3 selected")):tr("Audio Unit enregistré : Lmst / Lbms","Registered Audio Unit: Lmst / Lbms"),juce::dontSendNotification);start.setEnabled(!vst||selected.exists());}
    void run(){
        bool vst=format.getSelectedId()==1;
        auto desktop=juce::File::getSpecialLocation(juce::File::userDesktopDirectory);
        report=desktop.getNonexistentChildFile("Liberty-Maestro-Qualification-"+juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S"),".json");
        const auto identifier=vst?selected.getFullPathName():juce::String(auIdentifier);const auto kind=vst?"VST3":"AudioUnit";
        writeStarted(report,kind,identifier);auto result=probe(kind,identifier,longRun.getToggleState());
        bool saved=report.replaceWithText(result.report);open.setEnabled(saved);
        results.setText(result.summary+"\n\n"+(saved?tr("Rapport : ","Report: ")+report.getFullPathName():tr("Impossible d’enregistrer le rapport sur le Bureau.","Could not save report on Desktop.")));
        status.setText(result.passed?tr("Terminé — tests automatiques réussis","Done — automatic tests passed"):tr("Terminé — anomalie détectée","Done — an issue was detected"),juce::dontSendNotification);
        language.setEnabled(true);format.setEnabled(true);longRun.setEnabled(true);refreshPath();
    }
    juce::ComboBox format,language;juce::ToggleButton longRun;juce::TextButton browse,start,open;juce::Label path,status;juce::TextEditor results;
    juce::File selected,report;std::unique_ptr<juce::FileChooser> chooser;
};
class Window final:public juce::DocumentWindow{
public:
    Window():DocumentWindow("Liberty Maestro Qualification",juce::Colour(0xff151e2a),DocumentWindow::closeButton|DocumentWindow::minimiseButton){
        setUsingNativeTitleBar(true);setContentOwned(new Panel,true);setResizable(true,true);setResizeLimits(640,430,1600,1000);centreWithSize(760,530);setVisible(true);}
    void closeButtonPressed()override{juce::JUCEApplication::getInstance()->systemRequestedQuit();}
};
class Application final:public juce::JUCEApplication{
public:
    const juce::String getApplicationName()override{return "Liberty Maestro Qualification";}
    const juce::String getApplicationVersion()override{return version;}
    void initialise(const juce::String&)override{
        const auto args=getCommandLineParameterArray();
        if(args.size()==3&&args[0]=="--ci"){
            juce::File file(args[2]);writeStarted(file,"VST3",args[1]);auto result=probe("VST3",args[1],true);bool written=file.replaceWithText(result.report);setApplicationReturnValue(result.passed&&written?0:1);quit();return;}
        window=std::make_unique<Window>();
    }
    void shutdown()override{window.reset();}
private:std::unique_ptr<Window> window;
};
}
START_JUCE_APPLICATION(Application)

