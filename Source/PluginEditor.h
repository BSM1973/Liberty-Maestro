#pragma once
#include "PluginProcessor.h"
class MaestroEditor final : public juce::AudioProcessorEditor {
public:
    explicit MaestroEditor(MaestroProcessor&);
    ~MaestroEditor() override { chooser.reset(); setLookAndFeel(nullptr); }
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    void refresh();
    void translate();
    void chooseFile(bool exportFile);
    juce::String tr(const char* fr,const char* en)const;
    MaestroProcessor& processor;
    MaestroProcessor::Snapshot view;
    juce::LookAndFeel_V4 theme;
    juce::TextButton importButton, demoButton, generateButton, exportButton;
    juce::ComboBox language, style;
    juce::Slider intensity,density,variation;
    juce::Label styleLabel,intensityLabel,densityLabel,variationLabel,status;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> score;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MaestroEditor)
};
