"""End-to-end tests of the exact renderer used by the desktop Export button."""
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import wave

exe = Path(sys.argv[1]).resolve()
root = Path(__file__).resolve().parents[1]
(root / 'work').mkdir(exist_ok=True)

def read(path):
    with wave.open(str(path), 'rb') as f:
        metadata = f.getparams()
        raw = f.readframes(f.getnframes())
    assert metadata.sampwidth == 3
    samples = [int.from_bytes(raw[i:i+3], 'little', signed=True) / 8388608
               for i in range(0, len(raw), 3)]
    return metadata, samples

with tempfile.TemporaryDirectory(dir=root / 'work', prefix='export-test-') as temp:
    folder = Path(temp)
    for channels in (1, 2):
        source = folder / f'source-{channels}.wav'
        rate = 44100
        samples = []
        for i in range(rate // 4):
            for ch in range(channels):
                samples.append(int(12000 * math.sin(2 * math.pi * (440+ch*220) * i / rate)))
        with wave.open(str(source), 'wb') as f:
            f.setparams((channels, 2, rate, 0, 'NONE', 'not compressed'))
            f.writeframes(struct.pack('<' + 'h' * len(samples), *samples))
        for preset in ('dry', 'effects'):
            outputs = []
            for backend in range(3):
                output = folder / f'{channels}-{preset}-{backend}.wav'
                subprocess.run([str(exe), '--render', str(source), str(output), preset, str(backend)], check=True, timeout=30)
                metadata, actual = read(output)
                assert metadata.nchannels == channels and metadata.framerate == rate
                assert metadata.nframes == rate // 4 + (rate * 2 if preset == 'effects' else 0)
                assert max(abs(x) for x in actual) <= 0.980001
                if preset == 'dry':
                    expected = [s / 32768 * 10 ** (-6 / 20) for s in samples]
                    assert max(abs(a-b) for a,b in zip(actual,expected)) < 2e-6
                outputs.append(actual)
            assert max(abs(a-b) for a,b in zip(outputs[0],outputs[1])) < 2e-5
            assert max(abs(a-b) for a,b in zip(outputs[0],outputs[2])) < 2e-5
        # An existing output must not be overwritten.
        existing = folder / 'existing.wav'
        existing.write_bytes(b'preserve me')
        result = subprocess.run([str(exe), '--render', str(source), str(existing)], timeout=30)
        assert result.returncode != 0 and existing.read_bytes() == b'preserve me'
print('PASS: 12 real WAV exports, mono/stereo 44.1 kHz, 24-bit format, dry gain, effects backend agreement, echo tails, overwrite protection.')
