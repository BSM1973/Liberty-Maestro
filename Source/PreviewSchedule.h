#pragma once
#include "MidiEditor.h"
namespace maestro {
struct TempoPoint {int tick;int microsPerQuarter;};
struct PreviewEvent {int64_t sample=0;uint8_t status=0,data1=0,data2=0;};
struct PreviewSchedule {
    std::array<std::vector<PreviewEvent>,roles.size()> tracks;
    int64_t endSample=0;
};
PreviewSchedule makePreviewSchedule(const Piece&,const ArticulatedArrangement&,const EditableTracks&,std::vector<TempoPoint>,double sampleRate);
}
