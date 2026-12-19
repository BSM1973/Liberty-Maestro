#pragma once
#include "PluginProcessor.h"
#include "PresetStore.h"
class PresetPanel final:public juce::Component,private juce::ListBoxModel {
public:
    explicit PresetPanel(MaestroProcessor&);
    ~PresetPanel() override{chooser.reset();browser.setModel(nullptr);}
    void updateLanguage(bool);
    void resized() override;
    std::function<void()> changed;
private:
    int getNumRows()override;
    void paintListBoxItem(int,juce::Graphics&,int,int,bool)override;
    void selectedRowsChanged(int)override;
    juce::String tr(const char*,const char*)const;
    void translate();void reload(const juce::String& preferred={});void filter(const juce::String& preferred={});
    const PresetStore::Entry* selected()const;
    void applySelected();void saveCurrent(bool overwrite);void chooseFile(bool exporting);void favoriteSelected();
    juce::String scopeLabel(uint8_t)const;
    MaestroProcessor& processor;
    PresetStore store;
    bool french=true,updating=false;
    std::vector<PresetStore::Entry> entries,visibleEntries;
    juce::ListBox browser;
    juce::ComboBox category,saveType,saveCategory;
    juce::TextEditor search,name;
    juce::ToggleButton favorites,regenerate,recallRack;
    juce::TextButton apply,favorite,save,saveAs,open,exportFile;
    juce::Label detail,status;
    std::unique_ptr<juce::FileChooser> chooser;
};
