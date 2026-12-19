"""Generate two original, deterministic MIDI qualification fixtures (stdlib only)."""
import argparse
import struct
from pathlib import Path

PPQ = 480

def vlq(n):
    assert 0 <= n < 0x10000000
    result = [n & 127]
    while n := n >> 7:
        result.insert(0, 128 | (n & 127))
    return bytes(result)

def track(events):
    output = bytearray()
    last = 0
    for tick, priority, message in sorted(events):
        output += vlq(tick - last) + message
        last = tick
    output += b"\x00\xff\x2f\x00"
    return b"MTrk" + struct.pack(">I", len(output)) + output

def meta(kind, data):
    return bytes([255, kind]) + vlq(len(data)) + data

def note(events, tick, dur, pitch, velocity, ch):
    events.extend([(tick, 2, bytes([0x90 | ch, pitch, velocity])),
                   (tick + dur, 1, bytes([0x80 | ch, pitch, 0]))])

def generate():
    # 4 bars of 4/4 followed by 4 of 3/4; an original progression.
    tempo_meter = [(0, 0, meta(0x51, (600000).to_bytes(3, "big"))),
                   (0, 0, meta(0x58, bytes([4, 2, 24, 8]))),
                   (7680, 0, meta(0x51, (454545).to_bytes(3, "big"))),
                   (7680, 0, meta(0x58, bytes([3, 2, 24, 8])))]
    melody, harmony = [], []
    chords = [(60, 64, 67), (57, 60, 64), (53, 57, 60), (55, 59, 62),
              (62, 65, 69), (59, 62, 67), (55, 59, 62), (60, 64, 67)]
    tick = 0
    for bar, chord in enumerate(chords):
        beats = 4 if bar < 4 else 3
        for beat in range(beats):
            note(melody, tick + beat * PPQ, 330, chord[beat % 3] + 12, 72 + beat * 5, 0)
        for pitch in chord:
            note(harmony, tick, beats * PPQ - 30, pitch, 71, 1)
        tick += beats * PPQ
    def smf(fmt, tracks):
        return b"MThd" + struct.pack(">IHHH", 6, fmt, len(tracks), PPQ) + b"".join(track(x) for x in tracks)
    return {
        "Maestro-Qualification-Format0.mid": smf(0, [tempo_meter + melody + harmony]),
        "Maestro-Qualification-Format1.mid": smf(1, [tempo_meter, melody, harmony]),
    }

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    args.destination.mkdir(parents=True, exist_ok=True)
    for name, data in generate().items():
        (args.destination / name).write_bytes(data)
        print(name, len(data), "bytes")
