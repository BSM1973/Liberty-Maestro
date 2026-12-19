#pragma once
#include "PluginProcessor.h"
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
    juce::String keyLabel(const maestro::KeyEstimate&) const;
    juce::String chordLabel(const maestro::ChordSpan&) const;
    bool showingAnalysis=false;
    juce::String tr(const char* fr,const char* en)const;
    MaestroProcessor& processor;
    MaestroProcessor::Snapshot view;
    juce::LookAndFeel_V4 theme;
    juce::TextButton importButton, demoButton, generateButton, exportButton, analysisButton;
    juce::ComboBox language, style, engine;
    juce::Slider intensity,density,variation;
    juce::Label styleLabel,intensityLabel,densityLabel,variationLabel,status;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> score;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MaestroEditor)
};
