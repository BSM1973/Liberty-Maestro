# LIBERTY MAESTRO — v1.0.5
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

## Professional orchestration (v0.4)
- New default Pro engine uses detected chord spans, bass/inversions, source activity, phrases and tension. A Classic selector retains the previous deterministic generator.
- Ascending role-specific voicings choose unique chord-tone classes and minimize movement between consecutive voices.
- Register-limited strings, brass, winds, choir, bass, percussion and hybrid parts; rhythm-aligned accompaniment with bounded velocities.
- Uncertain frames use actual source pitch classes at note boundaries rather than inferring a new chord; silent regions remain silent.
- Sessions store the engine selector; existing v0.2/v0.3 sessions without this attribute restore the Classic engine.
- This is rule-based orchestration, not a fully validated classical-counterpoint or instrument-specific playability system.

## Advanced articulation (v0.5)
- Non-destructive onset-group decisions for sustain, legato, staccato, spiccato, pizzicato, marcato, tremolo, trill and phrase expression. Note gates/velocities and optional CC11 are applied at MIDI export.
- Separate articulation view; per-family keyswitch map, MIDI note number -1 (off) to 127, validation against duplicate switches and musical register. No built-in library-specific mapping; Sustain must be mapped first, and unmapped articulations fall back to Sustain. Drum switches and CC11 are disabled.
- New sessions enable articulation and expression; previous sessions without these attributes restore unmodified MIDI output. Settings/maps persist in host state.
- Tremolo/trill/legato timbre depends on the loaded sound library and a compatible mapping; no native sample playback. This stage is heuristic, not a physical orchestral performance simulator.

## Professional MIDI editor (v0.6)
- Piano Roll per orchestral family with other families as ghost notes; selectable time grid and 2/4/8/16-bar or full view with horizontal navigation.
- Select (Shift-click for multiple notes), draw, erase, split, drag/resize, velocity, quantize and bounded humanize. Manual articulation choice applies to simultaneous notes on the same MIDI channel.
- CC1/7/11/64 point editing: click to add/change, right-click to remove, Reset CC to revert. Edited CC11 replaces the automatic curve.
- Undo/redo is bounded; lock tracks to preserve edits during regeneration. Unlocked edits are replaced by regeneration; a new MIDI import resets the document.
- Editable note timing stays inside source length and the family register. Same-pitch overlaps are rejected to keep export note-off pairing valid. Binary edit state validated and saved in the host session.
- Native generated playback and physical UI qualification remain future tasks.

## Instrument hosting (v0.7)
- Seven instrument slots with VST3 and macOS AudioUnit scanning through a packaged child executable. One probe per candidate, 20-second timeout, pruning crashed/timed-out candidates through persistent quarantine; no in-process scanner fallback. Retry skipped clears quarantine.
- Searchable instrument catalogue, select family, load, open native editor, remove, gain/pan/mute/solo and MIDI channel. Only MIDI instruments with mono/stereo outputs are supported; extra buses disabled.
- Local preview uses imported tempo changes, rendered articulations, keyswitches and CCs; selected slot receives incoming live MIDI. Preview is independent of host transport. State and descriptor are saved (up to 8 MiB state per slot); restored slots require manual Restore to avoid automatically loading a faulty plugin.
- The scanner is isolated, not the loaded plugin DSP: a third-party plugin may still crash the host during instantiation or playback. Runtime and physical compatibility with Kontakt/SFZ Reborn must be tested. No notarization at this stage.

## Cinematic expression (v0.8)
- Non-destructive rendition layer applied after articulation and before MIDI export/preview. Intimate, Cinematic and Epic profiles; per-family dynamics, bounded common-onset micro-timing and phrase strength. Deterministic seed; pitches and articulation choices preserved; repeated-note durations are bounded against overlap.
- Phrase arcs and harmonic tension shape CC11, with local articulation-dependent swells; optional automatic CC1 is off by default because its meaning varies by library. Percussion has velocity/timing only. Manual CC1/CC11 takes precedence; locked tracks bypass the new layer. Generated curves are limited to 4096 points per family/channel to allow editing in Piano Roll.
- Expression page provides per-family controls and rendered CC1/CC11 overview. Apply commits changes; Reset restores defaults. Saved sessions include profile/seed and each family's settings; legacy sessions without Performance retain their prior rendition.
- This is rule-based performance rendering, not automatic library-specific dynamic mapping or a physically qualified musician performance. Micro-timing is measured in MIDI ticks relative to PPQ; actual milliseconds vary with tempo.

