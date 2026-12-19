"""Verify the shipped native Standalone icon, not just the input PNG."""
import pathlib
import plistlib
import struct
import sys

def verify_macos(root):
    contents = root / "LIBERTY MAESTRO.app/Contents"
    info = plistlib.loads((contents / "Info.plist").read_bytes())
    name = info.get("CFBundleIconFile")
    assert name, "CFBundleIconFile missing"
    icon = contents / "Resources" / name
    if not icon.suffix:
        icon = icon.with_suffix(".icns")
    assert icon.is_file() and icon.read_bytes()[:4] == b"icns", "Native macOS icon missing"
    print("Verified", icon)

def verify_windows(root):
    exe = root / "LIBERTY MAESTRO.exe"
    data = exe.read_bytes()
    u16 = lambda p: struct.unpack_from("<H", data, p)[0]
    u32 = lambda p: struct.unpack_from("<I", data, p)[0]
    pe = u32(0x3c)
    assert data[pe:pe+4] == b"PE\0\0"
    size, sections = u16(pe+20), u16(pe+6)
    opt = pe+24
    assert u16(opt) == 0x20b, "Expected x64 PE"
    rva = u32(opt+112+2*8)
    base = None
    for i in range(sections):
        off = opt+size+40*i
        vsize, va, rawsize, raw = struct.unpack_from("<IIII", data, off+8)
        if va <= rva < va+max(vsize,rawsize):
            base = raw+rva-va
            break
    assert base is not None, "PE resource table missing"
    ids = set()
    for i in range(u16(base+12)+u16(base+14)):
        name = u32(base+16+8*i)
        if not name & 0x80000000:
            ids.add(name)
    assert {3,14} <= ids, "PE lacks embedded icon and icon group"
    print("Verified embedded Windows icon", exe)

if __name__ == "__main__":
    root = pathlib.Path(sys.argv[1])
    if sys.argv[2] == "macos-arm64":
        verify_macos(root)
    else:
        verify_windows(root)
