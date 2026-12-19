#pragma once
#include "Performance.h"
#include <string>
namespace maestro {
enum PresetScope:uint8_t { PresetOrchestration=1,PresetArticulation=2,PresetExpression=4,PresetKeys=8,PresetRack=16 };
inline constexpr uint8_t presetMusical=PresetOrchestration|PresetArticulation|PresetExpression|PresetKeys;
enum class PresetCategory { Cinematic, Chamber, Epic, Hybrid, Articulation, Rack, User, Count };
struct PresetConfig {
    uint8_t scope=presetMusical;
    Settings settings;
    bool professional=true;
    ArticulationSettings articulation;
    PerformanceSettings performance;
};
struct FactoryPreset {
    const char* id;const char* french;const char* english;PresetCategory category;
    PresetConfig config;
};
const std::vector<FactoryPreset>& factoryPresets();
const char* categoryName(PresetCategory,bool french) noexcept;
bool validPreset(const PresetConfig&) noexcept;
std::vector<uint8_t> encodePreset(const PresetConfig&);
bool decodePreset(const void*,size_t,PresetConfig&) noexcept;
void mergePreset(PresetConfig& destination,const PresetConfig& source) noexcept;
}
