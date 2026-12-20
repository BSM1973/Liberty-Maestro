"""Fail-closed candidate and physical approval evidence checker (stdlib only).
This checks consistency of evidence, not the truth of a human's attestation.
No publishing, signing, notarization, or release creation is performed.
"""
import argparse
import hashlib
import json
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

VERSION = "1.0.3"
TESTS = {
    "MaestroCoreTests", "MaestroAnalysisTests", "MaestroProfessionalTests",
    "MaestroArticulationTests", "MaestroMidiEditorTests", "MaestroPreviewTests",
    "MaestroPerformanceTests", "MaestroDawTests", "MaestroScoreTests",
    "MaestroPresetTests", "MaestroUiLayoutTests", "MaestroHostMatrixTests",
    "MaestroEnduranceTests", "MaestroHostTests", "MaestroWrapperQualification",
}
BINARIES = {
    "macos-arm64": {
        "AU": "AU/LIBERTY MAESTRO.component/Contents/MacOS/LIBERTY MAESTRO",
        "VST3": "VST3/LIBERTY MAESTRO.vst3/Contents/MacOS/LIBERTY MAESTRO",
        "Standalone": "Standalone/LIBERTY MAESTRO.app/Contents/MacOS/LIBERTY MAESTRO",
    },
    "windows-x64": {
        "VST3": "VST3/LIBERTY MAESTRO.vst3/Contents/x86_64-win/LIBERTY MAESTRO.vst3",
        "Standalone": "Standalone/LIBERTY MAESTRO.exe",
    },
}
ARCH = {"macos-arm64": "ARM64", "windows-x64": "x64"}
CHECKS = ("audio", "midi", "rack", "recall", "export", "ui")
REQUIRED_WRAPPER_CHECKS = {
    "Discovery", "Instantiation", "Bus layout", "MIDI input",
    "Editor declared", "Finite silent audio", "MIDI output offsets",
    "State capture", "State recall in fresh instance", "Offline wrapper endurance",
}

def require(condition, detail):
    if not condition:
        raise ValueError(detail)

def read_json(path):
    with Path(path).open(encoding="utf-8-sig") as file:
        return json.load(file)

