#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>
class MaestroScannerService final {
public:
    MaestroScannerService();~MaestroScannerService();
    bool start(const juce::File& specific={});
    void cancel(){cancelled=true;}
    bool isBusy()const{return busy.load();}
    juce::String status()const;
    std::vector<juce::PluginDescription> catalogue()const;
    bool clearQuarantine();
private:
    void scan(juce::File);
    bool child(const juce::StringArray&,const juce::File&,int timeoutMs);
    void update(juce::String);
    void loadCatalogue();void saveCatalogue();
    juce::File root,helper;
    mutable std::mutex mutex;
    std::vector<juce::PluginDescription> entries;
    juce::String progress;
    std::atomic<bool> busy{false},cancelled{false};
    std::thread worker;
};
