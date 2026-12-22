"""Run the app's actual MASM code over decoded stereo WAV samples.

The DLL contains the same assembly source as the app; it is only a test bridge.
This checks PCM data processing, not speaker output or the device driver.
"""
import ctypes
import math
import struct
import sys
import wave

library = ctypes.CDLL(sys.argv[1])
scalar = library.gain_scalar
scalar.argtypes = [ctypes.POINTER(ctypes.c_float), ctypes.c_uint32, ctypes.c_float]
scalar.restype = None
ramp = library.gain_ramp_scalar
ramp.argtypes = scalar.argtypes + [ctypes.c_float]
ramp.restype = None
with wave.open(sys.argv[2], "rb") as wav:
    assert wav.getnchannels() == 2 and wav.getsampwidth() == 2
    pcm = wav.readframes(wav.getnframes())
interleaved = struct.unpack('<' + 'h' * (len(pcm) // 2), pcm)
channels = [[v / 32768.0 for v in interleaved[ch::2]] for ch in range(2)]
for db in [0, -6, -20, -60]:
    gain = ctypes.c_float(10 ** (db / 20)).value
    for channel, source in enumerate(channels):
        data = (ctypes.c_float * len(source))(*source)
        # Process device-sized blocks including the final short block.
        for offset in range(0, len(source), 511):
            pointer = ctypes.cast(ctypes.byref(data, offset * 4), ctypes.POINTER(ctypes.c_float))
            scalar(pointer, min(511, len(source) - offset), gain)
        expected = [ctypes.c_float(x * gain).value for x in source]
        error = max(abs(a - b) for a, b in zip(data, expected))
        measured = 10 * math.log10(sum(x*x for x in data) / sum(x*x for x in source))
        assert error <= 1e-7, (db, channel, error)
        assert abs(measured - db) < 0.0001, (db, channel, measured)
        print(f'Channel {channel + 1}: requested {db:3} dB, measured {measured:.6f} dB, max error {error:.2g}')

# Reproduce the application's cross-block gain change with both channels.
for source in channels:
    data = (ctypes.c_float * 480)(*source[:480])
    start = ctypes.c_float(0.5).value
    step = ctypes.c_float((ctypes.c_float(0.1).value - start) / 480).value
    ramp(data, 480, start, step)
    expected = []
    for sample in source[:480]:
        expected.append(ctypes.c_float(sample * start).value)
        start = ctypes.c_float(start + step).value
    assert max(abs(a-b) for a,b in zip(data, expected)) <= 1e-7
print('PASS: stereo WAV attenuation and callback-style gain ramps.')
