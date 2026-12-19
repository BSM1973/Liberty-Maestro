#pragma once
#include "Articulation.h"
#include <cstdint>
#include <deque>
namespace maestro {
inline constexpr std::array<int,4> editorControllers{{1,7,11,64}};
struct EditableNote { Note note; int articulation=-1; };
struct EditableTrack {
    std::vector<EditableNote> notes;
    std::array<std::vector<ControllerPoint>,4> cc;
    std::array<bool,4> ccEdited{};
    bool locked=false,dirty=false;
};
using EditableTracks=std::array<EditableTrack,roles.size()>;
using NoteIndices=std::vector<size_t>;
inline constexpr std::array<PitchRange,7> editorRanges{{{55,84},{43,72},{60,91},{48,78},{28,52},{35,81},{36,79}}};
class MidiEditorDocument {
public:
    void reset(const Arrangement&,int end,bool keepLocked=false);
    const EditableTracks& tracks()const noexcept{return data;}
    Arrangement arrangement()const;
    ArticulationOverrides overrides()const;
    bool insert(size_t role,Note);
    bool erase(size_t role,const NoteIndices&);
    bool split(size_t role,size_t index,int tick);
    bool move(size_t role,const NoteIndices&,int tickDelta,int pitchDelta);
    bool resize(size_t role,const NoteIndices&,int delta);
    bool velocity(size_t role,const NoteIndices&,int value);
    bool articulation(size_t role,const NoteIndices&,int value);
    bool quantize(size_t role,const NoteIndices&,int grid);
    bool humanize(size_t role,const NoteIndices&,int maxTicks,uint32_t seed);
    bool controller(size_t role,size_t lane,int tick,int value,const std::vector<ControllerPoint>& baseline={});
    bool removeController(size_t role,size_t lane,int tick,int tolerance,const std::vector<ControllerPoint>& baseline={});
    bool resetController(size_t role,size_t lane);
    bool lock(size_t role,bool);
    bool undo();bool redo();
    bool canUndo()const noexcept{return !past.empty();}bool canRedo()const noexcept{return !future.empty();}
    std::vector<uint8_t> encode()const;
    bool restore(const void*,size_t);
private:
    struct Change{size_t role;EditableTrack before,after;};
    bool usable(size_t role)const noexcept;
    bool commit(size_t role,EditableTrack,bool markDirty=true);
    bool validate(size_t role,EditableTrack&)const;
    static bool indices(const EditableTrack&,const NoteIndices&);
    void prune();
    EditableTracks data{};
    int endTick=0;
    std::deque<Change> past,future;
};
}
