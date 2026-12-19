#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Orchestration.h"
#include "MidiAnalysis.h"
#include "ProfessionalOrchestration.h"
#include "Articulation.h"
#include "MidiEditor.h"
#include "Performance.h"
#include "DawTransport.h"
#include "ScoreExport.h"
#include "PresetEngine.h"
#include <atomic>
#include "InstrumentRack.h"
#include "PluginScanner.h"
#include <functional>
#include <mutex>
class MaestroProcessor final : public juce::AudioProcessor {
public:
    struct Snapshot { maestro::Piece piece; maestro::Analysis analysis; maestro::Arrangement arrangement; maestro::ArticulatedArrangement articulated; maestro::ArticulationSettings articulationSettings; maestro::PerformanceSettings performance; maestro::DawSettings daw; maestro::EditableTracks edits; bool canUndo=false,canRedo=false; maestro::Settings settings; juce::String name; bool french=true; bool professional=true; uint64_t revision=0; };
    MaestroProcessor();
    ~MaestroProcessor() override;
    void prepareToPlay(double,int) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "LIBERTY MAESTRO"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
    Snapshot snapshot() const;
    uint64_t revision()const noexcept{return publishedRevision.load();}
    bool loadMidi(const juce::File&);
    bool exportMidi(const juce::File&) const;
    bool exportMidi(const juce::File&,maestro::ExportOptions) const;
    bool exportScore(const juce::File&,maestro::ExportOptions) const;
    void loadDemo();
    void regenerate(maestro::Settings,bool professional);
    void setFrench(bool);
    void configureArticulations(const maestro::ArticulationSettings&);
    void configurePerformance(const maestro::PerformanceSettings&);
    bool editMidi(const std::function<bool(maestro::MidiEditorDocument&)>&);
    bool startPreview();
    maestro::PresetConfig capturePreset()const;
    bool applyPreset(const maestro::PresetConfig&,bool regenerateUnlocked);
    void configureDaw(maestro::DawSettings);
    struct DawStatus {bool valid,playing,looping,overflow;double ppq,bpm;};
    DawStatus dawStatus()const noexcept;
    std::shared_ptr<InstrumentRack> rack=std::make_shared<InstrumentRack>();
    MaestroScannerService scanner;
private:
    bool loadBytes(const juce::MemoryBlock&, const juce::String&);
    mutable std::mutex modelMutex;
    std::atomic<uint64_t> publishedRevision{0};
    void syncEdits(); // modelMutex held
    maestro::MidiEditorDocument document;
    Snapshot model;
    juce::MemoryBlock original;
    juce::MidiMessageSequence metadata;
    juce::SpinLock dawMutex;
    maestro::DawSchedule dawSchedule;
    maestro::DawSettings dawConfig;
    uint64_t dawRevision=0,previousRackRevision=0;
    maestro::DawTransport dawEngine;
    maestro::DawBatch dawBatch;
    maestro::DawRoute appliedRoute=maestro::DawRoute::Off;
    double dawSampleRate=44100.;
    std::atomic<bool> hostValid{false},hostPlaying{false},hostLooping{false},hostOverflow{false};
    std::atomic<double> hostPpq{0.},hostBpm{120.};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MaestroProcessor)
};
