"""Synthetic gate unit tests only — no physical or native test evidence."""
import copy
import json
import math
import tempfile
import unittest
from pathlib import Path
import xml.etree.ElementTree as ET
import master_approval as gate

def wrapper(platform, fmt="VST3", physical=False):
    names=gate.REQUIRED_WRAPPER_CHECKS | ({"MIDI pass-through"} if fmt=="VST3" else set())
    phases=[{"sampleRate":sr,"buffer":n,"blocks":math.ceil(600*sr/n),"finiteSilentAudio":True,
             "midiOffsetsValid":True,"observedNoteOn":1,"expectedNoteOn":1,"observedNoteOff":1,"expectedNoteOff":1}
            for sr,n in ((44100,256),(48000,512),(96000,1024))]
    return {"schema":1,"qualificationVersion":gate.VERSION,"pluginVersion":gate.VERSION,"architecture":gate.ARCH[platform],
            "format":fmt,"os":"SYNTHETIC TEST ONLY","timestamp":"physical-fixture" if physical else "ci-fixture",
            "result":"PASS","checks":[{"check":n,"result":"PASS"} for n in sorted(names)],"matrixCases":20,
            "matrix":[{"sampleRate":sr,"buffer":n,"blocks":64,"finiteSilentAudio":True,"midiOffsetsValid":True,"noteOnAndOffObserved":True}
                       for sr in (44100,48000,96000,192000) for n in (32,64,256,1024,2048)],
            "endurance":{"simulatedSeconds":sum(p["blocks"]*p["buffer"]/p["sampleRate"] for p in phases),
                         "blocks":sum(p["blocks"] for p in phases),"phases":phases}}

def create_tree(root, platform):
    q=root/"Qualification";q.mkdir(parents=True)
    (q/"CI-wrapper-report.json").write_text(json.dumps(wrapper(platform)),encoding="utf-8")
    xml=ET.Element("testsuite")
    for name in sorted(gate.TESTS):
        ET.SubElement(xml,"testcase",name=name,status="run")
    ET.ElementTree(xml).write(q/"CI-ctest.xml")
    for rel in gate.BINARIES[platform].values():
        file=root/rel;file.parent.mkdir(parents=True,exist_ok=True);file.write_bytes(b"synthetic binary only")
    return gate.make_candidate(root,platform,"a"*40,"123")

def physical(manifest):
    platform=manifest["platform"]
    return {"schema":1,"version":gate.VERSION,"candidateId":manifest["candidateId"],"platform":platform,"tester":"synthetic","date":"synthetic",
            "machine":"synthetic","os":"synthetic","audioDevice":"synthetic","notes":"synthetic only","attested":True,
            "realTimeEndurance":{"minutes":30,"crashes":0,"dropouts":0,"stuckNotes":0},
            "formats":[{"format":fmt,"host":"synthetic","hostVersion":"synthetic","instrument":"synthetic","notes":"synthetic",
                        "checks":{key:"PASS" for key in gate.CHECKS}} for fmt in gate.BINARIES[platform]],
            "wrapperReports":{fmt:wrapper(platform,fmt,True) for fmt in gate.BINARIES[platform] if fmt!="Standalone"}}

class TestApproval(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)
        self.m=create_tree(self.root/"mac","macos-arm64")
        self.w=create_tree(self.root/"win","windows-x64")
        self.me,self.we=physical(self.m),physical(self.w)
    def eval(self):
        return gate.evaluate(self.m,self.w,self.me,self.we)
    def test_complete_is_not_commercial_approval(self):
        self.assertEqual(self.eval()["status"],"EVIDENCE_COMPLETE_AWAITING_OWNER_APPROVAL")
    def test_missing_physical(self):
        self.me["attested"]=False
        with self.assertRaises(ValueError):self.eval()
    def test_failed_check(self):
        self.we["formats"][0]["checks"]["ui"]="FAIL"
        with self.assertRaises(ValueError):self.eval()
    def test_offline_not_physical_endurance(self):
        self.me["realTimeEndurance"]["minutes"]=0
        with self.assertRaises(ValueError):self.eval()
    def test_reused_ci_report(self):
        self.we["wrapperReports"]["VST3"]=wrapper("windows-x64")
        with self.assertRaises(ValueError):self.eval()
    def test_different_commit(self):
        self.w["commit"]="b"*40
        del self.w["candidateId"];self.w["candidateId"]=gate.fingerprint(self.w);self.we=physical(self.w)
        with self.assertRaises(ValueError):self.eval()
    def test_tampered_manifest(self):
        self.m["commit"]="c"*40
        with self.assertRaises(ValueError):self.eval()
    def test_missing_binary(self):
        (self.root/"mac"/gate.BINARIES["macos-arm64"]["AU"]).unlink()
        with self.assertRaises(ValueError):gate.make_candidate(self.root/"mac","macos-arm64","a"*40,"123")
    def test_failed_ctest(self):
        q=self.root/"win"/"Qualification"/"CI-ctest.xml"
        doc=ET.parse(q);ET.SubElement(next(doc.getroot().iter("testcase")),"failure");doc.write(q)
        with self.assertRaises(ValueError):gate.make_candidate(self.root/"win","windows-x64","a"*40,"123")
    def test_short_offline_phase(self):
        p=self.me["wrapperReports"]["VST3"]["endurance"]["phases"][0];p["blocks"]=1
        with self.assertRaises(ValueError):gate.verify_wrapper(self.me["wrapperReports"]["VST3"],"macos-arm64","VST3")
    def test_mismatched_midi(self):
        self.we["wrapperReports"]["VST3"]["matrix"][0]["noteOnAndOffObserved"]=False
        with self.assertRaises(ValueError):self.eval()
if __name__=="__main__":
    unittest.main()
