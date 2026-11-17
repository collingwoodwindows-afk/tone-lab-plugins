"""Compare preset renders from the reference build (original tone) with the current build (buttons off).
Reads the 24-bit WAVs sample by sample and reports the largest difference per preset."""
import struct, sys, wave, pathlib, math

def load(path):
    with wave.open(str(path), 'rb') as w:
        n, ch, sw = w.getnframes(), w.getnchannels(), w.getsampwidth()
        raw = w.readframes(n)
    assert sw == 3
    vals = []
    for i in range(0, len(raw), 3):
        v = int.from_bytes(raw[i:i + 3], 'little', signed=True)
        vals.append(v)
    return vals

ref_dir, cur_dir = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
worst = 0
pattern = sys.argv[3] if len(sys.argv) > 3 else '[0-9][0-9] *.wav'
for ref in sorted(ref_dir.glob(pattern)):
    if ref.name.startswith('00'):
        continue
    cur = cur_dir / ref.name
    a, b = load(ref), load(cur)
    if len(a) != len(b):
        print(f'{ref.name:28s} LENGTH DIFFERS'); worst = 10**9; continue
    diff = max(abs(x - y) for x, y in zip(a, b))
    same = sum(1 for x, y in zip(a, b) if x == y)
    worst = max(worst, diff)
    db = '-inf' if diff == 0 else f'{20 * math.log10(diff / 8388608):.1f}'
    print(f'{ref.name:28s} identical samples {100 * same / len(a):6.2f}%   max diff {diff:>6d} LSB ({db} dBFS)')
print('RESULT:', 'BIT-IDENTICAL' if worst == 0 else f'max difference {worst} LSB of 24-bit')