## Professional DAW integration (v0.9)
- DAW page: Off/free preview (default), internal rack, external MIDI, or both. PPQ origin can be entered or captured at the current DAW position. Host tempo/PPQ, play/stop and reported loop boundaries drive the scheduler; imported MIDI tempo is used only for free preview/export.
- Shared musical event schedule preserves expression, articulation keyswitches and CC editing. Fixed external MIDI channels: strings 1, brass 2, winds 3, choir 4, bass 5, percussion 10, hybrid 6. Internal rack uses each slot's configured channel; original incoming MIDI remains pass-through.
- Optional chase on playback start, seek, loop, and updated arrangements restores the latest keyswitch, controller values and notes still held at the seek point; generated note-offs and sustain release on stops/route changes/end. Chase is a retrigger, not a reconstruction of sample playback phase. In-block loops use the reported loop start/end and assume constant tempo within a block.
- The scheduler uses prebuilt tick/interval indexes with fixed-capacity event batches, bounded loop processing and overflow cleanup; rack locking is nonblocking. Host-owned MIDI buffers and third-party audio plugins may still allocate or block. Settings persist; legacy sessions open with synchronization off.
- MIDI output is a multichannel stream, not automatic creation of seven DAW tracks. Plugin formats and DAWs differ in exposing generated MIDI; verify routing and host transport in the target DAW. Use dedicated destination channels to avoid collisions with live incoming notes. Standalone without host PPQ/tempo should use free preview. No physical DAW tests are claimed.

## Professional score and export (v0.10)
- Partition / Export page: all families or individual family, first/last measure, detected structural section (rounded outward to whole measures), one-measure staff preview and navigation. The preview uses edited note pitches/timing, not humanized playback. It is an overview, not complete notation engraving; extreme pitches may be compressed into the displayed lane.
- Standard MIDI File format 1 exporter (conductor plus seven named channels, or conductor plus one selected family). Selected measure ranges are rebased to tick zero; crossing notes clipped, prior keyswitch/CC/tempo/meter restored, note-offs and sustain release emitted at the end. Program changes optional; original toolbar full-export retains GM programs.
- Native OS file drag to DAW from the Glisser MIDI button. Exports a unique temporary MIDI file, kept for up to seven days before stale-file cleanup on a later drag. DAW import must support external MIDI drops; file export is the fallback.
- Preliminary MusicXML 4.0 export uses edited score rather than performed gates/micro-timing, part names, exact tick divisions, metre, tempo, chord groups, voices, rests and ties across measure boundaries. Durations are not automatically engraved/quantized into conventional glyphs; percussion is pitched, no instrument-specific transposition or performance CC/keyswitches. Maximum 128 voices per part and 64 MiB XML output; excessive cases return an export error. Verify in notation software and host physical tests.
- All existing orchestration, Piano Roll, articulation, hosting and DAW sync features remain available.

## Professional orchestral presets and templates (v0.11)
- 17 deterministic factory parameter templates across Cinematic (4), Chamber (3), Epic (3), Hybrid (3), and Articulation/Expression (4). These are parameter presets, not sampled sound libraries or prewritten musical compositions. Factory templates do not overwrite existing custom keyswitch maps or hosted instruments.
- Presets browser with category/search/favorites, factory and user entries, Save / Save As, import/export portable .maestropreset files. Four save scopes: musical settings, articulation/expression/mappings, rack only, or full configuration. Up to 512 library files. User library and favorites are local to the OS account; no cloud sync.
- Applying a preset leaves source MIDI, manual Piano Roll notes and DAW sync settings unchanged by default. Opt-in Regenerate unlocked tracks invokes the existing generator and clears edit undo history, retaining locked tracks. A separate rack recall switch explicitly replaces the rack.
- Rack snapshots retain each slot's instrument descriptor, state (maximum 8 MiB each), gain/pan/mute/solo and MIDI channel, including empty slots. Preset save fails rather than silently dropping oversized hosted state. Rack recalls leave instruments pending manual Restore; no third-party code auto-loaded. Libraries and plugin binaries are not embedded.
- Strict versioned binary parameter codec inside a bounded XML envelope; reject invalid scopes, duplicate or unsafe keyswitches, malformed values, invalid rack slots, oversize files and DTD/entity declarations before application. Atomic file replacement via JUCE. Independent tests cover codec and presets/locked edits; real native file-dialog and hosted instrument restoration still require physical testing.

