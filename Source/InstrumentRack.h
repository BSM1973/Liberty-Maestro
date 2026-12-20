#pragma once
#include "PreviewSchedule.h"
#include "DawTransport.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>
#include <atomic>
#include <thread>
#include <mutex>
class InstrumentRack final : public std::enable_shared_from_this<InstrumentRack> {
public:
    struct SlotInfo {juce::String name,status;bool loaded=false,loading=false,pending=false,mute=false,solo=false;float gain=.75f,pan=0;int channel=1;};
    using Infos=std::array<SlotInfo,maestro::roles.size()>;
    InstrumentRack();~InstrumentRack();
    void prepare(double,int);void release();
    bool render(juce::AudioBuffer<float>&,const juce::MidiBuffer&,const maestro::DawBatch* synced=nullptr);
    bool load(size_t,const juce::PluginDescription&,const juce::MemoryBlock& state={});
    bool retryLoad(const juce::PluginDescription&);
    bool restore(size_t);void unload(size_t);
    void mix(size_t,float,float,bool,bool,int);void audition(size_t);
    Infos info()const;
    std::shared_ptr<juce::AudioPluginInstance> instance(size_t)const;
    double rate()const;
    uint64_t syncRevision()const noexcept{return slotRevision.load(std::memory_order_relaxed);}
    bool begin(maestro::PreviewSchedule,double);void stop();
    bool isPlaying()const;
    void save(juce::XmlElement&);void read(const juce::XmlElement&);
    static bool validatePresetRack(const juce::XmlElement&);
    static bool validateSessionRack(const juce::XmlElement&);
    void close();
private:
    struct Slot {
        std::shared_ptr<juce::AudioPluginInstance> plugin;
        juce::PluginDescription description;
        juce::MemoryBlock saved;
        juce::AudioBuffer<float> scratch;
        juce::MidiBuffer midi;
        juce::String status;
        float gain=.75f,pan=0;int channel=1;bool mute=false,solo=false,loading=false,pending=false,fault=false,panic=false;
        unsigned request=0;
    };
    void install(size_t,unsigned,std::shared_ptr<juce::AudioPluginInstance>,juce::String);
    bool configure(juce::AudioPluginInstance&);
    void panicAll();
    mutable juce::SpinLock mutex;
    juce::AudioPluginFormatManager formats;
    std::array<Slot,maestro::roles.size()> slots;
    maestro::PreviewSchedule schedule;
    std::array<size_t,maestro::roles.size()> cursors{};
    double sampleRate=44100;int maximumBlock=512;
    int64_t playSample=0;
    size_t selected=0;
    std::atomic<bool> missedBlock{false},stopChecks{false};
    std::mutex workersMutex;
    std::array<std::thread,maestro::roles.size()> workers;
    std::array<std::shared_ptr<std::atomic<bool>>,maestro::roles.size()> workerCancels;
    std::atomic<uint64_t> slotRevision{0};
    bool playing=false,prepared=false,closing=false;
};
