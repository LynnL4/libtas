"""Check framing and decoded length with reproducible, synthetic PCM."""
import random
import struct
import subprocess
import sys

rng = random.Random(42)
mono = [rng.randrange(-10000, 10000) for _ in range(16000)]
pcm = b"".join(struct.pack("=hh", x, x) for x in mono)


def run(args, data):
    return subprocess.run(args, input=data, check=True, stdout=subprocess.PIPE).stdout


raw = run([sys.argv[1]], pcm[:-4])
assert len(run([sys.argv[1], "--align"], pcm)) == len(mono) * 2
assert len(raw) == 2 * (len(mono) - 1)
assert subprocess.run([sys.argv[1]], input=b"abc").returncode != 0
if len(sys.argv) > 2:
    for frames in (1, 2, 50):
        data = pcm[:frames * 1280]
        ogg = run([sys.argv[2]], data)
        assert ogg[:4] == b"OggS"
        decoded = run(["ffmpeg", "-v", "error", "-i", "pipe:0", "-ar", "16000",
                       "-ac", "1", "-f", "s16le", "pipe:1"], ogg)
        assert len(decoded) == frames * 640, (frames, len(decoded))
        assert any(decoded)
