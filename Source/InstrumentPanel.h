#pragma once
#include "PluginProcessor.h"
#include "UiLayout.h"
#include "PluginBrowser.h"
#include <optional>
class InstrumentPanel final : public juce::Component,private juce::Timer {
public:
    explicit InstrumentPanel(MaestroProcessor&);
    ~InstrumentPanel() override;
    void updateLanguage(bool);
    void resized() override;void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
private:
    class HostedWindow final:public juce::DocumentWindow{
    public:
        HostedWindow(std::shared_ptr<juce::AudioPluginInstance>,juce::AudioProcessorEditor*);
        ~HostedWindow() override{clearContentComponent();}
        void closeButtonPressed()override{setVisible(false);}
        std::shared_ptr<juce::AudioPluginInstance> plugin;
    };
    void timerCallback()override;
    void translate();void updateCatalog();void showBrowser();void updateSlot();void applyMix();void openSelected();void rowMix(size_t,bool);
    juce::String tr(const char*,const char*)const;juce::String localizedStatus(juce::String)const;size_t selectedRole()const;
    MaestroProcessor& processor;
    bool french=true;
    juce::TextButton scan,add,stopScan,retry,report,load,restore,open,remove,play,stop,browse;
    juce::ComboBox role,channel;
    juce::Component::SafePointer<juce::DialogWindow> browserWindow;
    std::optional<juce::PluginDescription> chosen;
    juce::Slider gain,pan;
    juce::ToggleButton mute,solo;
    juce::Label status,slotStatus;
    InstrumentRack::Infos info;
    std::array<std::unique_ptr<HostedWindow>,maestro::roles.size()> windows;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> table;
    std::array<juce::TextButton,maestro::roles.size()> rowMute,rowSolo;
    maestro::ui::RackLayout layout;
    bool hadScan=false;
    size_t lastCatalogSize=0;
};

