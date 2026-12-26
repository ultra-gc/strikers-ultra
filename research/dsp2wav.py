# Decodes Nintendo DSP ADPCM, either a pair of mono .dsp stems (L and R) or an interleaved .idsp, into a stereo WAV
# Usage: dsp2wav.py <left.dsp> <right.dsp> <out.wav> or dsp2wav.py <in.idsp> <out.wav>
import struct
import sys
import wave

import numpy as np


def decode(data, hdr):
    ns = struct.unpack(">I", hdr[0:4])[0]
    coefs = struct.unpack(">16h", hdr[0x1C:0x3C])
    h1, h2 = struct.unpack(">hh", hdr[0x40:0x44])
    out = np.zeros(ns, dtype=np.int16)
    n = 0
    p = 0
    while n < ns and p < len(data):
        ps = data[p]
        p += 1
        scale = 1 << (ps & 0xF)
        c1 = coefs[(ps >> 4) * 2]
        c2 = coefs[(ps >> 4) * 2 + 1]
        for i in range(14):
            if n >= ns or p >= len(data):
                break
            b = data[p]
            nib = (b >> 4) if i % 2 == 0 else (b & 0xF)
            if i % 2 == 1:
                p += 1
            if nib >= 8:
                nib -= 16
            s = ((nib * scale) << 11) + 1024 + c1 * h1 + c2 * h2
            s >>= 11
            s = max(-32768, min(32767, s))
            out[n] = s
            n += 1
            h2, h1 = h1, s
    return out


def write(path, left, right, rate):
    n = min(len(left), len(right))
    st = np.empty(n * 2, dtype="<i2")
    st[0::2] = left[:n]
    st[1::2] = right[:n]
    w = wave.open(path, "wb")
    w.setnchannels(2)
    w.setsampwidth(2)
    w.setframerate(rate)
    w.writeframes(st.tobytes())
    w.close()


if __name__ == "__main__":
    out = sys.argv[-1]
    if sys.argv[1].endswith(".idsp"):
        d = open(sys.argv[1], "rb").read()
        inter, length = struct.unpack(">II", d[4:12])
        hl, hr = d[0x0C:0x6C], d[0x6C:0xCC]
        body = d[0xCC:]
        L = bytearray()
        R = bytearray()
        p = 0
        while p < len(body) and len(L) < length:
            # The last block of each channel is shorter
            n = min(inter, length - len(L))
            L += body[p:p+n]
            R += body[p+n:p+2*n]
            p += 2 * n
        rate = struct.unpack(">I", hl[8:12])[0]
        write(out, decode(bytes(L), hl), decode(bytes(R), hr), rate)
    else:
        l = open(sys.argv[1], "rb").read()
        r = open(sys.argv[2], "rb").read()
        rate = struct.unpack(">I", l[8:12])[0]
        write(out, decode(l[0x60:], l[:0x60]), decode(r[0x60:], r[:0x60]), rate)
