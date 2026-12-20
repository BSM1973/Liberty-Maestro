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
    size_t catalogueSize()const{std::lock_guard<std::mutex> l(mutex);return entries.size();}
    bool clearQuarantine();
    static juce::File helperExecutable();
    juce::File reportFile()const{return root.getChildFile("scan-report.txt");}
private:
    void scan(juce::File);
    enum class ProbeResult { ok, launchFailed, timeout, cancelled, processFailed, missingResult };
    ProbeResult child(const juce::StringArray&,const juce::File&,int timeoutMs);
    static juce::String reason(ProbeResult);
    void update(juce::String);
    void loadCatalogue();void saveCatalogue();
    juce::File root,helper;
    mutable std::mutex mutex;
    std::vector<juce::PluginDescription> entries;
    juce::String progress;
    std::atomic<bool> busy{false},cancelled{false};
    std::thread worker;
};