def fingerprint(data):
    return hashlib.sha256(json.dumps(data, sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode()).hexdigest()

def file_hash(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as file:
        for chunk in iter(lambda: file.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()

def verify_wrapper(report, platform, fmt, endurance=True):
    require(report.get("schema") == 1 and report.get("qualificationVersion") == VERSION and report.get("pluginVersion") == VERSION, "wrapper version mismatch")
    require(report.get("architecture") == ARCH[platform] and report.get("format") == fmt, "wrapper platform or format mismatch")
    require(report.get("result") == "PASS", "wrapper failed or did not finish")
    require(isinstance(report.get("os"), str) and report["os"], "wrapper OS absent")
    checks = report.get("checks", [])
    names = {row.get("check") for row in checks if row.get("result") == "PASS"}
    needed = REQUIRED_WRAPPER_CHECKS if endurance else REQUIRED_WRAPPER_CHECKS - {"Offline wrapper endurance"}
    if fmt == "VST3":
        needed = needed | {"MIDI pass-through"}
    require(needed.issubset(names) and all(x.get("result") == "PASS" for x in checks), "wrapper check absent or failed")
    matrix = report.get("matrix", [])
    expected = {(sr, n) for sr in (44100, 48000, 96000, 192000) for n in (32, 64, 256, 1024, 2048)}
    require(report.get("matrixCases") == 20 and len(matrix) == 20 and {(x.get("sampleRate"), x.get("buffer")) for x in matrix} == expected, "wrapper matrix incomplete")
    for row in matrix:
        require(row.get("blocks") == 64 and row.get("finiteSilentAudio") is True and row.get("midiOffsetsValid") is True, "wrapper matrix row failed")
        if fmt == "VST3":
            require(row.get("noteOnAndOffObserved") is True, "VST3 pass-through missing")
    if endurance:
        e = report.get("endurance", {})
        require(isinstance(e, dict) and e.get("simulatedSeconds", 0) >= 1800 and e.get("blocks", 0) >= 215860, "offline endurance incomplete")
        phases = e.get("phases", [])
        require(len(phases) == 3 and {(p.get("sampleRate"), p.get("buffer")) for p in phases} == {(44100, 256), (48000, 512), (96000, 1024)}, "endurance phases incomplete")
        for p in phases:
            require(p.get("blocks", 0) * p["buffer"] / p["sampleRate"] >= 600 and p.get("finiteSilentAudio") is True and p.get("midiOffsetsValid") is True, "endurance phase failed")
            if fmt == "VST3":
                require(isinstance(p.get("expectedNoteOn"), int) and p["expectedNoteOn"] > 0 and isinstance(p.get("expectedNoteOff"), int) and p["expectedNoteOff"] > 0 and p.get("observedNoteOn") == p.get("expectedNoteOn") and p.get("observedNoteOff") == p.get("expectedNoteOff"), "endurance MIDI parity failed")

def verify_ctest(path):
    rows = list(ET.parse(path).getroot().iter("testcase"))
    require(len(rows) == len(TESTS) and {r.get("name") for r in rows} == TESTS, "CTest inventory mismatch")
    for r in rows:
        require(r.get("status", "run") == "run" and not any(r.find(x) is not None for x in ("failure", "error", "skipped")), "CTest failed or skipped: " + r.get("name", "?"))

def make_candidate(root, platform, commit, run):
    root = Path(root)
    require(platform in BINARIES and re.fullmatch(r"[0-9a-f]{40}", commit) is not None and str(run).isdigit(), "invalid candidate identity")
    q = root / "Qualification"
    wrapper = read_json(q / "CI-wrapper-report.json")
    verify_wrapper(wrapper, platform, "VST3")
    verify_ctest(q / "CI-ctest.xml")
    files = {}
    for fmt, rel in BINARIES[platform].items():
        path = root / rel
        require(path.is_file() and path.stat().st_size > 0, "missing binary: " + fmt)
        files[fmt] = {"path": rel, "sha256": file_hash(path), "bytes": path.stat().st_size}
    # Hash reports as well as native entry-point binaries; not a signing or installer-integrity claim.
    manifest = {"schema": 1, "version": VERSION, "commit": commit, "run": str(run), "platform": platform,
                "status": "CI_PASSED_PHYSICAL_PENDING", "ctestPassed": sorted(TESTS), "binaries": files,
                "ciWrapperFingerprint": fingerprint(wrapper), "ctestSha256": file_hash(q / "CI-ctest.xml")}
    manifest["candidateId"] = fingerprint(manifest)
    return manifest

def verify_manifest(manifest, platform):
    identity = dict(manifest)
    candidate_id = identity.pop("candidateId", "")
    require(candidate_id == fingerprint(identity), "candidate fingerprint mismatch")
    require(manifest.get("schema") == 1 and manifest.get("version") == VERSION and manifest.get("platform") == platform and manifest.get("status") == "CI_PASSED_PHYSICAL_PENDING", "candidate mismatch")
    require(re.fullmatch(r"[0-9a-f]{40}", manifest.get("commit", "")) and str(manifest.get("run", "")).isdigit(), "invalid candidate identity")
    require(set(manifest.get("ctestPassed", [])) == TESTS, "candidate CTest inventory incomplete")
    require(set(manifest.get("binaries", {})) == set(BINARIES[platform]), "candidate binary inventory incomplete")
    for fmt, entry in manifest["binaries"].items():
        require(entry.get("path") == BINARIES[platform][fmt] and re.fullmatch(r"[0-9a-f]{64}", entry.get("sha256", "")) and entry.get("bytes", 0) > 0, "invalid binary fingerprint")

def verify_physical(manifest, evidence, platform):
    require(evidence.get("schema") == 1 and evidence.get("version") == VERSION and evidence.get("candidateId") == manifest["candidateId"] and evidence.get("platform") == platform, "physical report candidate mismatch")
    for field in ("tester", "date", "machine", "os", "audioDevice", "notes"):
        require(isinstance(evidence.get(field), str) and evidence[field].strip(), "physical report missing " + field)
    require(evidence.get("attested") is True, "human attestation missing")
    e = evidence.get("realTimeEndurance", {})
    require(e.get("minutes", 0) >= 30 and e.get("crashes") == 0 and e.get("dropouts") == 0 and e.get("stuckNotes") == 0, "real-time endurance failed/incomplete")
    rows = evidence.get("formats", [])
    require(len(rows) == len(BINARIES[platform]) and {x.get("format") for x in rows} == set(BINARIES[platform]), "physical format matrix incomplete")
    for row in rows:
        require(str(row.get("host", "")).strip() and str(row.get("hostVersion", "")).strip(), "host/version missing")
        require(str(row.get("instrument", "")).strip() and str(row.get("notes", "")).strip(), "instrument or test notes absent")
        require(all(row.get("checks", {}).get(c) == "PASS" for c in CHECKS), "physical check not passed: " + row["format"])
    reports = evidence.get("wrapperReports", {})
    required_formats = set(BINARIES[platform]) - {"Standalone"}
    require(set(reports) == required_formats, "physical wrapper reports missing")
    for fmt in required_formats:
        verify_wrapper(reports[fmt], platform, fmt, endurance=False)
        require(fingerprint(reports[fmt]) != manifest["ciWrapperFingerprint"], "CI report cannot be reused as physical report")

def evaluate(mac, win, mac_evidence, win_evidence):
    verify_manifest(mac, "macos-arm64")
    verify_manifest(win, "windows-x64")
    require(mac["commit"] == win["commit"] and mac["run"] == win["run"], "platforms not from the same commit and CI run")
    verify_physical(mac, mac_evidence, "macos-arm64")
    verify_physical(win, win_evidence, "windows-x64")
    return {"schema": 1, "version": VERSION, "commit": mac["commit"], "run": mac["run"],
            "status": "EVIDENCE_COMPLETE_AWAITING_OWNER_APPROVAL",
            "candidateIds": [mac["candidateId"], win["candidateId"]],
            "physicalEvidenceFingerprints": [fingerprint(mac_evidence), fingerprint(win_evidence)],
            "notice": "Checks evidence consistency, not independent proof of physical tests. Owner approval, signing and notarization are separate."}

def main():
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="action", required=True)
    candidate = sub.add_parser("candidate")
    candidate.add_argument("--root", required=True, type=Path)
    candidate.add_argument("--platform", required=True, choices=BINARIES)
    candidate.add_argument("--commit", required=True)
    candidate.add_argument("--run", required=True)
    gate = sub.add_parser("evaluate")
    for arg in ("mac", "win", "mac-evidence", "win-evidence"):
        gate.add_argument("--" + arg, required=True, type=Path)
    gate.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    try:
        if args.action == "candidate":
            result = make_candidate(args.root, args.platform, args.commit, args.run)
            output = args.root / "Qualification" / "Candidate-manifest.json"
        else:
            result = evaluate(*(read_json(p) for p in (args.mac, args.win, args.mac_evidence, args.win_evidence)))
            output = args.output
        output.write_text(json.dumps(result, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(result["status"], output)
    except (ValueError, KeyError, TypeError, OSError, ET.ParseError) as error:
        print("BLOCKED:", error, file=sys.stderr)
        return 1
    return 0

if __name__ == "__main__":
    sys.exit(main())

