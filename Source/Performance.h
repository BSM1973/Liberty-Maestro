#pragma once
#include "MidiEditor.h"
namespace maestro {
enum class PerformanceProfile { Intimate, Cinematic, Epic };
struct PerformanceRole {
    int dynamics=65,timing=25,phrasing=60;
};
struct PerformanceSettings {
    bool enabled=true,modulation=false;
    PerformanceProfile profile=PerformanceProfile::Cinematic;
    uint32_t seed=1973;
    std::array<PerformanceRole,roles.size()> role{};
};
// Rendering only: source notes, the edit document and articulation assignments are unchanged.
PerformanceSettings sanitizePerformance(PerformanceSettings) noexcept;
void applyPerformance(const Piece&,const Analysis&,const PerformanceSettings&,bool expressionEnabled,
                      const EditableTracks&,ArticulatedArrangement&);
}
