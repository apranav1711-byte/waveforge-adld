"""Generate an original, quiet stereo test WAV; Python standard library only."""
import math
from pathlib import Path
import struct
import wave

destination = Path(__file__).resolve().parents[1] / "samples" / "demo.wav"
destination.parent.mkdir(exist_ok=True)
rate = 48000
duration = 12
frames = bytearray()
notes = [261.63, 329.63, 392.0, 523.25, 392.0, 329.63]
for i in range(rate * duration):
    t = i / rate
    local = t % 0.5
    envelope = min(1, local / 0.015) * max(0, 1 - local / 0.5) ** 2
    hz = notes[int(t * 2) % len(notes)]
    left = 0.22 * envelope * math.sin(2 * math.pi * hz * t)
    right = 0.18 * envelope * math.sin(2 * math.pi * hz * 1.5 * t)
    frames.extend(struct.pack("<hh", int(left * 32767), int(right * 32767)))
with wave.open(str(destination), "wb") as output:
    output.setnchannels(2)
    output.setsampwidth(2)
    output.setframerate(rate)
    output.writeframes(frames)
print(destination)