## Premium UI & professional workflow (v0.12)
- Nine permanent bilingual navigation tabs; context-specific orchestration inspector and full-width editors elsewhere. Unified source/import/export/language header and persistent preview/stop/DAW route/status footer.
- Original graphite/copper visual theme, rounded controls and menus, keyboard focus feedback, readable enabled/disabled states and tooltips. French default, English selectable; native standalone fullscreen control.
- Piano Roll now provides a measure ruler, pitch zoom (all, 24 or 12 semitones), vertical navigation, note labels, velocity colors and selection count. Pitch scrolling and Shift-wheel time navigation use the same coordinate system as note editing.
- Instrument rack with per-family selection, direct mute/solo, channel/gain/pan readouts, loaded/pending indicators and double-click to open the hosted instrument editor.
- Responsive geometry verified by 224 automated configurations for host and standalone, with/without inspector. Minimum editor 850 × 600, default 1120 × 700. Actual display scaling, native popups, fullscreen and readability on a physical 13-inch screen remain to be verified.
- Existing MIDI engines, rack audio rendering, preset format, DAW scheduling and export behavior are unchanged.

## Final integration & host compatibility (v0.13)
- Session recall parses the source, rack payload and MIDI edit document before changing the current project. Invalid edit/rack payloads leave the current document intact. Valid recall reconstructs the musical model and publishes a single final schedule; older sessions without edit/performance/DAW sections retain the existing defaults for those versions.
- All seven rack descriptors and mixer values are published together, previous asynchronous load callbacks are cancelled by request token, and restored instruments remain pending manual Restore. No new automatic third-party instantiation.
- An editor model revision lets an already-open editor refresh after host state restoration; stopped/released transport is no longer displayed as live.
- Core timing matrix: 105 combinations of five sample rates (44.1, 48, 88.2, 96, 192 kHz), seven buffer sizes (32–2048), three tempos (60/120/180 BPM); compare emitted note counts against the export event schedule and verify sample offsets and final note cleanup.
- Added JUCE-native processor test (CTest on macOS and Windows): virtual playhead, 15 sample-rate/buffer combinations, MIDI pass-through and generated output, empty-rack audio silence, missing-transport cleanup, session round-trip, edited lock state, rack mix persistence, exact MIDI export parity, MusicXML parsing, invalid edit rejection.
- Host simulator tests do not establish compatibility of the AU/VST3 wrapper inside real DAWs or the runtime of third-party instruments. See the physical checklist in docs/HostQualification.md.

## Physical host qualification kit (v0.14)
- Separate French-first FR/EN JUCE host application, Liberty Maestro Qualification, packaged beside the built plugin. It discovers the sibling VST3 or the registered macOS AU by manufacturer/subtype, checks that the binary matches the qualification application version and probes the actual wrapper (not the linked processor).
- 20 configurations (44.1/48/96/192 kHz × 32/64/256/1024/2048 samples), 64 callbacks each. Empty-rack finite/silent audio, MIDI offset bounds, VST3 note-on/off pass-through, state capture and fresh-instance recall. Records callback timings as offline observations, not hardware or DAW latency. AU MIDI output is recorded but not required; availability depends on the host. Editor presence is checked, not visual layout.
- JSON report contains OS, architecture, CPU, wrapper version, format, checks and per-case timing; saved on Desktop. CI runs the same VST3 probe and retains its report separately. AU registration and real DAW/audio-device tests remain physical tasks.
- Qualification folder also contains French instructions and two original PPQ MIDI fixtures (format 0/1 with tempo and meter changes). No third-party instrument is loaded by the automated wrapper probe. Test physical Logic/Bitwig, device, hosting, visual layout and endurance separately before Master Approval.

## Final regression & endurance (v0.15)
- Deterministic accelerated 30-minute scheduler endurance across 44.1/48/96 kHz, alternating buffer sizes 32–2048, tempo changes, seeks, loops, route changes, missing transport and revision changes. Strict event ledger checks bounds/order, duplicate note-ons, orphan note-offs, sustain reset and matched note pairs after each stop/flush. Tested independently of the hosted wrapper.
- All 17 factory presets: codec round-trip, edited locked-track serialization, performance rendering and exact MIDI export parity after restore.
- JUCE processor integration adds route transition cleanup to the old destination, 32 consecutive valid session recalls with locked notes, repeat-export parity and malformed rack rejection.
- Separate binary wrapper host now supports optional accelerated 30-minute processing (three 10-minute simulated phases at 44.1/48/96 kHz); enabled in CI and selectable in the qualification application. Records wall-clock vs simulated seconds, callback timing, MIDI pass-through counts, finite/silent audio and event offsets. No claim of physical real-time endurance or actual DAW latency from this test.
- Physical DAW, hosted-instrument, device, visual and 30-minute real-time tests remain required for Master Approval.

