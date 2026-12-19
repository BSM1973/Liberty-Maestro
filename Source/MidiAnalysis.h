#pragma once
#include "Orchestration.h"
#include <vector>
namespace maestro {
enum class Mode { Unknown, Major, Minor };
enum class ChordQuality { Unknown, Major, Minor, Diminished, Augmented, Sus2, Sus4, Dominant7, Major7, Minor7, HalfDiminished7, Diminished7 };
struct KeyEstimate { int root=-1; Mode mode=Mode::Unknown; float confidence=0; };
struct ChordSpan { int start=0,end=0,root=-1,bass=-1,inversion=-1; ChordQuality quality=ChordQuality::Unknown; float confidence=0,tension=0; };
struct KeyRegion { int start=0,end=0; KeyEstimate key; };
struct Phrase { int start=0,end=0,noteCount=0; };
struct Section { int start=0,end=0,label=0; float density=0,tension=0; };
struct Analysis {
    bool usable=false;
    int end=0;
    KeyEstimate globalKey;
    std::vector<ChordSpan> chords;
    std::vector<KeyRegion> keys;
    std::vector<Note> melody,counterMelody;
    std::vector<Phrase> phrases;
    std::vector<Section> sections;
};
Analysis analyzeMidi(const Piece&);
const char* pitchName(int root) noexcept;
const char* chordSuffix(ChordQuality quality) noexcept;
}
