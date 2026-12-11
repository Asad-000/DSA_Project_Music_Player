#!/usr/bin/env python3
"""Creates a small demo music folder (short sine-wave .wav files with
Artist/Album folders) so you can try the player without your own music.

    python make_demo_library.py  [output_folder]
"""
import math
import os
import struct
import sys
import wave

SONGS = [
    ("Aurora", "Northern Lights", "Dawn", 440, 8),
    ("Aurora", "Northern Lights", "Dusk", 494, 6),
    ("Aurora", "Polar Nights", "Snowfall", 523, 10),
    ("Blue Harbor", "Tides", "Low Tide", 330, 7),
    ("Blue Harbor", "Tides", "High Tide", 349, 9),
    ("Blue Harbor", "Lighthouse", "Fog Horn", 220, 5),
    ("Crimson Echo", "Red Room", "Endless Love Song", 392, 12),
    ("Crimson Echo", "Red Room", "Love in Motion", 415, 8),
    ("Dune Riders", "Mirage", "Sand and Wind", 262, 11),
    ("Dune Riders", "Mirage", "Oasis", 294, 6),
]


def write_tone(path, freq, seconds, rate=22050):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        frames = bytearray()
        total = int(rate * seconds)
        for i in range(total):
            fade = min(1.0, i / 800, (total - i) / 800)  # avoid clicks
            v = int(9000 * fade * math.sin(2 * math.pi * freq * i / rate))
            frames += struct.pack("<h", v)
        w.writeframes(bytes(frames))


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "demo_music"
    for artist, album, title, freq, secs in SONGS:
        write_tone(os.path.join(out, artist, album, f"{artist} - {title}.wav"), freq, secs)
    print(f"Created {len(SONGS)} demo songs in {os.path.abspath(out)}")


if __name__ == "__main__":
    main()
