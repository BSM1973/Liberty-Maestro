# LIBERTY MAESTRO — v0.3.0
Liberty Music Software · Intelligent MIDI Orchestration Studio

Native plugin architecture (C++17 / JUCE 8.0.6). Development on main only.

## Included
- Portable, deterministic C++ orchestration engine with seven roles, four styles and three controls.
- Native resizable FR/EN editor and MIDI score visualization.
- Standard MIDI File 0/1 PPQ import; multitrack format 1 export, preserving tempo and meter meta events.
- Original MIDI stored in the host session with controls and language; source is never rewritten by orchestration.
- Real-time callback has no model lock or allocation: silent audio output and incoming MIDI pass-through.
- Native CI for macOS ARM64 (AU/VST3/Standalone) and Windows x64 (VST3/Standalone).

## MIDI analysis (v0.3)
- Duration-weighted pitch-class analysis and major/minor tonal estimates; local two-bar regions detect tonal changes.
- Beat-frame recognition of eleven triad/seventh qualities, bass pitch class, slash chords and inversions, with uncertainty retained.
- Register-based candidate melody/counter-voice, phrase breaks from rests, four-bar harmonic fingerprints and estimated tension.
- Dedicated analysis timeline with clickable chord detail; analysis is cached outside the realtime callback. Orchestration output remains unchanged.
- Analysis is heuristic: not a full voice-separation or score-transcription engine, and short/ambiguous excerpts may remain unclassified.

## Build
CMake 3.22+, C++17, Xcode or Visual Studio 2022 desktop C++ tools. JUCE is fetched at tag 8.0.6.
```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
For dependency-free engine tests: configure with `-DMAESTRO_BUILD_PLUGIN=OFF`.

## Limits for v0.3
The native audio preview, generated MIDI playback to the DAW, mute/solo, external plug-in hosting, advanced orchestration revoicing and articulations are future stages. Native compile and host testing must be verified by CI and physical tests. No installer or Apple notarization in this stage. JUCE licensing for commercial distribution must be covered by Liberty Music Software.
