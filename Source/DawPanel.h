#pragma once
#include "PluginProcessor.h"
class DawPanel final:public juce::Component,private juce::Timer {
public:
    explicit DawPanel(MaestroProcessor&);
    void update(const MaestroProcessor::Snapshot&);
    void resized() override;
    void paint(juce::Graphics&) override;
    std::function<void()> changed;
private:
    void timerCallback() override;
    void translate();void commit();
    juce::String tr(const char*,const char*)const;
    MaestroProcessor& processor;
    bool french=true;
    juce::ComboBox destination;
    juce::TextEditor origin;
    juce::ToggleButton chase;
    juce::TextButton capture,apply;
    juce::Label routeLabel,originLabel,transport,status,help;
    juce::Rectangle<int> table;
    maestro::DawSettings cfg;
};
