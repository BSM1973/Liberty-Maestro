#pragma once
#include "PluginProcessor.h"
class PerformancePanel final : public juce::Component {
public:
    explicit PerformancePanel(MaestroProcessor&);
    void update(const MaestroProcessor::Snapshot&);
    void resized() override;
    void paint(juce::Graphics&) override;
    std::function<void()> changed;
private:
    juce::String tr(const char*,const char*)const;
    void translate();void loadRole();void storeRole();void commit();
    size_t selectedRole()const;
    MaestroProcessor& processor;
    maestro::PerformanceSettings draft;
    std::array<std::vector<maestro::ControllerPoint>,maestro::roles.size()> cc11,cc1;
    std::array<bool,maestro::roles.size()> locked{},manual{};
    int end=0;
    bool french=true,updating=false;
    juce::ToggleButton enabled,modulation;
    juce::ComboBox profile,role;
    juce::Label dynLabel,timingLabel,phraseLabel,seedLabel;
    juce::Slider dynamics,timing,phrasing,seed;
    juce::TextButton apply,reset;
    juce::Rectangle<int> plot;
};
