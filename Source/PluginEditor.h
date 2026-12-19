#pragma once
#include "PluginProcessor.h"
#include "MidiEditorPanel.h"
#include "InstrumentPanel.h"
#include "PerformancePanel.h"
#include "DawPanel.h"
#include "ScorePanel.h"
#include "PresetPanel.h"
class MaestroEditor final : public juce::AudioProcessorEditor {
public:
    explicit MaestroEditor(MaestroProcessor&);
    ~MaestroEditor() override { chooser.reset(); setLookAndFeel(nullptr); }
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
private:
    void refresh();
    void translate();
    void chooseFile(bool exportFile);
    void paintAnalysis(juce::Graphics&);
    void paintArticulations(juce::Graphics&);
    void refreshMapping();
    void updateArticulationControls();
    juce::String keyLabel(const maestro::KeyEstimate&) const;
    juce::String chordLabel(const maestro::ChordSpan&) const;
    
    juce::String tr(const char* fr,const char* en)const;
    MaestroProcessor& processor;
    MaestroProcessor::Snapshot view;
    juce::LookAndFeel_V4 theme;
    MidiEditorPanel midiPanel;
    InstrumentPanel instrumentPanel;
    PerformancePanel performancePanel;
    DawPanel dawPanel;
    ScorePanel scorePanel;
    PresetPanel presetPanel;
    juce::TextButton importButton, demoButton, generateButton, exportButton, applyKey;
    juce::ToggleButton artEnabled, expressionEnabled;
    juce::ComboBox language, style, engine, page, mapRole, mapArt;
    juce::Slider intensity,density,variation,mapNote;
    juce::Label styleLabel,intensityLabel,densityLabel,variationLabel,status;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> score;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MaestroEditor)
};
