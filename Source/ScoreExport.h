#pragma once
#include "PreviewSchedule.h"
#include <string>
namespace maestro {
struct ExportRange {int firstBar=1,lastBar=0;}; // inclusive; 0 means final bar
struct ExportOptions {int role=-1;ExportRange bars{};bool programChanges=false;};
struct ClipRange {int start=0,end=0,firstBar=0,lastBar=0;bool valid()const noexcept{return end>start;}};
ClipRange resolveRange(const Piece&,ExportRange);
struct ExportClip {
    ClipRange range;
    int ppq=480;
    std::vector<TempoPoint> tempos;
    std::vector<Meter> meters;
    TickTracks tracks;
};
ExportClip makeExportClip(const Piece&,const ArticulatedArrangement&,const EditableTracks&,std::vector<TempoPoint>,ExportOptions);
std::vector<uint8_t> writeMidi(const ExportClip&,ExportOptions);
// Exact tick-based notation data; uses edited notes, not microtimed performance or keyswitches.
std::string writeMusicXml(const Piece&,const Arrangement&,ExportOptions,const std::string& title,bool french,std::vector<TempoPoint> tempos={});
struct StaffPitch {int diatonic=0;bool sharp=false;};
StaffPitch staffPitch(int midi) noexcept;
}