## Master approval candidate (v0.16)
- Feature freeze: DSP, orchestration, state formats, UI, scanner and scheduling behavior unchanged; version metadata only in the native sources.
- Native CI must pass all 15 named CTest suites and the actual VST3 wrapper's 20-case matrix and 30-minute simulated endurance before producing a platform-specific candidate manifest. CTest JUnit and wrapper JSON are preserved. SHA-256 fingerprints of the AU/VST3/Standalone entry-point binaries bind the candidate to its exact commit and CI run. These are not signed installers or complete package signatures.
- Qualification/Master-Approval.html is a local French report form requiring the candidate manifest, physical wrapper reports, actual DAW/device/visual checks per format, and 30 measured real-time minutes per platform with no crashes, dropouts, or hanging notes. No network and no code entry.
- tools/master_approval.py evaluate rejects missing or failed physical attestations, inconsistent candidate identity, mismatched versions, and reuse of the exact CI wrapper report. The output is EVIDENCE_COMPLETE_AWAITING_OWNER_APPROVAL, never an automatic commercial release. Evidence consistency validation is not independent proof of human tests.
- 11 synthetic gate tests exercise successful evidence assembly and rejection paths. No physical results are claimed by these tests. Real tests and explicit owner approval, installers, signing and notarization remain required.

## v1.0 — commercial release preparation
- Version metadata advanced to 1.0.0 on the frozen v0.16 codebase. No DSP, UI layout or session format changes.
- The same native qualification and candidate manifest gate applies to the actual v1.0 binaries; no previous build is relabelled.
- Liberty Release Center (BSM1973/Liberty-ECHO-86) packages exact CI-approved artifacts without recompilation; Mac Developer ID signing, notarization, stapling and installer verification are separate steps. Windows installer delivery is unsigned unless Authenticode verification is separately documented.
- Installers can be prepared for final physical tests. Commercial approval is distinct from installer availability and requires the physical evidence or the owner's explicit documented exception. No physical test results have been inferred from CI.

## Build
CMake 3.22+, C++17, Xcode or Visual Studio 2022 desktop C++ tools. JUCE is fetched at tag 8.0.6.
```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
For dependency-free engine tests: configure with `-DMAESTRO_BUILD_PLUGIN=OFF`.

## Limits for v1.0
Full notation engraving, instrument-aware transposition, and dedicated classical counterpoint rules remain future stages. Native compile and host testing must be verified by CI and physical tests. No installer or Apple notarization in this stage. JUCE licensing for commercial distribution must be covered by Liberty Music Software.

## v1.0.1 — French typography and window controls
- Explicit UTF-8 for status, separators and rack text; MSVC UTF-8 for all native targets.
- Standalone full screen and F11, with a restore button. AU/VST3 use host-safe editor enlargement, not native host fullscreen.
- Native application icon for macOS and Windows. No changes to musical engines or state formats.


## v1.0.2 — Complete plugin catalogue
- Uncapped VST3 and registered AU discovery; separate instruments/effects and format filters. AUv3 discovery includes async instantiation, with timeout and isolated process.
- New scan-only quarantine and v2 cache; old catalogue preserved, old scan blocks not imported. Retry clears only scanner quarantine and starts a scan. Detailed scan report includes per-format discovery, failures and empty metadata. Effect entries are visible but not loadable in the instrument rack.

## v1.0.3 — Native Audio Unit catalogue

Registered AU metadata is read directly from the macOS AudioComponent registry in one isolated inventory, without opening thousands of plug-ins. Instruments are classified by component type, effects remain visible under All types. Metadata is not a compatibility certificate; sample rate, bus layout, and instantiation are checked when the rack opens an instrument. CI must verify both registry metadata and actual isolated loading of Apple AUSampler.

## v1.0.4 — Multi-output hosting and instrument browser

Preserves native sampler bus layouts (up to 128 channels), allocates all advertised I/O channels, monitors the first main stereo pair. Before actual in-process instantiation, an isolated helper tests exact plug-in identity, creation, preparation, rendering and destruction with current rate/block size. This is a preflight, not a fully isolated audio bridge. The first retry after updating uses a fresh load-only quarantine namespace; explicit retry is scoped to the selected instrument. A normal failure is reported rather than permanently blocked. The browser offers manufacturer/category/format filters, multi-token search and persistent favorites. AU category metadata is limited; sampler categories are inferred from recognizable names. Third-party Kontakt/Opus versions require physical qualification.

## v1.0.5 — Native GUI instrument preflight

On macOS the isolated lifecycle test runs in a real signed JUCE application with a distinct bundle identity and initialized message loop. The scanner remains independent for inventory. Stage diagnostics retain the helper exit code; no unsafe retry in the main host is attempted after a failed preflight. Compatibility of commercial Kontakt/Opus remains to be verified on a physical installation.
