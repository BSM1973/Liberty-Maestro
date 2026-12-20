#include <juce_audio_utils/juce_audio_utils.h>
#include "HostedInstrumentPolicy.h"
#include <cmath>

// A genuine Cocoa/JUCE application, with a bundle identity, NSApplication
// lifecycle and live message loop. Never run vendor initialization in a
// console process or on a worker thread.
class MaestroLoadHost final : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override{return "Liberty Maestro Instrument Host";}
    const juce::String getApplicationVersion() override{return "1.0.5";}
    bool moreThanOneInstanceAllowed() override{return true;}
    void initialise(const juce::String&) override{
        auto args=getCommandLineParameterArray();
        if(args.size()!=4||args[0]!="loadcheck"){setApplicationReturnValue(2);quit();return;}
        result=juce::File(args[3]);report=std::make_unique<juce::XmlElement>("LoadCheckResult");
        report->setAttribute("host","native-gui");report->setAttribute("format",args[1]);
        auto request=juce::XmlDocument::parse(juce::File(args[2]));
        if(!request||!request->hasTagName("LoadCheck")||!request->getChildByName("PLUGIN")||
            !description.loadFromXml(*request->getChildByName("PLUGIN"))||description.pluginFormatName!=args[1]||!description.isInstrument){fail("Invalid instrument request");return;}
        rate=request->getDoubleAttribute("rate",44100.);block=request->getIntAttribute("block",512);
        if(!std::isfinite(rate)||rate<8000||rate>384000||block<1||block>32768){fail("Invalid rate or buffer");return;}
        report->setAttribute("name",description.name);report->setAttribute("rate",rate);report->setAttribute("block",block);
        stage("application-ready");
        juce::MessageManager::callAsync([this]{begin();});
    }
    void shutdown() override{}
    void systemRequestedQuit() override{quit();}
    void anotherInstanceStarted(const juce::String&) override{}
private:
    juce::AudioPluginFormatManager manager;
    juce::PluginDescription description;
    juce::File result;std::unique_ptr<juce::XmlElement> report;
    double rate=44100.;int block=512;
    void stage(const char* name){report->setAttribute("stage",name);juce::TemporaryFile temp(result);if(report->writeTo(temp.getFile()))temp.overwriteTargetFileWithTemporary();}
    void fail(juce::String error){if(report){report->setAttribute("error",error);stage("failed");}setApplicationReturnValue(6);quit();}
    void begin(){
        stage("format-registration");manager.addDefaultFormats();
        stage("instantiate-dispatch");
        manager.createPluginInstanceAsync(description,rate,block,[this](std::unique_ptr<juce::AudioPluginInstance> instance,const juce::String& error){
            auto holder=std::make_shared<std::unique_ptr<juce::AudioPluginInstance>>(std::move(instance));
            juce::MessageManager::callAsync([this,holder,error]{check(std::move(*holder),error);});
        });
    }
    void check(std::unique_ptr<juce::AudioPluginInstance> instance,const juce::String& error){
        stage("instantiate-returned");
        if(!instance){fail(error.isNotEmpty()?error:"Plugin returned no instance");return;}
        try{
            stage("layout");
            if(!maestro::host::supportedLayout(*instance)){instance.reset();fail("Unsupported MIDI/main output layout");return;}
            stage("prepare");instance->setRateAndBufferSizeDetails(rate,block);instance->prepareToPlay(rate,block);
            stage("render");juce::AudioBuffer<float> audio(maestro::host::channels(*instance),block);audio.clear();juce::MidiBuffer midi;instance->processBlock(audio,midi);
            stage("release");instance->releaseResources();
            stage("destroy");instance.reset();
            report->setAttribute("ok",true);stage("complete");setApplicationReturnValue(0);quit();
        }catch(...){fail("C++ exception during external instrument lifecycle");}
    }
};
START_JUCE_APPLICATION(MaestroLoadHost)
