#pragma once
#include "MidiAnalysis.h"
namespace maestro {
struct PitchRange { int low,high; };
inline constexpr std::array<PitchRange,7> professionalRanges{{{55,84},{43,72},{60,91},{48,76},{28,52},{35,81},{36,79}}};
// Deterministic, source-aware orchestration. The legacy generate() remains unchanged.
Arrangement generateProfessional(const Piece&,const Analysis&,Settings);
}
