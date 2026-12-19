#pragma once
#include "PreviewSchedule.h"
namespace maestro {
enum class DawRoute { Off, Rack, Midi, Both };
struct DawSettings {DawRoute route=DawRoute::Off;double origin=0.;bool chase=true;};
DawSettings sanitizeDaw(DawSettings) noexcept;
struct HostBlock {
    bool valid=false,playing=false,looping=false;
    double ppq=0.,bpm=120.,sampleRate=44100.,loopStart=0.,loopEnd=0.;
    int samples=0;
};
struct DawSchedule {
    int ppq=480,end=0;
    TickTracks events;
    struct Interval{int start,end,velocity;};
    using NoteIndex=std::array<std::vector<Interval>,128>;
    std::array<NoteIndex,roles.size()> notes;
    std::array<std::vector<KeyswitchEvent>,roles.size()> switches;
    std::array<std::array<std::vector<ControllerPoint>,4>,roles.size()> controllers;
};
DawSchedule makeDawSchedule(const Piece&,const ArticulatedArrangement&,const EditableTracks&);
struct BlockMidi {int offset;uint8_t status,a,b;};
constexpr size_t dawMaxEvents=4096;
struct DawBatch {
    std::array<std::array<BlockMidi,dawMaxEvents>,roles.size()> events{};
    std::array<size_t,roles.size()> count{};
    bool overflow=false;
    void clear() noexcept{count.fill(0);overflow=false;}
};
class DawTransport {
public:
    void render(const DawSchedule&,const DawSettings&,const HostBlock&,uint64_t revision,DawBatch&) noexcept;
    void flush(DawBatch&,int offset=0) noexcept;
    void reset() noexcept;
    void invalidate() noexcept{running=false;}
private:
    struct Active {std::array<bool,128> notes{};bool sustain=false;};
    std::array<Active,roles.size()> active{};
    bool running=false;
    double expected=0.;
    uint64_t previousRevision=0;
    bool push(DawBatch&,size_t,int,uint8_t,uint8_t,uint8_t,bool cleanup=false) noexcept;
    void release(DawBatch&,int) noexcept;
    void chase(const DawSchedule&,double,int,DawBatch&) noexcept;
    void segment(const DawSchedule&,double,double,double,int,int,DawBatch&) noexcept;
};
}
