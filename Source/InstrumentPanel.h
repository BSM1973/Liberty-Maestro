#pragma once
#include "PluginProcessor.h"
class InstrumentPanel final : public juce::Component,private juce::Timer {
public:
    explicit InstrumentPanel(MaestroProcessor&);
    ~InstrumentPanel() override;
    void updateLanguage(bool);
    void resized() override;void paint(juce::Graphics&) override;
private:
    class HostedWindow final:public juce::DocumentWindow{
    public:
        HostedWindow(std::shared_ptr<juce::AudioPluginInstance>,juce::AudioProcessorEditor*);
        ~HostedWindow() override{clearContentComponent();}
        void closeButtonPressed()override{setVisible(false);}
        std::shared_ptr<juce::AudioPluginInstance> plugin;
    };
    void timerCallback()override;
    void translate();void updateCatalog();void updateSlot();void applyMix();
    juce::String tr(const char*,const char*)const;size_t selectedRole()const;
    MaestroProcessor& processor;
    bool french=true;
    juce::TextButton scan,add,stopScan,retry,load,restore,open,remove,play,stop;
    juce::ComboBox role,catalog,channel;
    juce::TextEditor search;
    juce::Slider gain,pan;
    juce::ToggleButton mute,solo;
    juce::Label status,slotStatus;
    std::vector<juce::PluginDescription> shown;
    InstrumentRack::Infos info;
    std::array<std::unique_ptr<HostedWindow>,maestro::roles.size()> windows;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> table;
    bool hadScan=false;
};
