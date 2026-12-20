#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <algorithm>
namespace maestro::host {
// Preserve the processor's advertised buses. Disabling secondary outputs can
// invalidate multi-timbral audio units and large sampler activation layouts.
constexpr int maxChannels=128;
inline int channels(const juce::AudioProcessor& p){
    return std::max(p.getTotalNumInputChannels(),p.getTotalNumOutputChannels());
}
inline bool supportedLayout(const juce::AudioProcessor& p){
    return p.acceptsMidi()&&p.getMainBusNumOutputChannels()>0&&channels(p)>0&&channels(p)<=maxChannels;
}
inline int scratchChannels(const juce::AudioProcessor& p){return std::max(2,channels(p));}
inline int monitorChannels(const juce::AudioProcessor& p){return std::min(2,p.getMainBusNumOutputChannels());}
}
