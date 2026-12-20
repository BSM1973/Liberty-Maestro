"""Exercise the actual packaged scanner protocol against the built plug-in."""
import pathlib, subprocess, sys, tempfile, xml.etree.ElementTree as ET
root=pathlib.Path(sys.argv[1]).resolve()
mac=sys.argv[2]=="macos-arm64"
helper=root/("Standalone/LIBERTY MAESTRO.app/Contents/MacOS/MaestroScanner" if mac else "Standalone/MaestroScanner.exe")
vst=root/"VST3/LIBERTY MAESTRO.vst3"
with tempfile.TemporaryDirectory() as td:
    dest=pathlib.Path(td)/"test.xml"
    def run(*args,tag):
        if dest.exists(): dest.unlink()
        subprocess.run([str(helper),*args,str(dest)],check=True,timeout=125)
        xml=ET.parse(dest).getroot()
        assert xml.tag==tag,(args,xml.tag)
        return xml
    types=run("probe","VST3",str(vst),tag="Plugins")
    assert any("MAESTRO" in x.get("name","").upper() and x.get("format")=="VST3" for x in types), "actual VST3 description missing"
    def loadcheck(d):
        request=pathlib.Path(td)/"load-request.xml"
        xml=ET.Element("LoadCheck",rate="48000",block="512")
        xml.append(d)
        ET.ElementTree(xml).write(request,encoding="utf-8")
        if mac:
            host=root/"Standalone/LIBERTY MAESTRO.app/Contents/Helpers/MaestroLoadHost.app/Contents/MacOS/MaestroLoadHost"
            if dest.exists(): dest.unlink()
            subprocess.run([str(host),"loadcheck",d.get("format"),str(request),str(dest)],check=True,timeout=125)
            checked=ET.parse(dest).getroot()
            assert checked.get("host")=="native-gui", ET.tostring(checked)
        else:
            checked=run("loadcheck",d.get("format"),str(request),tag="LoadCheckResult")
        assert checked.get("ok")=="1" and checked.get("stage")=="complete",ET.tostring(checked)
    loadcheck(next(x for x in types if x.get("isInstrument")=="1"))
    run("list","VST3",str(vst.parent),tag="Candidates")
    if mac:
        aus=run("list","AudioUnit",tag="Candidates")
        instruments=[c for c in aus if c.get("id","").startswith("AudioUnit:Synths/")]
        assert instruments, "macOS returned no registered AU instruments"
        sampler=next((c for c in instruments if c.get("id","").endswith("aumu,samp,appl")),None)
        assert sampler is not None, "Apple AUSampler missing from registry"
        d=sampler.find("PLUGIN")
        assert d is not None and d.get("format")=="AudioUnit" and d.get("isInstrument")=="1", ET.tostring(sampler)
        assert d.get("name") and d.get("manufacturer") and d.get("file")==sampler.get("id"), ET.tostring(d)
        probe=run("probe","AudioUnit",sampler.get("id"),tag="Plugins")
        assert len(probe)==1 and probe[0].get("file")==sampler.get("id"), ET.tostring(probe)
        # Actual AU instantiation, not just enumeration. Fail if the isolated host cannot load AUSampler.
        actual=run("validate","AudioUnit",sampler.get("id"),tag="Plugins")
        assert len(actual)==1 and actual[0].get("format")=="AudioUnit", ET.tostring(actual)
        loadcheck(d)
        missing=run("probe","AudioUnit","AudioUnit:Synths/aumu,ZzZz,ZzZz",tag="Plugins")
        assert len(missing)==0 and missing.get("error"), ET.tostring(missing)
print("Isolated scanner probe and format listing passed")
