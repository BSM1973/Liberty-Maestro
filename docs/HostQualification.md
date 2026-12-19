# Liberty Maestro v0.16 — physical host qualification

Status: NOT RUN on physical hosts. Automated core and native processor tests are distinct from these physical tests. Do not mark the product Master Approved until both physical platforms have passing results and the owner explicitly approves.

The Qualification application in the build artifact probes the actual native wrapper and saves an offline JSON report on the machine running it. Run both the VST3 and registered AU (macOS), then perform the DAW/device/visual checklist. The wrapper report alone is not a physical DAW pass. v0.15 includes accelerated offline endurance; distinguish simulated seconds from wall seconds and from the required 30-minute real DAW/audio-device test.

## Matrix
| Platform / format | Host | Required |
|---|---|---|
| macOS ARM64 / AU | Logic Pro | audio rack, import/export, recall, automation of host transport; MIDI output only if host exposes it |
| macOS ARM64 / VST3 | Bitwig Studio | all routes, loop/seek, MIDI drag/drop, rack, session |
| Windows x64 / VST3 | Bitwig Studio or another VST3 DAW | all routes, loop/seek, MIDI drag/drop, rack, session |
| macOS ARM64 / Standalone | native application | audio device, preview, scan, fullscreen, recall via portable presets |
| Windows x64 / Standalone | native application | audio device, preview, scan, window scaling |

## Procedure
1. Record OS, host version, architecture, build commit, plugin format and audio device. Test 44.1/48/96 kHz and 32/64/128/512/1024 buffers where supported. Verify no crash or stuck notes; note actual observed CPU and dropouts, no unmeasured latency claims.
2. Open plugin, import known Format 0 and Format 1 PPQ MIDI, including tempo and meter changes. Compare orchestration, edit/lock one family, customize keyswitch and a CC curve. Regenerate; locked edits should survive.
3. Load one known-compatible VST3 instrument and, on macOS, one Audio Unit. Test scanner cancel, retry and quarantine only with an expendable instrument in a dedicated test session. Record plugin name/version; verify rack slot load, editor, mix and direct M/S.
4. In a DAW route to rack, external MIDI (when supported), and both. Confirm source/live MIDI passthrough, distinct per-family channels, no generated echo into the live slot, stop/restart, loop boundaries, forward/backward seek, change tempo, disable route during playback. Verify instrument sound and absence of hanging notes.
5. Save DAW session, close, reopen with editor both closed and open if host supports external state recall. Compare source, manually edited notes, CC, keyswitch maps, performance, language, route/origin, rack mix. Instruments must be pending Restore; explicitly restore and compare sound. Never automatically load a quarantined plugin.
6. Export full and selected-family/range MIDI, reimport in a fresh DAW project; compare note timing, tempo, meter, track and channel. Drag MIDI to host if host supports external file drops. Export MusicXML and open in a notation program; check meter, notes, rests and ties (not engraving fidelity).
7. Resize across 850×600 to 1120×700 and larger, both languages, actual 13-inch display scaling. Inspect all 9 tabs, menus, tooltips, rack selection, MIDI editor navigation. Test fullscreen in Standalone only. Record screenshots and any clipped controls.
8. Endurance: 30 minutes mixed preview, host sync and edit/recall. Record CPU, dropouts, notes remaining, crashes and recovery. No claims of physical qualification until tested.

Record each item with PASS / FAIL / BLOCKED / UNSUPPORTED, notes and evidence. AU/VST3 host MIDI output, drag-and-drop, plugin and notation support depend on the host. A successful build alone is not a real-host pass.

## Master Approval gate (v0.16)
After CI succeeds, download the candidate artifact for each platform from the same commit and run. The Qualification directory includes Candidate-manifest.json, CI-ctest.xml, CI-wrapper-report.json and Master-Approval.html.
Run the physical wrapper application (VST3, and AU on macOS) and the actual checklist. Open the HTML form locally, select the candidate manifest, enter actual results and attach the physical wrapper reports. Export one JSON for Mac and one for Windows and send them with the two manifests. No terminal is required for the tester.
The maintainer can run tools/master_approval.py evaluate with both manifests and both reports; output is blocked until every required check succeeds. A successful evidence check still requires explicit owner approval and does not create a release. Report integrity checks are consistency checks, not independent proof of physical tests.
