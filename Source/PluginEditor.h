#pragma once
#include "PluginProcessor.h"
#include "MidiEditorPanel.h"
#include "InstrumentPanel.h"
#include "PerformancePanel.h"
#include "DawPanel.h"
#include "ScorePanel.h"
#include "PresetPanel.h"
#include "MaestroTheme.h"
#include "UiLayout.h"
class MaestroEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit MaestroEditor(MaestroProcessor&);
    ~MaestroEditor() override { stopTimer(); chooser.reset(); tooltips.reset(); setLookAndFeel(nullptr); }
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    void parentHierarchyChanged() override;
    void mouseDown(const juce::MouseEvent&) override;
private:
    void refresh();
    void navigate(int);
    void timerCallback() override;
    void toggleFullScreen();
    void updateFullScreenButton();
    juce::ResizableWindow* standaloneWindow() const;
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
    MaestroTheme theme;
    MidiEditorPanel midiPanel;
    InstrumentPanel instrumentPanel;
    PerformancePanel performancePanel;
    DawPanel dawPanel;
    ScorePanel scorePanel;
    PresetPanel presetPanel;
    juce::TextButton importButton, demoButton, generateButton, exportButton, applyKey, playButton, stopButton, fullScreen;
    std::array<juce::TextButton,9> navigation;
    int activePage=1;
    bool standalone=false, hostExpanded=false;
    juce::Point<int> savedEditorSize{1120,700};
    maestro::ui::MainLayout layout;
    juce::ToggleButton artEnabled, expressionEnabled;
    juce::ComboBox language, style, engine, mapRole, mapArt;
    juce::Slider intensity,density,variation,mapNote;
    juce::Label styleLabel,intensityLabel,densityLabel,variationLabel,status,transportLabel;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::TooltipWindow> tooltips;
    juce::Rectangle<int> score;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MaestroEditor)
};
