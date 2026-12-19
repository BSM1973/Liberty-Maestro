#pragma once
#include "ProfessionalOrchestration.h"
namespace maestro {
enum class Articulation { Sustain, Legato, Staccato, Spiccato, Pizzicato, Marcato, Tremolo, Trill, Crescendo, Diminuendo, Count };
inline constexpr size_t articulationCount=size_t(Articulation::Count);
using KeyswitchMap=std::array<std::array<int,articulationCount>,roles.size()>;
struct ArticulationSettings {
    bool enabled=true, expression=true;
    KeyswitchMap keys{};
    ArticulationSettings(){for(auto& row:keys)row.fill(-1);}
};
struct ArticulatedNote { Note note; Articulation articulation=Articulation::Sustain; };
struct ControllerPoint { int tick,value; };
struct KeyswitchEvent { int tick,duration,pitch; };
struct ArticulationTrack {
    std::vector<ArticulatedNote> notes;
    std::vector<ControllerPoint> expression;
    std::vector<KeyswitchEvent> switches;
    std::vector<ControllerPoint> modulation;
};
using ArticulationOverrides=std::array<std::vector<int>,roles.size()>;
using ArticulatedArrangement=std::array<ArticulationTrack,roles.size()>;
const char* articulationName(Articulation,bool french) noexcept;
bool setKeyswitch(ArticulationSettings&,size_t role,Articulation,int pitch) noexcept;
ArticulatedArrangement articulate(const Piece&,const Analysis&,const Arrangement&,Settings,const ArticulationSettings&,const ArticulationOverrides* overrides=nullptr);
}
