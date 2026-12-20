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
    run("list","VST3",str(vst.parent),tag="Candidates")
    if mac: run("list","AudioUnit",tag="Candidates")
print("Isolated scanner probe and format listing passed")
