#pragma once
#include "PresetEngine.h"
#include "InstrumentRack.h"
class PresetStore final {
public:
    struct Entry {juce::String id,name;maestro::PresetCategory category;bool factory=false,favorite=false;int factoryIndex=-1;uint8_t scope=0;};
    struct Payload {maestro::PresetConfig config;juce::String name;maestro::PresetCategory category=maestro::PresetCategory::User;std::unique_ptr<juce::XmlElement> root;};
    PresetStore();
    std::vector<Entry> list(bool french)const;
    bool read(const Entry&,Payload&)const;
    bool readFile(const juce::File&,Payload&)const;
    bool save(Payload&,const juce::String& existingId,juce::String& writtenId);
    bool writeFile(const juce::File&,const Payload&)const;
    bool toggleFavorite(const juce::String&);
    bool isFavorite(const juce::String&)const;
private:
    juce::File root,favorites;
    static constexpr int64_t maxFile=80LL*1024*1024;
    static bool validId(const juce::String&);
    juce::StringArray favoritesList()const;
    juce::File path(const juce::String&)const;
};
